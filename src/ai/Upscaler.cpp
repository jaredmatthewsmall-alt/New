#include "Upscaler.h"

#include <QFile>
#include <QPainter>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>
#include <vector>

#ifdef PILLAR_OPENVINO
#include <openvino/openvino.hpp>
#endif

namespace {
// Tiles: 224×224 pixels of picture each, with 16 pixels of the picture around them so their
// edges match their neighbours (the network looks about 30 pixels around each pixel; 16 is enough
// for no visible seam). The model always sees 256×256.
constexpr int kCore = 224, kPad = 16, kTile = kCore + 2 * kPad, kScale = 4;
QString gCacheDir;
}  // namespace

#ifdef PILLAR_OPENVINO

namespace {
ov::Core &core() {
    static ov::Core c;
    static bool once = [] {
        if (!gCacheDir.isEmpty()) c.set_property(ov::cache_dir(gCacheDir.toStdString()));
        return true;
    }();
    (void)once;
    return c;
}
}  // namespace

namespace Upscale {

bool available(QString *) { return true; }

QList<Device> devices() {
    QList<Device> out;
    try {
        std::vector<std::string> ids = core().get_available_devices();
        // NPU first (it's what it's there for, and it leaves the graphics to the projectors), then the graphics, then the processor
        auto rank = [](const std::string &id) { return id.rfind("NPU", 0) == 0 ? 0 : id.rfind("GPU", 0) == 0 ? 1 : id == "CPU" ? 2 : 3; };
        std::stable_sort(ids.begin(), ids.end(), [&](const std::string &a, const std::string &b) { return rank(a) < rank(b); });
        for (const std::string &id : ids) {
            if (rank(id) > 2) continue;
            QString name;
            try { name = QString::fromStdString(core().get_property(id, ov::device::full_name)); } catch (...) {}
            out.append({QString::fromStdString(id), name.isEmpty() ? QString::fromStdString(id) : name});
        }
    } catch (...) {
    }
    return out;
}

}  // namespace Upscale

struct Upscaler::Impl {
    ov::CompiledModel model;
    std::vector<ov::InferRequest> reqs;
    QString device, label;
    bool open = false;
};

bool Upscaler::open(const QString &device, QString *error) {
    d->open = false;
    d->reqs.clear();
    QString dev = device;
    QString lbl;
    const auto devs = Upscale::devices();
    if (dev.isEmpty() || dev == "AUTO") {
        if (devs.isEmpty()) {
            if (error) *error = "OpenVINO found no processor, graphics or NPU to use";
            return false;
        }
        dev = devs.first().id;
    }
    for (const auto &x : devs)
        if (x.id == dev) lbl = x.label;
    try {
        QFile xml(":/pillar/models/upscale-x4.xml"), bin(":/pillar/models/upscale-x4.bin");
        if (!xml.open(QIODevice::ReadOnly) || !bin.open(QIODevice::ReadOnly)) {
            if (error) *error = "The upscaling model is missing from this copy of Pillar";
            return false;
        }
        const QByteArray x = xml.readAll(), w = bin.readAll();
        ov::Tensor weights(ov::element::u8, {size_t(w.size())});
        std::memcpy(weights.data(), w.constData(), size_t(w.size()));
        std::shared_ptr<ov::Model> m = core().read_model(x.toStdString(), weights);
        m->reshape(ov::PartialShape{1, 3, kTile, kTile});   // the NPU needs a fixed shape
        ov::AnyMap cfg = {ov::hint::performance_mode(ov::hint::PerformanceMode::THROUGHPUT)};
        d->model = core().compile_model(m, dev.toStdString(), cfg);
        int n = 2;
        try { n = int(d->model.get_property(ov::optimal_number_of_infer_requests)); } catch (...) {}
        n = std::clamp(n, 1, 4);
        for (int i = 0; i < n; ++i) d->reqs.push_back(d->model.create_infer_request());
    } catch (const std::exception &e) {
        if (error) *error = QString("Couldn't prepare %1: %2").arg(dev, QString::fromUtf8(e.what()).left(300));
        return false;
    }
    d->device = dev;
    d->label = lbl.isEmpty() ? dev : lbl;
    d->open = true;
    return true;
}

QImage Upscaler::upscale4(const QImage &in, const std::function<bool(double)> &progress) {
    if (!d->open || in.isNull()) return QImage();
    const QImage src = in.convertToFormat(QImage::Format_RGB888);
    const int W = src.width(), H = src.height();
    QImage out(W * kScale, H * kScale, QImage::Format_RGB888);
    struct Tile { int x, y; };
    std::vector<Tile> tiles;
    for (int y = 0; y < H; y += kCore)
        for (int x = 0; x < W; x += kCore) tiles.push_back({x, y});

    auto fill = [&](ov::InferRequest &r, const Tile &t) {
        ov::Tensor in = r.get_input_tensor();
        float *p = in.data<float>();
        const size_t plane = size_t(kTile) * kTile;
        for (int ty = 0; ty < kTile; ++ty) {
            const int sy = std::clamp(t.y - kPad + ty, 0, H - 1);   // the picture's edge pixels repeat past its edges
            const uchar *row = src.constScanLine(sy);
            for (int tx = 0; tx < kTile; ++tx) {
                const int sx = std::clamp(t.x - kPad + tx, 0, W - 1);
                const uchar *px = row + sx * 3;
                const size_t i = size_t(ty) * kTile + tx;
                p[i] = px[0] / 255.f;
                p[plane + i] = px[1] / 255.f;
                p[2 * plane + i] = px[2] / 255.f;
            }
        }
    };
    auto collect = [&](ov::InferRequest &r, const Tile &t) {
        const float *p = r.get_output_tensor().data<const float>();
        const int O = kTile * kScale;
        const size_t plane = size_t(O) * O;
        const int w = std::min(kCore, W - t.x) * kScale, h = std::min(kCore, H - t.y) * kScale;
        for (int oy = 0; oy < h; ++oy) {
            uchar *row = out.scanLine(t.y * kScale + oy) + t.x * kScale * 3;
            const size_t base = size_t(oy + kPad * kScale) * O + kPad * kScale;
            for (int ox = 0; ox < w; ++ox) {
                const size_t i = base + ox;
                for (int c = 0; c < 3; ++c) row[ox * 3 + c] = uchar(std::clamp(std::lround(p[c * plane + i] * 255.f), 0L, 255L));
            }
        }
    };

    // Keep every request busy: while one tile runs, the next is filled
    std::deque<std::pair<size_t, size_t>> running;   // (request, tile)
    size_t next = 0, done = 0, slot = 0;
    try {
        while (done < tiles.size()) {
            while (next < tiles.size() && running.size() < d->reqs.size()) {
                ov::InferRequest &r = d->reqs[slot];
                fill(r, tiles[next]);
                r.start_async();
                running.emplace_back(slot, next++);
                slot = (slot + 1) % d->reqs.size();
            }
            auto [ri, ti] = running.front();
            running.pop_front();
            d->reqs[ri].wait();
            collect(d->reqs[ri], tiles[ti]);
            ++done;
            if (progress && !progress(double(done) / double(tiles.size()))) {
                for (auto &rr : running) d->reqs[rr.first].wait();
                return QImage();
            }
        }
    } catch (const std::exception &) {
        for (auto &rr : running) try { d->reqs[rr.first].wait(); } catch (...) {}
        return QImage();
    }

    if (in.hasAlphaChannel()) {   // the network works on colour; the transparency is enlarged smoothly
        QImage a = in.convertToFormat(QImage::Format_ARGB32).scaled(out.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        QImage res = out.convertToFormat(QImage::Format_ARGB32);
        for (int y = 0; y < res.height(); ++y) {
            QRgb *dst = reinterpret_cast<QRgb *>(res.scanLine(y));
            const QRgb *al = reinterpret_cast<const QRgb *>(a.constScanLine(y));
            for (int x = 0; x < res.width(); ++x) dst[x] = qRgba(qRed(dst[x]), qGreen(dst[x]), qBlue(dst[x]), qAlpha(al[x]));
        }
        return res;
    }
    return out;
}

#else  // built without OpenVINO

namespace Upscale {
bool available(QString *why) {
    if (why) *why = QString("This copy of Pillar was built without AI upscaling (OpenVINO).");
    return false;
}
QList<Device> devices() { return {}; }
}  // namespace Upscale

struct Upscaler::Impl {
    QString device, label;
    bool open = false;
};

bool Upscaler::open(const QString &, QString *error) {
    Upscale::available(error);
    return false;
}

QImage Upscaler::upscale4(const QImage &, const std::function<bool(double)> &) { return QImage(); }

#endif

namespace Upscale {

QString kind(const QString &id) {
    if (id.startsWith("NPU")) return "NPU";
    if (id.startsWith("GPU")) return "Graphics";
    return "Processor";
}

void setCacheDir(const QString &dir) { gCacheDir = dir; }

}  // namespace Upscale

Upscaler::Upscaler() : d(std::make_unique<Impl>()) {}
Upscaler::~Upscaler() = default;
bool Upscaler::isOpen() const { return d->open; }
QString Upscaler::device() const { return d->device; }
QString Upscaler::deviceLabel() const { return d->label; }

QImage Upscaler::upscaleTo(const QImage &in, QSize size, const std::function<bool(double)> &progress) {
    QImage big = upscale4(in, progress);
    if (big.isNull() || big.size() == size) return big;
    return big.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}
