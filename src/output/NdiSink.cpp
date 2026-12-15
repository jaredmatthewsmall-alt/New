// NDI output. The NDI runtime is loaded when the first NDI output starts, from where the NDI
// installer put it (NDI_RUNTIME_DIR_V6 / _V5), so Pillar itself carries no NDI library.
// NDI® is a registered trademark of Vizrt NDI AB.
#include "VideoSinks.h"

#include <cstddef>
#include <cstdint>

#include <Processing.NDI.Lib.h>

#include <QCoreApplication>
#include <QDir>
#include <QLibrary>
#include <QMutex>

#include <cmath>

void frameRateFraction(const QString &fps, int &n, int &d) {
    const double f = fps.toDouble();
    auto is = [f](double x) { return std::abs(f - x) < 0.01; };
    if (is(23.976) || is(23.98)) { n = 24000; d = 1001; }
    else if (is(29.97)) { n = 30000; d = 1001; }
    else if (is(59.94)) { n = 60000; d = 1001; }
    else if (f >= 1 && f <= 240) { n = int(std::lround(f)); d = 1; }
    else { n = 30000; d = 1001; }
}

namespace {

struct Runtime {
    bool tried = false;
    const NDIlib_v5 *api = nullptr;
    QString why, from;
    QLibrary lib;
};

Runtime &rt() {
    static Runtime r;
    return r;
}

const NDIlib_v5 *load() {
    static QMutex m;
    QMutexLocker l(&m);
    Runtime &r = rt();
    if (r.tried) return r.api;
    r.tried = true;
    QStringList tries;
    const QString forced = qEnvironmentVariable("PILLAR_NDI_LIB");   // tests and unusual installs
    if (!forced.isEmpty()) tries << forced;
    for (const char *env : {"NDI_RUNTIME_DIR_V6", "NDI_RUNTIME_DIR_V5"}) {
        const QString dir = qEnvironmentVariable(env);
        if (!dir.isEmpty()) tries << QDir(dir).filePath(NDILIB_LIBRARY_NAME);
    }
    tries << QDir(QCoreApplication::applicationDirPath()).filePath(NDILIB_LIBRARY_NAME) << NDILIB_LIBRARY_NAME;
#if defined(__linux__)
    tries << "libndi.so.5" << "libndi.so";
#endif
    for (const QString &t : tries) {
        r.lib.setFileName(t);
        if (!r.lib.load()) continue;
        using LoadFn = const NDIlib_v5 *(*)();
        auto fn = reinterpret_cast<LoadFn>(r.lib.resolve("NDIlib_v5_load"));
        const NDIlib_v5 *api = fn ? fn() : nullptr;
        if (!api || !api->initialize || !api->send_create || !api->send_send_video_async_v2) {
            r.lib.unload();
            continue;
        }
        if (!api->initialize()) {
            r.why = QString("NDI can't run on this computer (its processor isn't supported).");
            return nullptr;
        }
        r.api = api;
        r.from = r.lib.fileName();
        return api;
    }
    r.why = QString("The NDI Runtime isn't installed. Install NDI Tools or the NDI Runtime from ndi.video, then restart Pillar.");
    return nullptr;
}

}  // namespace

bool Ndi::available(QString *why) {
    const bool ok = load() != nullptr;
    if (!ok && why) *why = rt().why;
    return ok;
}

QString Ndi::runtimeInfo() { return load() ? rt().from : QString(); }

NdiSink::NdiSink(const QString &name, QSize size, const QString &fps, bool alpha) : size_(size), alpha_(alpha) {
    frameRateFraction(fps, n_, d_);
    const NDIlib_v5 *api = load();
    if (!api) { error_ = rt().why; return; }
    const QByteArray nm = name.toUtf8();
    NDIlib_send_create_t c;
    c.p_ndi_name = nm.constData();
    c.p_groups = nullptr;
    c.clock_video = false;   // Pillar's own timer paces the frames; never block the GUI thread
    c.clock_audio = false;
    send_ = api->send_create(&c);
    if (!send_) error_ = QString("NDI couldn't start a source with this name.");
}

NdiSink::~NdiSink() {
    if (!send_) return;
    const NDIlib_v5 *api = load();
    auto *snd = static_cast<NDIlib_send_instance_t>(send_);
    api->send_send_video_async_v2(snd, nullptr);   // wait until NDI has let go of the last frame
    api->send_destroy(snd);
}

void NdiSink::push(const QImage &frame) {
    if (!send_ || frame.isNull()) return;
    // NDI's BGRA is straight (not premultiplied) alpha; opaque pictures go as BGRX unchanged.
    // QImage's 32-bit formats are B,G,R,A in memory on little-endian machines.
    QImage &buf = bufs_[which_];
    which_ ^= 1;
    if (alpha_) buf = frame.convertToFormat(QImage::Format_ARGB32);
    else buf = frame.format() == QImage::Format_RGB32 || frame.format() == QImage::Format_ARGB32_Premultiplied ? frame : frame.convertToFormat(QImage::Format_RGB32);
    if (buf.size() != size_) buf = buf.scaled(size_, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    NDIlib_video_frame_v2_t f;
    f.xres = buf.width();
    f.yres = buf.height();
    f.FourCC = alpha_ ? NDIlib_FourCC_video_type_BGRA : NDIlib_FourCC_video_type_BGRX;
    f.frame_rate_N = n_;
    f.frame_rate_D = d_;
    f.picture_aspect_ratio = float(buf.width()) / float(buf.height());
    f.frame_format_type = NDIlib_frame_format_type_progressive;
    f.timecode = NDIlib_send_timecode_synthesize;
    f.p_data = const_cast<uint8_t *>(buf.constBits());   // constBits: no detach, the bytes stay put
    f.line_stride_in_bytes = int(buf.bytesPerLine());
    f.p_metadata = nullptr;
    f.timestamp = 0;
    load()->send_send_video_async_v2(static_cast<NDIlib_send_instance_t>(send_), &f);
    ++sent_;
}

int NdiSink::connections() const {
    if (!send_ || !load()->send_get_no_connections) return 0;
    return load()->send_get_no_connections(static_cast<NDIlib_send_instance_t>(send_), 0);
}

QString NdiSink::status() const {
    if (!send_) return error_;
    const int c = connections();
    if (c == 0) return QString("On the network · no one is watching yet");
    return c == 1 ? QString("On the network · 1 receiver")
                  : QString("On the network · %1 receivers").arg(c);
}
