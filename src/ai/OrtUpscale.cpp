// ONNX Runtime engine for the upscaler: DirectML on any DirectX 12 graphics card, and AMD Ryzen AI
// NPUs through the Vitis AI provider that comes with AMD's Ryzen AI Software.
//
// onnxruntime.dll is loaded at run time (only its C API header is compiled in), so Pillar can use
// either its own copy (the DirectML build, next to Pillar.exe) or the one AMD installs with Ryzen AI
// Software, whose Vitis AI provider only works with AMD's own build.
#include "UpscaleEngine.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QMutex>
#include <QRegularExpression>
#include <QSettings>

#include <stdexcept>
#include <vector>

#ifdef PILLAR_ONNXRUNTIME

#include "onnxruntime_c_api.h"

#ifdef _WIN32
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#else
#include <dlfcn.h>
#endif

using namespace UpscaleEngine;

namespace {

// The start of ONNX Runtime's OrtDmlApi (dml_provider_factory.h, which needs DirectML.h to compile)
struct DmlApiStart {
    OrtStatus *(ORT_API_CALL *SessionOptionsAppendExecutionProvider_DML)(OrtSessionOptions *options, int device_id);
    OrtStatus *(ORT_API_CALL *SessionOptionsAppendExecutionProvider_DML1)(OrtSessionOptions *options, void *dml_device, void *cmd_queue);
};

// One loaded onnxruntime library
struct OrtLib {
    QString path;
    const OrtApi *api = nullptr;
    OrtEnv *env = nullptr;
    QString error;
};

QString check(const OrtApi *api, OrtStatus *st) {
    if (!st) return QString();
    QString m = QString::fromUtf8(api->GetErrorMessage(st));
    api->ReleaseStatus(st);
    return m.isEmpty() ? QString("ONNX Runtime error") : m;
}

OrtLib *loadLib(const QString &path) {
    static QMutex mu;
    static QHash<QString, OrtLib *> libs;
    QMutexLocker lock(&mu);
    if (OrtLib *l = libs.value(path)) return l;
    auto *l = new OrtLib;
    l->path = path;
    libs.insert(path, l);
    using GetBase = const OrtApiBase *(ORT_API_CALL *)();
    GetBase getBase = nullptr;
#ifdef _WIN32
    // Its own folder first for its dependencies (DirectML.dll, the Vitis AI provider's DLLs),
    // so Windows' own older onnxruntime.dll in System32 is never picked up
    HMODULE h = LoadLibraryExW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(path).utf16()), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (h) getBase = reinterpret_cast<GetBase>(reinterpret_cast<void *>(GetProcAddress(h, "OrtGetApiBase")));
    else l->error = QString("Couldn't load %1 (error %2)").arg(QDir::toNativeSeparators(path)).arg(GetLastError());
#else
    void *h = dlopen(QFile::encodeName(path).constData(), RTLD_NOW | RTLD_LOCAL);
    if (h) getBase = reinterpret_cast<GetBase>(dlsym(h, "OrtGetApiBase"));
    else l->error = QString("Couldn't load %1: %2").arg(path, QString::fromLocal8Bit(dlerror()));
#endif
    if (!h) return l;
    if (!getBase) {
        l->error = "Not an ONNX Runtime library: " + path;
        return l;
    }
    // Ask for the newest API this library knows (an older Ryzen AI build may know fewer functions;
    // Pillar only uses ones from 1.16 on, and the Vitis AI call when it's there)
    for (uint32_t v = ORT_API_VERSION; v >= 16 && !l->api; --v) l->api = getBase()->GetApi(v);
    if (!l->api) {
        l->error = QString("ONNX Runtime %1 is too old (Pillar needs 1.16 or newer)").arg(QString::fromUtf8(getBase()->GetVersionString()));
        return l;
    }
    QString e = check(l->api, l->api->CreateEnv(ORT_LOGGING_LEVEL_ERROR, "pillar", &l->env));
    if (!e.isEmpty()) {
        l->error = e;
        l->api = nullptr;
    }
    return l;
}

QString appDir() { return QCoreApplication::applicationDirPath(); }

// Pillar's own ONNX Runtime (DirectML build): next to Pillar.exe, or PILLAR_ONNXRUNTIME_LIB
QString bundledLib() {
    const QString env = qEnvironmentVariable("PILLAR_ONNXRUNTIME_LIB");
    if (!env.isEmpty()) return QFileInfo::exists(env) ? env : QString();
#ifdef _WIN32
    const QString p = appDir() + "/onnxruntime.dll";
#else
    const QString p = appDir() + "/libonnxruntime.so";
#endif
    return QFileInfo::exists(p) ? p : QString();
}

// AMD Ryzen AI Software: the folder holding its onnxruntime.dll and the Vitis AI provider.
// The installer sets RYZEN_AI_INSTALLATION_PATH; PILLAR_RYZENAI_DIR points straight at the folder.
QString ryzenAiDir() {
#ifdef _WIN32
    static const QString dir = [] {
        const QString direct = qEnvironmentVariable("PILLAR_RYZENAI_DIR");
        if (!direct.isEmpty() && QFileInfo::exists(direct + "/onnxruntime_providers_vitisai.dll")) return direct;
        const QString root = qEnvironmentVariable("RYZEN_AI_INSTALLATION_PATH");
        if (root.isEmpty() || !QFileInfo(root).isDir()) return QString();
        QDirIterator it(root, {"onnxruntime_providers_vitisai.dll"}, QDir::Files, QDirIterator::Subdirectories);
        int seen = 0;
        while (it.hasNext() && ++seen < 50) {
            const QString f = it.next();
            const QString d = QFileInfo(f).absolutePath();
            if (QFileInfo::exists(d + "/onnxruntime.dll")) return d;
        }
        return QString();
    }();
    return dir;
#else
    return QString();
#endif
}

QString processorName() {
#ifdef _WIN32
    QSettings reg("HKEY_LOCAL_MACHINE\\HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", QSettings::NativeFormat);
    return reg.value("ProcessorNameString").toString().simplified();
#else
    QFile f("/proc/cpuinfo");
    if (f.open(QIODevice::ReadOnly))
        for (const QByteArray &line : f.readAll().split('\n'))
            if (line.startsWith("model name")) return QString::fromUtf8(line.mid(line.indexOf(':') + 1)).simplified();
    return QString();
#endif
}

// Ryzen processors with an NPU (Ryzen AI): 7040/8040 series (Phoenix, Hawk Point: first-generation
// XDNA), Ryzen AI 300 / Z1 / Z2 and later (XDNA 2)
bool hasAmdNpu(bool *firstGeneration = nullptr) {
    const QString cpu = processorName();
    if (!cpu.contains("Ryzen", Qt::CaseInsensitive)) return false;
    const bool gen1 = QRegularExpression(R"(Ryzen\s+\d\s+(PRO\s+)?[78]\d4\d(H|HS|U)\b)", QRegularExpression::CaseInsensitiveOption).match(cpu).hasMatch();
    if (firstGeneration) *firstGeneration = gen1;
    return gen1 || cpu.contains("Ryzen AI", Qt::CaseInsensitive);
}

QString findFile(const QString &root, const QString &name, const QString &parentDir = QString()) {
    if (root.isEmpty()) return QString();
    QDirIterator it(root, {name}, QDir::Files, QDirIterator::Subdirectories);
    int seen = 0;
    while (it.hasNext() && ++seen < 200) {
        const QString f = it.next();
        if (parentDir.isEmpty() || QFileInfo(f).dir().dirName().compare(parentDir, Qt::CaseInsensitive) == 0) return f;
    }
    return QString();
}

#ifdef _WIN32
struct Adapter { int index; QString name; quint32 vendor; quint64 memory; bool software; };
QList<Adapter> adapters() {
    QList<Adapter> out;
    IDXGIFactory1 *f = nullptr;
    if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void **>(&f)))) return out;
    IDXGIAdapter1 *a = nullptr;
    for (UINT i = 0; f->EnumAdapters1(i, &a) != DXGI_ERROR_NOT_FOUND; ++i) {
        DXGI_ADAPTER_DESC1 d{};
        a->GetDesc1(&d);
        out.append(Adapter{int(i), QString::fromWCharArray(d.Description), d.VendorId, quint64(d.DedicatedVideoMemory),
                    (d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) || d.VendorId == 0x1414});
        a->Release();
    }
    f->Release();
    return out;
}
#endif

#ifdef _WIN32
// DirectML on exactly the graphics adapter Pillar listed: Pillar makes the Direct3D 12 device itself
// (ONNX Runtime's own adapter numbering can differ from Windows'), on Windows' WARP renderer for a
// software adapter. Returns an empty string, or what went wrong.
template <class T> void release(T *&p) { if (p) { p->Release(); p = nullptr; } }

QString appendDml(const OrtApi *a, const DmlApiStart *dml, OrtSessionOptions *so, int index, const QString &ortDir) {
    // DirectML.dll from Pillar's folder (Windows' own copy is older): loaded first, so ONNX Runtime uses it too
    static HMODULE dmlLib = LoadLibraryExW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(ortDir + "/DirectML.dll").utf16()), nullptr,
                                           LOAD_WITH_ALTERED_SEARCH_PATH);
    using CreateFn = HRESULT(WINAPI *)(ID3D12Device *, UINT, REFIID, void **);
    auto create = dmlLib ? reinterpret_cast<CreateFn>(reinterpret_cast<void *>(GetProcAddress(dmlLib, "DMLCreateDevice"))) : nullptr;
    if (!create) return "DirectML.dll is missing";
    IDXGIFactory4 *f = nullptr;
    IDXGIAdapter1 *ad = nullptr;
    ID3D12Device *dev = nullptr;
    ID3D12CommandQueue *queue = nullptr;
    IUnknown *dmlDev = nullptr;
    QString err;
    if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory4), reinterpret_cast<void **>(&f)))) return "DXGI isn't available";
    if (f->EnumAdapters1(UINT(index), &ad) == DXGI_ERROR_NOT_FOUND) err = "the graphics adapter is gone";
    if (err.isEmpty() && FAILED(D3D12CreateDevice(ad, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), reinterpret_cast<void **>(&dev)))) {
        DXGI_ADAPTER_DESC1 d{};
        ad->GetDesc1(&d);
        IDXGIAdapter *warp = nullptr;
        if (((d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) || d.VendorId == 0x1414) && SUCCEEDED(f->EnumWarpAdapter(__uuidof(IDXGIAdapter), reinterpret_cast<void **>(&warp)))) {
            if (FAILED(D3D12CreateDevice(warp, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), reinterpret_cast<void **>(&dev)))) dev = nullptr;
            warp->Release();
        }
        if (!dev) err = "this graphics adapter has no Direct3D 12";
    }
    if (err.isEmpty()) {
        D3D12_COMMAND_QUEUE_DESC qd{};
        qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
        if (FAILED(dev->CreateCommandQueue(&qd, __uuidof(ID3D12CommandQueue), reinterpret_cast<void **>(&queue)))) err = "couldn't make a Direct3D 12 queue";
    }
    // IID of IDMLDevice (DirectML.h)
    static const GUID iidDml = {0x6dbd6437, 0x96fd, 0x423f, {0xa9, 0x8c, 0xae, 0x5e, 0x7c, 0x2a, 0x57, 0x3f}};
    if (err.isEmpty()) {
        const HRESULT hr = create(dev, 0, iidDml, reinterpret_cast<void **>(&dmlDev));
        if (FAILED(hr)) err = QString("DirectML couldn't start (0x%1)").arg(quint32(hr), 8, 16, QChar('0'));
    }
    if (err.isEmpty()) err = check(a, dml->SessionOptionsAppendExecutionProvider_DML1(so, dmlDev, queue));   // the session keeps its own references
    release(dmlDev);
    release(queue);
    release(dev);
    release(ad);
    release(f);
    return err;
}
#endif

class OrtEngine : public Engine {
public:
    OrtLib *lib = nullptr;
    OrtSession *session = nullptr;
    OrtMemoryInfo *mem = nullptr;
    std::vector<float> in, out;
    OrtValue *inV = nullptr, *outV = nullptr;
    std::string inName = "image", outName = "upscaled";

    ~OrtEngine() override {
        const OrtApi *a = lib ? lib->api : nullptr;
        if (!a) return;
        if (inV) a->ReleaseValue(inV);
        if (outV) a->ReleaseValue(outV);
        if (mem) a->ReleaseMemoryInfo(mem);
        if (session) a->ReleaseSession(session);
    }
    int slotCount() const override { return 1; }
    float *input(int) override { return in.data(); }
    void start(int) override {}
    const float *wait(int) override {
        const char *ins[] = {inName.c_str()}, *outs[] = {outName.c_str()};
        const QString e = check(lib->api, lib->api->Run(session, nullptr, ins, &inV, 1, outs, 1, &outV));
        if (!e.isEmpty()) throw std::runtime_error(e.toStdString());
        return out.data();
    }
};

QByteArray modelBytes(bool npu) {
    QFile f(npu ? ":/pillar/models/upscale-x4-npu.onnx" : ":/pillar/models/upscale-x4.onnx");
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

}  // namespace

bool UpscaleEngine::ortBuilt() { return !bundledLib().isEmpty() || !ryzenAiDir().isEmpty(); }

QList<Upscale::Device> UpscaleEngine::ortDevices(bool includeTesting) {
    QList<Upscale::Device> out;
    if (!ryzenAiDir().isEmpty() && hasAmdNpu()) out.append(Upscale::Device{"AMDNPU", "AMD Ryzen AI NPU"});
    if (bundledLib().isEmpty()) return out;
#ifdef _WIN32
    if (QFileInfo::exists(QFileInfo(bundledLib()).absolutePath() + "/DirectML.dll")) {
        // Intel graphics run through OpenVINO when it's there (it's tuned for them); every other card through DirectML.
        // Cards with their own memory (the fast ones) first.
        bool intelViaOv = false;
        for (const auto &d : ovDevices()) intelViaOv |= d.id.startsWith("GPU");
        QList<Adapter> list = adapters();
        std::stable_sort(list.begin(), list.end(), [](const Adapter &a, const Adapter &b) { return a.memory > b.memory; });
        for (const Adapter &a : list) {
            if (a.software && !includeTesting) continue;
            if (a.vendor == 0x8086 && intelViaOv && !includeTesting) continue;
            out.append(Upscale::Device{QString("DML:%1").arg(a.index), a.name});
        }
    }
#endif
    if (includeTesting) {
        out.append(Upscale::Device{"ORTCPU", "ONNX Runtime on the processor"});
        out.append(Upscale::Device{"ORTCPU-NPU", "ONNX Runtime on the processor (NPU model)"});
    }
    return out;
}

QString UpscaleEngine::amdNpuHint() {
    if (!ryzenAiDir().isEmpty() || !hasAmdNpu()) return QString();
    return "This computer has an AMD Ryzen AI NPU. To upscale on it, install AMD's Ryzen AI Software and its NPU driver, then restart Pillar.";
}

std::unique_ptr<Engine> UpscaleEngine::ortOpen(const QString &id, QString *error) {
    auto fail = [&](const QString &m) -> std::unique_ptr<Engine> {
        if (error) *error = QString("Couldn't prepare %1: %2").arg(id, m.left(300));
        return nullptr;
    };
    const bool amd = id == "AMDNPU";
    const bool npuModel = amd || id == "ORTCPU-NPU";
    const QString libPath = amd ? ryzenAiDir() + "/onnxruntime.dll" : bundledLib();
    if (libPath.isEmpty() || (amd && ryzenAiDir().isEmpty())) return fail("ONNX Runtime isn't installed with this copy of Pillar");
    OrtLib *lib = loadLib(libPath);
    if (!lib->api) return fail(lib->error);
    const OrtApi *a = lib->api;
    const QByteArray model = modelBytes(npuModel);
    if (model.isEmpty()) return fail("The upscaling model is missing from this copy of Pillar");

    // Options to try, best first (an option an older Vitis AI provider doesn't know makes it fail; then try without)
    QList<QList<QPair<QByteArray, QByteArray>>> attempts{{}};
    if (amd) {
        QList<QPair<QByteArray, QByteArray>> opts;
        if (!cacheDir.isEmpty()) {
            QDir().mkpath(cacheDir);
            opts.append({"cache_dir", QDir::toNativeSeparators(cacheDir).toUtf8()});
            opts.append({QByteArray("cache_key"), QByteArray("pillar-upscale-x4-npu")});
        }
        const QString root = qEnvironmentVariable("RYZEN_AI_INSTALLATION_PATH");
        QString cfg = findFile(ryzenAiDir(), "vaip_config.json");
        if (cfg.isEmpty()) cfg = findFile(root, "vaip_config.json");
        bool gen1 = false;
        hasAmdNpu(&gen1);
        const QString xclbin = gen1 ? findFile(root, "4x4.xclbin", "phoenix") : QString();
        auto full = opts;
        if (!cfg.isEmpty()) full.append({"config_file", QDir::toNativeSeparators(cfg).toUtf8()});
        if (!xclbin.isEmpty()) full.append({"xclbin", QDir::toNativeSeparators(xclbin).toUtf8()});
        attempts = {full};
        if (!xclbin.isEmpty() || !cfg.isEmpty()) attempts.push_back(opts);
    }

    QString lastError;
    for (const auto &opts : attempts) {
        OrtSessionOptions *so = nullptr;
        QString e = check(a, a->CreateSessionOptions(&so));
        if (!e.isEmpty()) return fail(e);
        a->SetSessionGraphOptimizationLevel(so, ORT_ENABLE_ALL);
        if (id.startsWith("DML:")) {
            // DirectML needs these two (its own memory planning, one stream)
            a->DisableMemPattern(so);
            a->SetSessionExecutionMode(so, ORT_SEQUENTIAL);
            const DmlApiStart *dml = nullptr;
            e = check(a, a->GetExecutionProviderApi("DML", ORT_API_VERSION, reinterpret_cast<const void **>(&dml)));
            if (e.isEmpty() && !dml) e = "this ONNX Runtime has no DirectML";
#ifdef _WIN32
            if (e.isEmpty()) e = appendDml(a, dml, so, id.mid(4).toInt(), QFileInfo(libPath).absolutePath());
#else
            if (e.isEmpty()) e = check(a, dml->SessionOptionsAppendExecutionProvider_DML(so, id.mid(4).toInt()));
#endif
        } else if (amd) {
            std::vector<const char *> keys, vals;
            for (const auto &kv : opts) { keys.push_back(kv.first.constData()); vals.push_back(kv.second.constData()); }
            e = check(a, a->SessionOptionsAppendExecutionProvider(so, "VitisAI", keys.data(), vals.data(), keys.size()));
        }
        OrtSession *session = nullptr;
        if (e.isEmpty()) e = check(a, a->CreateSessionFromArray(lib->env, model.constData(), size_t(model.size()), so, &session));
        a->ReleaseSessionOptions(so);
        if (!e.isEmpty()) {
            lastError = e;
            continue;
        }

        auto eng = std::make_unique<OrtEngine>();
        eng->lib = lib;
        eng->session = session;
        OrtAllocator *alloc = nullptr;
        if (!a->GetAllocatorWithDefaultOptions(&alloc)) {
            char *n = nullptr;
            if (!a->SessionGetInputName(session, 0, alloc, &n) && n) { eng->inName = n; alloc->Free(alloc, n); }
            n = nullptr;
            if (!a->SessionGetOutputName(session, 0, alloc, &n) && n) { eng->outName = n; alloc->Free(alloc, n); }
        }
        e = check(a, a->CreateCpuMemoryInfo(OrtArenaAllocator, OrtMemTypeDefault, &eng->mem));
        const int O = kTile * kScale;
        eng->in.assign(size_t(3) * kTile * kTile, 0.f);
        eng->out.assign(size_t(3) * O * O, 0.f);
        const int64_t inShape[] = {1, 3, kTile, kTile}, outShape[] = {1, 3, O, O};
        if (e.isEmpty())
            e = check(a, a->CreateTensorWithDataAsOrtValue(eng->mem, eng->in.data(), eng->in.size() * sizeof(float), inShape, 4,
                                                           ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &eng->inV));
        if (e.isEmpty())
            e = check(a, a->CreateTensorWithDataAsOrtValue(eng->mem, eng->out.data(), eng->out.size() * sizeof(float), outShape, 4,
                                                           ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &eng->outV));
        if (!e.isEmpty()) return fail(e);
        return eng;
    }
    return fail(lastError);
}

#else  // built without ONNX Runtime

using namespace UpscaleEngine;
bool UpscaleEngine::ortBuilt() { return false; }
QList<Upscale::Device> UpscaleEngine::ortDevices(bool) { return {}; }
QString UpscaleEngine::amdNpuHint() { return QString(); }
std::unique_ptr<Engine> UpscaleEngine::ortOpen(const QString &, QString *error) {
    if (error) *error = "This copy of Pillar was built without ONNX Runtime.";
    return nullptr;
}

#endif
