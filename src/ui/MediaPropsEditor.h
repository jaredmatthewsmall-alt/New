// The size, colour and video/audio settings of a picture or video (fit/stretch, zoom, position,
// rotation, flip, opacity; brightness, contrast, saturation, hue, blur, …; mute, volume, speed, start
// and end, what happens at the end). Used by the Media Inspector and by Advanced Edit.
#pragma once

#include "core/Common.h"

#include <QTabWidget>
#include <functional>
#include <vector>

class QLabel;
class QWidget;

class MediaPropsEditor : public QTabWidget {
    Q_OBJECT
public:
    explicit MediaPropsEditor(QWidget *parent = nullptr);
    // Show these settings (filled in with defaults by the caller: SlideRenderer::mediaProps)
    void setProps(const Json &props, bool isVideo);
    const Json &props() const { return P_; }
    // Where the video is now, for "Set to current" (start and end points)
    void setPosition(std::function<double()> pos) { position_ = std::move(pos); }

signals:
    void changed();

private:
    void set(const char *key, const Json &v);
    void load();
    QWidget *slider(QWidget *parent, const char *k, double mn, double mx, double step, bool withNum);
    QWidget *numBox(QWidget *parent, const char *k, double mn, double mx, double step);
    QWidget *combo(QWidget *parent, const char *k, const std::vector<std::pair<QString, const char *>> &opts, bool numeric);

    Json P_ = Json::object();
    bool filling_ = false;
    std::vector<std::function<void()>> loaders_;
    std::function<double()> position_;
    QWidget *videoForm_ = nullptr;
    QLabel *notVideo_ = nullptr;
};
