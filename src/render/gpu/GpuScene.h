// Hardware-accelerated drawing of the live views with Qt Quick: Direct3D 11 on Windows (Vulkan,
// Metal or OpenGL elsewhere). The GPU composites the background, the media layer and the slide text,
// applies the Media Inspector's colour filters and blur in shaders, and shows decoded video frames
// without converting them to pictures on the CPU first.
//
// Slide text is still drawn by SlideRenderer (QPainter) once per slide and handed over as a texture.
// Text effects that look at what's behind them (text/background invert or blur) need the finished
// picture underneath, so while one of those is on screen the view shows a CPU-composited frame instead.
#pragma once

#include "Gpu.h"
#include "core/Common.h"

#include <QImage>
#include <QMatrix4x4>
#include <QObject>
#include <QQuickItem>

class MediaEngine;
class QQuickWidget;
class QVideoFrame;
class QVideoSink;


// A Qt Quick item that shows one QImage as a texture (uploaded only when the image changes)
class ImageLayer : public QQuickItem {
    Q_OBJECT
public:
    explicit ImageLayer(QQuickItem *parent = nullptr);
    void setImage(const QImage &img);

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;

private:
    QImage img_;
    qint64 key_ = 0;
    bool dirty_ = false;
};

// What one live view shows at this moment (filled in by SlideView)
struct GpuFrame {
    QSize out{1920, 1080};       // output size: the stage everything is laid out on
    // background from Settings
    QColor bgColor = Qt::black;
    bool bgPicture = false;      // a picture or video background (not just a colour)
    bool bgVideo = false;        // use the engine's background video frames
    QImage bgStill;              // the picture (or the video's first frame until it plays)
    double bgDim = 0;
    // media layer
    Json media;                  // shown media (null = none)
    double mediaOpacity = 0;     // fade in/out
    bool mediaVideo = false;     // use the engine's video frames
    QImage mediaStill;           // picture (or the video's first frame until it plays)
    // slide text: [0] fading out, [1] fading in
    QImage text[2];
    double textAlpha[2] = {0, 0};
    // full CPU-composited picture (text effects that need the backdrop); null = GPU compositing
    QImage overlay;
    double black = 0;
};

class GpuScene : public QObject {
    Q_OBJECT
public:
    GpuScene(MediaEngine *engine, QWidget *host);
    ~GpuScene() override;

    bool ok() const { return ok_; }
    QWidget *widget() const;
    void apply(const GpuFrame &f);
    // What the GPU drew, cropped to the slide (for checks; reads the picture back from the GPU)
    QImage grab() const;

signals:
    // The graphics device could not be used (the view goes back to CPU drawing)
    void failed();

private:
    void fail(const QString &why);
    void setVideoGeometry();
    template <typename T> void set(const char *name, const T &v);

    MediaEngine *engine_;
    QQuickWidget *qw_ = nullptr;
    QObject *root_ = nullptr;
    ImageLayer *bgImage_ = nullptr, *mediaImage_ = nullptr, *text_[2] = {nullptr, nullptr}, *overlay_ = nullptr;
    QVideoSink *bgSink_ = nullptr, *mediaSink_ = nullptr;
    GpuFrame last_;
    QSize mediaFrameSize_, bgFrameSize_;
    bool ok_ = false;
    bool failed_ = false;
};
