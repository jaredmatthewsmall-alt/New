// Spout output (Windows): the frames become a shared DirectX 11 texture that other programs on the
// same computer read straight from the graphics card: OBS (with the Spout2 plugin), Resolume,
// TouchDesigner, MadMapper, … Built from the Spout SDK's SpoutDX sources (BSD licence).
#include "VideoSinks.h"

#include <QElapsedTimer>
#include <QThread>

#if defined(_WIN32) && defined(PILLAR_SPOUT)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "SpoutDX.h"

#include <vector>

bool Spout::available(QString *why) {
    spoutDX probe;
    const bool ok = probe.OpenDirectX11();
    probe.CloseDirectX11();
    if (!ok && why) *why = QString("Spout needs DirectX 11, which isn't working on this computer.");
    return ok;
}

QImage Spout::receive(const QString &sender, int timeoutMs) {
    spoutDX rx;
    if (!rx.OpenDirectX11()) return QImage();
    const QByteArray nm = sender.toUtf8();
    rx.SetReceiverName(nm.constData());
    std::vector<unsigned char> buf;
    unsigned int w = 0, h = 0;
    int copies = 0;
    QElapsedTimer t;
    t.start();
    QImage out;
    while (t.elapsed() < timeoutMs) {
        if (rx.ReceiveImage(buf.empty() ? nullptr : buf.data(), w, h)) {
            if (rx.IsUpdated()) {
                w = rx.GetSenderWidth();
                h = rx.GetSenderHeight();
                buf.assign(size_t(w) * h * 4, 0);
                copies = 0;
            } else if (!buf.empty() && rx.IsFrameNew() && ++copies >= 3) {   // staging copies lag a frame or two
                out = QImage(buf.data(), int(w), int(h), int(w) * 4, QImage::Format_ARGB32).copy();
                break;
            }
        }
        QThread::msleep(15);
    }
    rx.ReleaseReceiver();
    rx.CloseDirectX11();
    return out;
}

SpoutSink::SpoutSink(const QString &name, QSize size, const QString &fps, bool alpha) : name_(name), size_(size), alpha_(alpha) {
    frameRateFraction(fps, n_, d_);
    auto *dx = new spoutDX;
    if (!dx->OpenDirectX11()) {
        delete dx;
        error_ = QString("Spout needs DirectX 11, which isn't working on this computer.");
        return;
    }
    const QByteArray nm = name.toUtf8();
    dx->SetSenderName(nm.constData());
    dx->SetSenderFormat(DXGI_FORMAT_B8G8R8A8_UNORM);   // QImage's 32-bit layout in memory
    dx_ = dx;
}

SpoutSink::~SpoutSink() {
    if (auto *dx = static_cast<spoutDX *>(dx_)) {
        dx->ReleaseSender();
        dx->CloseDirectX11();
        delete dx;
    }
}

void SpoutSink::push(const QImage &frame) {
    auto *dx = static_cast<spoutDX *>(dx_);
    if (!dx || frame.isNull()) return;
    // straight alpha, as Spout receivers expect; opaque frames go as they are
    QImage img = alpha_ ? frame.convertToFormat(QImage::Format_ARGB32) : frame;
    if (img.size() != size_) img = img.scaled(size_, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    if (dx->SendImage(img.constBits(), unsigned(img.width()), unsigned(img.height()), unsigned(img.bytesPerLine()))) ++sent_;
}

QString SpoutSink::status() const {
    if (!dx_) return error_;
    return QString("Sharing as “%1”").arg(name_);
}

#else

bool Spout::available(QString *why) {
    if (why) *why = QString("Spout is only on Windows.");
    return false;
}
QImage Spout::receive(const QString &, int) { return QImage(); }
SpoutSink::SpoutSink(const QString &name, QSize size, const QString &fps, bool alpha) : name_(name), size_(size), alpha_(alpha) {
    frameRateFraction(fps, n_, d_);
    error_ = QString("Spout is only on Windows.");
}
SpoutSink::~SpoutSink() = default;
void SpoutSink::push(const QImage &) {}
QString SpoutSink::status() const { return error_; }

#endif
