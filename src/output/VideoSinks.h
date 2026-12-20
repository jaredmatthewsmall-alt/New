// Where the video feeds go: NDI on the network (OBS, vMix, TriCaster, NDI Studio Monitor…) and
// Blackmagic DeckLink cards (SDI / HDMI out, with fill and key for a vision mixer's keyer).
// Neither SDK's library is shipped with Pillar: NDI needs the free NDI Runtime (or NDI Tools)
// installed, DeckLink needs Blackmagic Desktop Video. Pillar finds them when an output starts.
#pragma once

#include <QImage>
#include <QMutex>
#include <QSize>
#include <QString>
#include <QStringList>

#include <atomic>
#include <memory>

class FrameSink {
public:
    virtual ~FrameSink() = default;
    // Size the frames must be (DeckLink: the card's mode; NDI: whatever was asked for)
    virtual QSize frameSize() const = 0;
    // Frame rate as a fraction (30000/1001 = 29.97)
    virtual int rateN() const = 0;
    virtual int rateD() const = 0;
    // A new picture, ARGB32 premultiplied at frameSize(); called on the GUI thread at about the frame rate
    virtual void push(const QImage &frame) = 0;
    // One line for the Video Outputs dialog: "3 receivers", "Playing 1080p29.97", …
    virtual QString status() const = 0;
};

// Frame rate strings used in settings ("29.97", "25", …) to a fraction
void frameRateFraction(const QString &fps, int &n, int &d);

// ----- NDI -----
namespace Ndi {
// Loads the NDI runtime once. False (with a reason a person can act on) when it isn't installed.
bool available(QString *why = nullptr);
// Where the runtime was loaded from (for About / the dialog)
QString runtimeInfo();
}

class NdiSink : public FrameSink {
public:
    // name: the NDI source name (receivers show "COMPUTER (name)")
    NdiSink(const QString &name, QSize size, const QString &fps, bool alpha);
    ~NdiSink() override;
    bool ok() const { return send_ != nullptr; }
    QString error() const { return error_; }
    QSize frameSize() const override { return size_; }
    int rateN() const override { return n_; }
    int rateD() const override { return d_; }
    void push(const QImage &frame) override;
    QString status() const override;
    int connections() const;
    qint64 framesSent() const { return sent_; }

private:
    void *send_ = nullptr;   // NDIlib_send_instance_t
    QSize size_;
    int n_ = 30000, d_ = 1001;
    bool alpha_ = false;
    QImage bufs_[2];         // NDI reads a frame until the next send, so two take turns
    int which_ = 0;
    qint64 sent_ = 0;
    QString error_;
};

// ----- Spout (Windows): shares the frames as a DirectX 11 texture with programs on this computer -----
namespace Spout {
bool available(QString *why = nullptr);
// One frame from a Spout sender on this computer (for the self-test); null when none arrived
QImage receive(const QString &sender, int timeoutMs = 3000);
}

class SpoutSink : public FrameSink {
public:
    SpoutSink(const QString &name, QSize size, const QString &fps, bool alpha);
    ~SpoutSink() override;
    bool ok() const { return dx_ != nullptr; }
    QString error() const { return error_; }
    QSize frameSize() const override { return size_; }
    int rateN() const override { return n_; }
    int rateD() const override { return d_; }
    void push(const QImage &frame) override;
    QString status() const override;

private:
    void *dx_ = nullptr;   // spoutDX
    QString name_, error_;
    QSize size_;
    int n_ = 30000, d_ = 1001;
    bool alpha_ = false;
    qint64 sent_ = 0;
};

// ----- Syphon (macOS): shares frames with local applications through OpenGL/IOSurface -----
namespace Syphon {
bool available(QString *why = nullptr);
}

class SyphonSink : public FrameSink {
public:
    SyphonSink(const QString &name, QSize size, const QString &fps, bool alpha);
    ~SyphonSink() override;
    bool ok() const { return publisher_ != nullptr; }
    QString error() const { return error_; }
    QSize frameSize() const override { return size_; }
    int rateN() const override { return n_; }
    int rateD() const override { return d_; }
    void push(const QImage &frame) override;
    QString status() const override;

private:
    void *publisher_ = nullptr;
    QString name_, error_;
    QSize size_;
    int n_ = 30, d_ = 1;
    bool alpha_ = false;
};

// ----- Blackmagic DeckLink -----
struct DeckLinkMode {
    QString name;            // "1080p29.97", "1080i59.94", …
    QSize size;
    int rateN = 0, rateD = 1;   // frames per second as a fraction
};
struct DeckLinkDevice {
    QString name;            // display name, unique per card output ("DeckLink Duo (1)")
    QString model;
    QList<DeckLinkMode> modes;
    bool keyInternal = false, keyExternal = false;
};

namespace DeckLink {
// False (with a reason) when the Blackmagic driver isn't installed or this build has no DeckLink support
bool available(QString *why = nullptr);
// Devices that can play out video
QList<DeckLinkDevice> devices();
}

class DeckLinkSink : public FrameSink {
public:
    // key: "off", "external" (fill on one output, key on the next) or "internal" (over the card's input)
    DeckLinkSink(const QString &device, const QString &mode, const QString &key);
    ~DeckLinkSink() override;
    bool ok() const { return ok_; }
    QString error() const { return error_; }
    QSize frameSize() const override { return size_; }
    int rateN() const override { return n_; }
    int rateD() const override { return d_; }
    void push(const QImage &frame) override;
    QString status() const override;
    qint64 framesPlayed() const { return played_; }

    // called by the card's thread when a frame has gone out
    void frameDone(void *frame, int result);

private:
    void fill(void *frame);
    void stop();

    struct Impl;
    std::unique_ptr<Impl> d;
    bool ok_ = false;
    QString error_, modeName_;
    QSize size_;
    int n_ = 30000, d_ = 1001;
    QMutex lock_;
    QImage latest_;
    std::atomic<qint64> played_{0}, late_{0}, dropped_{0};
};
