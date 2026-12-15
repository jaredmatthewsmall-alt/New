// Video feeds of the live output: NDI sources on the network (for OBS, vMix, …), Spout senders
// on this computer (Windows) and Blackmagic DeckLink card outputs. Each feed draws the audience picture off screen at its own size and
// frame rate, optionally with a transparent background for keying over cameras.
//
// settings.videoOutputs = [{ id, name, enabled, kind: "ndi" | "spout" | "decklink",
//     ndiName / spoutName, resolution: "1920x1080", fps: "29.97", alpha: bool,   (NDI, Spout)
//     device: "DeckLink Mini Monitor", mode: "1080i59.94", key: "off" | "external" | "internal" }]   (DeckLink)
#pragma once

#include "VideoSinks.h"
#include "core/Common.h"

#include <QImage>
#include <QObject>
#include <QTimer>

#include <map>
#include <memory>

class MediaEngine;
class SlideView;

class VideoOutputs : public QObject {
    Q_OBJECT
public:
    explicit VideoOutputs(MediaEngine *engine, QObject *parent = nullptr);
    ~VideoOutputs() override;

    // outputs: the videoOutputs list; slideSettings: the main projector's settings (theme, background, …)
    void setSettings(const Json &outputs, const Json &slideSettings);
    void setLive(const Json &payload);

    // One line about an output ("On the network · 2 receivers", an error, "Off")
    QString status(const QString &id) const;
    bool running(const QString &id) const;
    // The last picture sent (for the dialog's preview and the self-test)
    QImage lastFrame(const QString &id) const;
    // Frames sent since the output started
    qint64 framesSent(const QString &id) const;

    static Json defaults(const QString &kind);

signals:
    void statusChanged();

private:
    struct Feed {
        Json cfg;
        std::unique_ptr<FrameSink> sink;
        SlideView *view = nullptr;
        QTimer timer;
        QImage last;
        QSize size;
        bool transparent = false;
        bool pushEveryTick = true;
        qint64 frames = 0;
        QString error;
    };
    void start(Feed &f);
    void tick(Feed &f);
    Json feedSettings(const Feed &f) const;

    MediaEngine *engine_;
    Json slideSettings_ = Json::object(), live_;
    std::map<QString, std::unique_ptr<Feed>> feeds_;
    QTimer statusTimer_;
};
