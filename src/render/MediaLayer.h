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
#include <QVideoFrame>

class QMediaPlayer;
class QAudioOutput;
class QAudioDevice;
class QVideoSink;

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

    // Current picture of the media layer. Video frames stay as decoded (on the GPU when hardware
    // decoding is used) and are turned into a QImage only when a CPU-drawn view asks for one.
    QImage frame() const;
    // The decoded video frame for GPU views (invalid until the video's first frame arrives)
    QVideoFrame videoFrame() const { return vframe_; }
    QVideoFrame bgVideoFrame() const { return bgVframe_; }
    double opacity() const;                         // fade in/out of the media layer
    const Json &shownMedia() const { return shown_; }   // media being drawn (stays during a fade-out)

    // Background from Settings (colour, picture or looping video)
    void setBackground(const Json &bg);
    QImage backgroundFrame() const;

    // toggle (play/pause) or restart
    void control(const QString &cmd);
    void setMuted(bool m);
    void setVolume(double v);
    // Where media sound plays (a null device = the system's default)
    void setAudioDevice(const QAudioDevice &d);
    QAudioDevice audioDevice() const;
    bool playing() const;
    double position() const;   // seconds
    double duration() const;   // seconds
    // `path` is on screen and hasn't finished: showing it again should let it keep going
    bool stillShowing(const QString &path) const;

signals:
    void changed();   // a new frame or fade step: views repaint
    // A new decoded frame (or an invalid frame when the video goes away), for GPU views
    void videoFrameChanged(const QVideoFrame &f);
    void bgVideoFrameChanged(const QVideoFrame &f);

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
    QVideoFrame vframe_, bgVframe_;
    mutable QImage frame_, bgFrame_;   // stills, thumbnails, or the converted video frame
    mutable bool frameStale_ = false, bgStale_ = false;
    void setVideoFrame(const QVideoFrame &f);
    void setBgVideoFrame(const QVideoFrame &f);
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
