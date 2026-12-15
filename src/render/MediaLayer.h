// Media playback shared by every live view: one player for the live media layer (picture or video
// with sound) and one for a looping video background, so the projector, stage display and the
// control window's preview all show the same frame in step.
#pragma once

#include "core/Common.h"

#include <QElapsedTimer>
#include <QHash>
#include <QImage>
#include <QObject>
#include <QQueue>
#include <QTimer>

class QMediaPlayer;
class QAudioOutput;
class QVideoSink;
class QVideoFrame;

class MediaEngine : public QObject {
    Q_OBJECT
public:
    explicit MediaEngine(QObject *parent = nullptr);
    ~MediaEngine() override;

    // m = { id, path, type: image|video, name, loop, mode, props, stamp } or null (fades out)
    void setMedia(const Json &m, int transitionMs);
    const Json &media() const { return media_; }
    bool hasMedia() const { return media_.is_object(); }
    bool isVideo() const;
    // Only the Media Inspector settings changed: apply them without restarting the video
    void updateProps(const Json &props);

    QImage frame() const { return frame_; }        // current picture of the media layer
    double opacity() const;                         // fade in/out of the media layer
    const Json &shownMedia() const { return shown_; }   // media being drawn (stays during a fade-out)

    // Background from Settings (colour, picture or looping video)
    void setBackground(const Json &bg);
    QImage backgroundFrame() const { return bgFrame_; }

    // toggle (play/pause) or restart
    void control(const QString &cmd);
    void setMuted(bool m);
    void setVolume(double v);
    bool playing() const;
    double position() const;   // seconds
    double duration() const;   // seconds

signals:
    void changed();   // a new frame or fade step: views repaint

private:
    void onFrame(const QVideoFrame &f);
    void onBgFrame(const QVideoFrame &f);
    void applyProps();
    void endVideo();
    void fadeStep();

    QMediaPlayer *player_ = nullptr;
    QAudioOutput *audio_ = nullptr;
    QVideoSink *sink_ = nullptr;
    QMediaPlayer *bgPlayer_ = nullptr;
    QVideoSink *bgSink_ = nullptr;
    Json media_, shown_, props_;
    QString key_, bgKey_;
    QImage frame_, bgFrame_;
    QElapsedTimer fadeClock_;
    int fadeMs_ = 0;
    bool fadingIn_ = false, fadingOut_ = false;
    QTimer fadeTimer_;
    bool userMuted_ = false;
};

// First frames of videos (for thumbnails and the media bin), made one at a time in the background
class VideoThumbs : public QObject {
    Q_OBJECT
public:
    static VideoThumbs &instance();
    // The cached frame, or a null image (and the video is queued; ready() is emitted later)
    QImage get(const QString &path, double at = 1.0);
    // Length of the video in seconds once known (0 = not yet)
    double duration(const QString &path) const { return durations_.value(path); }

signals:
    void ready(const QString &path);

private:
    VideoThumbs();
    void next();
    void giveUp();
    QMediaPlayer *player_ = nullptr;
    QVideoSink *sink_ = nullptr;
    QHash<QString, QImage> cache_;
    QHash<QString, double> durations_;
    QQueue<QPair<QString, double>> queue_;
    QString current_;
    double at_ = 1.0;
    QTimer timeout_;
};
