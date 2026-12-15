#include "SlideView.h"

#include "MediaLayer.h"
#include "SlideRenderer.h"
#include "gpu/Gpu.h"
#ifdef PILLAR_GPU
#include "gpu/GpuScene.h"
#endif

#include <QPainter>
#include <QResizeEvent>

SlideView::SlideView(MediaEngine *engine, QWidget *parent, bool allowGpu) : QWidget(parent), engine_(engine) {
    setAttribute(Qt::WA_OpaquePaintEvent);
    setMinimumSize(32, 18);
    anim_.setInterval(16);
    connect(&anim_, &QTimer::timeout, this, &SlideView::tick);
    if (engine_) connect(engine_, &MediaEngine::changed, this, &SlideView::refresh);
    connect(&VideoThumbs::instance(), &VideoThumbs::ready, this, &SlideView::refresh);
    clock_.start();
    // Live views (they show the engine's media) are drawn by the GPU when it's turned on
    if (engine_ && allowGpu && Gpu::enabled()) startGpu();
}

void SlideView::startGpu() {
#ifdef PILLAR_GPU
    gpu_ = new GpuScene(engine_, this);
    if (!gpu_->ok()) {
        delete gpu_;
        gpu_ = nullptr;
        return;
    }
    gpu_->widget()->setGeometry(rect());
    gpu_->widget()->show();
    // The graphics device failed later (driver reset, no adapter): carry on drawing on the CPU
    connect(gpu_, &GpuScene::failed, this, [this] { QTimer::singleShot(0, this, &SlideView::stopGpu); });
    syncGpu();
#endif
}

void SlideView::stopGpu() {
#ifdef PILLAR_GPU
    delete gpu_;
    gpu_ = nullptr;
    update();
#endif
}

QImage SlideView::grabGpuFrame() const {
#ifdef PILLAR_GPU
    if (gpu_) return gpu_->grab();
#endif
    return QImage();
}

void SlideView::refresh() {
    dirty_ = true;
    if (gpu_) syncGpu();
    else update();
}

void SlideView::syncGpu() {
#ifdef PILLAR_GPU
    if (!gpu_) return;
    GpuFrame f;
    const QSize size = renderSize();
    f.out = outputSize();
    const double t = progress();
    f.black = blackFrom_ + (blackTo_ - blackFrom_) * t;
    bool backdrop = false;
    for (Layer *l : {&prev_, &cur_})
        if (l->payload.is_object()) {
            prepare(*l, size);
            backdrop = backdrop || l->backdrop;
        }
    if (backdrop) {   // text effects that look at what's behind them: composite this one on the CPU
        f.overlay = compose(size);
        gpu_->apply(f);
        return;
    }
    const Json &bg = pj::at(settings_, "background");
    const QString type = pj::str(bg, "type", "color");
    f.bgColor = hexColor(pj::str(bg, "color", "#000000"));
    f.bgPicture = type != "color";
    f.bgDim = pj::num(bg, "dim", 0.35);
    if (type == "video" && engine_->bgVideoFrame().isValid()) f.bgVideo = true;
    else if (f.bgPicture) f.bgStill = engine_->backgroundFrame();
    f.media = engine_->shownMedia();
    f.mediaOpacity = engine_->opacity();
    if (f.media.is_object()) {
        if (pj::str(f.media, "type") == "video" && engine_->videoFrame().isValid()) f.mediaVideo = true;
        else f.mediaStill = engine_->frame();
    }
    f.text[0] = prev_.img;
    f.textAlpha[0] = prev_.payload.is_object() ? 1 - t : 0;
    f.text[1] = cur_.img;
    f.textAlpha[1] = cur_.payload.is_object() ? t : 0;
    gpu_->apply(f);
#endif
}

void SlideView::setSettings(const Json &s) {
    settings_ = s.is_object() ? s : Json::object();
    // re-render the current slide at once (no fade)
    cur_.img = QImage();
    prev_ = Layer();
    refresh();
}

int SlideView::heightForWidth(int w) const {
    QSize o = outputSize();
    return o.width() > 0 ? w * o.height() / o.width() : w * 9 / 16;
}

QSize SlideView::outputSize() const { return SlideRenderer::resolve(settings_); }

QSize SlideView::renderSize() const {
    QSize res = outputSize();
    QSize avail = (QSizeF(size()) * devicePixelRatioF()).toSize();
    QSize s = res.scaled(avail, Qt::KeepAspectRatio);
    if (s.width() > res.width() || s.height() > res.height()) s = res;
    return s.expandedTo(QSize(16, 9));
}

void SlideView::showPayload(const Json &p) {
    const bool black = pj::boolean(p, "black");
    const int dur = instant_ ? 0 : pj::integer(settings_, "transition", 400);
    // black screen fades on its own
    double curBlack = blackFrom_ + (blackTo_ - blackFrom_) * progress();
    blackFrom_ = curBlack;
    blackTo_ = black ? 1 : 0;
    black_ = black;
    prev_ = cur_;
    cur_ = Layer();
    if (p.is_object() && !pj::boolean(p, "hideText") && pj::truthy(pj::at(p, "text"))) cur_.payload = p;
    transitionMs_ = dur;
    clock_.restart();
    if (dur > 0) anim_.start();
    else { prev_ = Layer(); blackFrom_ = blackTo_; }
    refresh();
}

void SlideView::setStillMedia(const Json &m) {
    stillMedia_ = m;
    refresh();
}

double SlideView::progress() const {
    if (transitionMs_ <= 0) return 1;
    return std::clamp(clock_.elapsed() / double(transitionMs_), 0.0, 1.0);
}

void SlideView::tick() {
    if (progress() >= 1) {
        anim_.stop();
        prev_ = Layer();
        blackFrom_ = blackTo_;
    }
    refresh();
}

void SlideView::prepare(Layer &l, QSize size) {
    if (!l.payload.is_object()) return;
    if (l.size == size && (!l.img.isNull() || l.backdrop)) return;
    l.size = size;
    l.backdrop = SlideRenderer::needsBackdrop(l.payload, settings_);
    l.img = QImage();
    if (l.backdrop) return;
    l.img = QImage(size, QImage::Format_ARGB32_Premultiplied);
    l.img.fill(Qt::transparent);
    QPainter p(&l.img);
    SlideRenderer::drawSlide(p, size, l.payload, settings_);
}

QImage SlideView::compose(QSize size, bool transparent) {
    QImage frame(size, QImage::Format_ARGB32_Premultiplied);
    frame.fill(transparent ? Qt::transparent : Qt::black);
    QPainter p(&frame);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    // background and media
    QImage bgPicture;
    const Json &bg = pj::at(settings_, "background");
    if (engine_) bgPicture = engine_->backgroundFrame();
    else if (pj::str(bg, "type") == "image") bgPicture = SlideRenderer::loadImage(pj::str(bg, "file"));
    else if (pj::str(bg, "type") == "video") bgPicture = VideoThumbs::instance().get(pj::str(bg, "file"));
    if (!transparent) SlideRenderer::drawBackground(p, size, settings_, bgPicture);
    if (engine_) {
        if (engine_->shownMedia().is_object()) SlideRenderer::drawMedia(p, size, engine_->frame(), engine_->shownMedia(), engine_->opacity());
    } else if (stillMedia_.is_object()) {
        QString path = pj::str(stillMedia_, "path");
        QImage f = pj::str(stillMedia_, "type") == "video" ? VideoThumbs::instance().get(path) : SlideRenderer::loadImage(path);
        SlideRenderer::drawMedia(p, size, f, stillMedia_, 1.0);
    }
    // slide text: the old one fades out while the new one fades in
    const double t = progress();
    auto drawLayer = [&](Layer &l, double alpha) {
        if (!l.payload.is_object() || alpha <= 0.001) return;
        prepare(l, size);
        if (!l.backdrop) {
            p.setOpacity(alpha);
            p.drawImage(0, 0, l.img);
            p.setOpacity(1);
            return;
        }
        // effects that look at what's behind: draw on a copy of the picture so far, then blend it in
        p.end();
        QImage full = frame.copy();
        {
            QPainter fp(&full);
            SlideRenderer::drawSlide(fp, size, l.payload, settings_);
        }
        p.begin(&frame);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        p.setOpacity(alpha);
        p.drawImage(0, 0, full);
        p.setOpacity(1);
    };
    drawLayer(prev_, 1 - t);
    drawLayer(cur_, t);
    const double black = blackFrom_ + (blackTo_ - blackFrom_) * t;
    if (black > 0.001) {
        if (transparent) {   // for a keyer, "black" takes everything off: fade to transparent
            p.setCompositionMode(QPainter::CompositionMode_DestinationIn);
            p.fillRect(frame.rect(), QColor(0, 0, 0, int(255 * (1 - std::clamp(black, 0.0, 1.0)))));
        } else {
            p.fillRect(frame.rect(), QColor(0, 0, 0, int(255 * std::clamp(black, 0.0, 1.0))));
        }
    }
    p.end();
    return frame;
}

QImage SlideView::grabFrame(QSize maxSize) {
    QSize s = outputSize().scaled(maxSize, Qt::KeepAspectRatio);
    if (s.width() > outputSize().width()) s = outputSize();
    // separate layers at this size so the on-screen cache isn't thrown away
    Layer c = cur_, pr = prev_;
    QImage img = compose(s.expandedTo(QSize(16, 9)));
    cur_ = c;
    prev_ = pr;
    return img;
}

QImage SlideView::renderOutput(QSize size, bool transparent) {
    dirty_ = false;
    return compose(size.expandedTo(QSize(16, 9)), transparent);
}

void SlideView::resizeEvent(QResizeEvent *e) {
    QWidget::resizeEvent(e);
#ifdef PILLAR_GPU
    if (gpu_) gpu_->widget()->setGeometry(rect());
#endif
    refresh();
}

void SlideView::paintEvent(QPaintEvent *) {
    if (gpu_) return;   // the GPU scene covers the view
    QPainter p(this);
    p.fillRect(rect(), Qt::black);
    const QSize rs = renderSize();
    QImage img = compose(rs);
    QSizeF shown = QSizeF(rs).scaled(QSizeF(size()), Qt::KeepAspectRatio);
    QRectF target(QPointF((width() - shown.width()) / 2, (height() - shown.height()) / 2), shown);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(target, img);
}
