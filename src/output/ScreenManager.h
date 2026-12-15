// Opens and closes the projector and stage windows.
// settings.screens = { audience: [{ id, name, display, resolution }], stage: [{ id, name, display, layout }] }
// display: null = automatic, "window" = a normal window (for testing), or a display key (screen name).
// Each group (audience, stage) is turned on or off as a whole.
#pragma once

#include "OutputWindow.h"
#include "core/Common.h"

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QSize>

class QScreen;
class QWidget;
class MediaEngine;
class OutputWindow;
class StageView;
class VideoOutputs;

struct DisplayInfo {
    QString key;         // stable id saved in settings (screen name, plus position when names repeat)
    int index = 0;       // 1-based
    QRect bounds;
    QSize size;          // physical pixels
    bool primary = false, control = false;
    QString label;       // "Display 2 — 1920×1080 (primary)"
};

class ScreenManager : public QObject {
    Q_OBJECT
public:
    ScreenManager(MediaEngine *engine, QObject *parent = nullptr);
    ~ScreenManager() override;

    void setControlWindow(QWidget *w) { control_ = w; }
    // Full settings (the screens list, resolution, stage layouts, …); pushes them to every window
    void setSettings(const Json &settings);
    void setLive(const Json &payload);
    void setStage(const Json &stage);   // { timer, timerName, message } from the control window
    const Json &live() const { return live_; }

    void setGroup(const QString &kind, bool on);
    bool groupOn(const QString &kind) const { return kind == "stage" ? stageOn_ : audienceOn_; }
    void identify();
    void apply();

    QList<DisplayInfo> displays() const;
    // screen id -> display key or "window"
    QHash<QString, QString> targets() const;
    // Size of the main projector (for thumbnails, the remote picture)
    QSize mainAudienceSize() const;
    Json settingsFor(const QString &audienceId) const;
    Json stageFor(const QString &stageId) const;
    Json screensCfg() const;

    // The first open projector view, for screenshots (null when none is open)
    OutputWindow *firstAudience() const;
    // NDI and Blackmagic feeds of the live output
    VideoOutputs *videoOutputs() const { return video_; }
    // Off-screen stage display drawn into a picture for the control window's Stage tab
    QImage stagePreview(QSize size);

signals:
    void groupChanged(const QString &kind, bool on);
    void nav(const QString &dir);
    void displaysChanged();

private:
    QHash<QString, QScreen *> resolveTargets() const;   // screen id -> display (nullptr = window)
    QScreen *controlScreen() const;
    void createWindow(const Json &sc, OutputWindow::Kind kind, QScreen *target, int n);
    void pushTo(OutputWindow *w);
    static QString keyFor(QScreen *s);

    MediaEngine *engine_;
    QPointer<QWidget> control_;
    Json settings_ = Json::object(), live_, stage_ = Json::object();
    bool audienceOn_ = false, stageOn_ = false;
    QHash<QString, QPointer<OutputWindow>> wins_;
    StageView *stagePrev_ = nullptr;
    VideoOutputs *video_ = nullptr;
    void pushVideo();
};
