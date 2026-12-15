#include "GpuScene.h"

#include "render/ImageFx.h"
#include "render/MediaLayer.h"
#include "render/SlideRenderer.h"

#include <algorithm>

#include <QQuickWidget>
#include <QQuickWindow>
#include <QSGSimpleTextureNode>
#include <QSGTexture>
#include <QTransform>
#include <QVideoFrame>
#include <QVideoSink>

#ifdef PILLAR_HAS_RHI
#include <rhi/qrhi.h>
#endif

// ---------------------------------------------------------------------------------------------
// ImageLayer
// ---------------------------------------------------------------------------------------------
namespace {
// Owns its texture and frees it when replaced or destroyed
struct ImageNode : QSGSimpleTextureNode {
    ~ImageNode() override { delete texture(); }
};

QString apiName(QSGRendererInterface::GraphicsApi api) {
    switch (api) {
    case QSGRendererInterface::Direct3D11: return QStringLiteral("Direct3D 11");
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    case QSGRendererInterface::Direct3D12: return QStringLiteral("Direct3D 12");
#endif
    case QSGRendererInterface::Vulkan: return QStringLiteral("Vulkan");
    case QSGRendererInterface::Metal: return QStringLiteral("Metal");
    case QSGRendererInterface::OpenGL: return QStringLiteral("OpenGL");
    case QSGRendererInterface::Software: return QStringLiteral("software (no GPU)");
    default: return QStringLiteral("GPU");
    }
}
}  // namespace

ImageLayer::ImageLayer(QQuickItem *parent) : QQuickItem(parent) { setFlag(ItemHasContents, true); }

void ImageLayer::setImage(const QImage &img) {
    if (img.cacheKey() == key_ && img.isNull() == img_.isNull()) return;
    img_ = img;
    key_ = img.cacheKey();
    dirty_ = true;
    update();
}

QSGNode *ImageLayer::updatePaintNode(QSGNode *old, UpdatePaintNodeData *) {
    auto *node = static_cast<ImageNode *>(old);
    if (img_.isNull() || width() <= 0 || height() <= 0 || !window()) {
        delete node;
        return nullptr;
    }
    if (!node) {
        node = new ImageNode;
        node->setOwnsTexture(false);   // ImageNode frees it
        node->setFiltering(QSGTexture::Linear);
        dirty_ = true;
    }
    if (dirty_) {
        // Mipmapped, so big pictures stay smooth when drawn small (the Live preview)
        QSGTexture *tex = window()->createTextureFromImage(img_, QQuickWindow::CreateTextureOptions(QQuickWindow::TextureHasAlphaChannel | QQuickWindow::TextureHasMipmaps));
        if (tex) {
            tex->setFiltering(QSGTexture::Linear);
            tex->setMipmapFiltering(QSGTexture::Linear);
            QSGTexture *prev = node->texture();
            node->setTexture(tex);
            delete prev;
        }
        dirty_ = false;
    }
    node->setRect(boundingRect());
    return node;
}

// ---------------------------------------------------------------------------------------------
// GpuScene
// ---------------------------------------------------------------------------------------------
template <typename T> void GpuScene::set(const char *name, const T &v) {
    const QVariant nv = QVariant::fromValue(v);
    if (root_->property(name) != nv) root_->setProperty(name, nv);
}

GpuScene::GpuScene(MediaEngine *engine, QWidget *host) : QObject(host), engine_(engine) {
    qw_ = new QQuickWidget(host);
    qw_->setResizeMode(QQuickWidget::SizeRootObjectToView);
    qw_->setClearColor(Qt::black);
    // The view only shows pictures: clicks, keys and menus go to the window around it
    qw_->setAttribute(Qt::WA_TransparentForMouseEvents);
    qw_->setFocusPolicy(Qt::NoFocus);
    connect(qw_, &QQuickWidget::sceneGraphError, this, [this](QQuickWindow::SceneGraphError, const QString &msg) { fail(msg); });
    qw_->setSource(QUrl(QStringLiteral("qrc:/pillar/gpu/Scene.qml")));
    if (qw_->status() != QQuickWidget::Ready || !qw_->rootObject()) {
        QStringList errs;
        for (const auto &e : qw_->errors()) errs << e.toString();
        fail(errs.isEmpty() ? QStringLiteral("the scene did not load") : errs.join("; "));
        return;
    }
    root_ = qw_->rootObject();
    auto find = [this](const char *name) { return root_->findChild<QObject *>(QLatin1String(name)); };
    bgImage_ = qobject_cast<ImageLayer *>(find("bgImage"));
    mediaImage_ = qobject_cast<ImageLayer *>(find("mediaImage"));
    text_[0] = qobject_cast<ImageLayer *>(find("text0"));
    text_[1] = qobject_cast<ImageLayer *>(find("text1"));
    overlay_ = qobject_cast<ImageLayer *>(find("overlay"));
    if (QObject *v = find("bgVideo")) bgSink_ = v->property("videoSink").value<QVideoSink *>();
    if (QObject *v = find("mediaVideo")) mediaSink_ = v->property("videoSink").value<QVideoSink *>();
    if (!bgImage_ || !mediaImage_ || !text_[0] || !text_[1] || !overlay_ || !bgSink_ || !mediaSink_) {
        fail(QStringLiteral("the scene is incomplete"));
        return;
    }

    // Decoded frames go straight to the video items: no conversion to a QImage on the way
    if (engine_) {
        auto feed = [this](QVideoSink *sink, QSize &known, const QVideoFrame &f) {
            sink->setVideoFrame(f);
            if (f.isValid() && f.size() != known) {   // first frame or a new size: lay the picture out again
                known = f.size();
                setVideoGeometry();
            }
        };
        connect(engine_, &MediaEngine::videoFrameChanged, this, [this, feed](const QVideoFrame &f) { feed(mediaSink_, mediaFrameSize_, f); });
        connect(engine_, &MediaEngine::bgVideoFrameChanged, this, [this, feed](const QVideoFrame &f) { feed(bgSink_, bgFrameSize_, f); });
        mediaSink_->setVideoFrame(engine_->videoFrame());
        bgSink_->setVideoFrame(engine_->bgVideoFrame());
        if (engine_->videoFrame().isValid()) mediaFrameSize_ = engine_->videoFrame().size();
        if (engine_->bgVideoFrame().isValid()) bgFrameSize_ = engine_->bgVideoFrame().size();
    }

    // Name the graphics API and adapter in Settings once something has been drawn
    QQuickWindow *win = qw_->quickWindow();
    connect(win, &QQuickWindow::afterRendering, this, [win] {
        QString d = apiName(win->rendererInterface()->graphicsApi());
#ifdef PILLAR_HAS_RHI
        if (QRhi *rhi = win->rhi()) {
            // "NVIDIA GeForce RTX 3060"; OpenGL drivers add version details after " (", which are dropped
            const QString dev = QString::fromUtf8(rhi->driverInfo().deviceName).section(QStringLiteral(" ("), 0, 0).trimmed();
            if (!dev.isEmpty()) d += QStringLiteral(" · ") + dev;
        }
#endif
        Gpu::setDescription(d);
    }, Qt::DirectConnection);
    ok_ = true;
}

GpuScene::~GpuScene() { delete qw_; }

QWidget *GpuScene::widget() const { return qw_; }

QImage GpuScene::grab() const {
    if (!ok_) return QImage();
    QImage img = qw_->grabFramebuffer();
    if (img.isNull()) return img;
    img.setDevicePixelRatio(1);
    const QSizeF W(last_.out), view(img.size());
    const double k = std::min(view.width() / W.width(), view.height() / W.height());
    const QRectF r((view.width() - W.width() * k) / 2, (view.height() - W.height() * k) / 2, W.width() * k, W.height() * k);
    return img.copy(r.toRect()).convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

void GpuScene::fail(const QString &why) {
    if (failed_) return;
    failed_ = true;
    ok_ = false;
    Gpu::disable(why);
    emit failed();
}

// Where the picture goes: the same maths as SlideRenderer::drawMedia / drawBackground
void GpuScene::setVideoGeometry() {
    if (!root_) return;
    const QSizeF W(last_.out);
    // background: cover the screen
    QSizeF bgSize = last_.bgVideo && bgFrameSize_.isValid() ? QSizeF(bgFrameSize_) : QSizeF(last_.bgStill.size());
    set("bgRect", SlideRenderer::fitRect(QRectF(QPointF(0, 0), W), bgSize, QStringLiteral("cover")));

    // media: fit inside a screen-sized frame, then move, rotate, zoom and flip that frame
    if (!last_.media.is_object()) return;
    const Json P = SlideRenderer::mediaProps(last_.media);
    const QString fit = pj::str(P, "fit");
    QSizeF content = last_.mediaVideo && mediaFrameSize_.isValid() ? QSizeF(mediaFrameSize_) : QSizeF(last_.mediaStill.size());
    const QRectF local(-W.width() / 2, -W.height() / 2, W.width(), W.height());
    const QRectF r = SlideRenderer::fitRect(local, content, fit);
    QTransform t;
    t.translate(W.width() / 2, W.height() / 2);
    t.translate(pj::num(P, "x") / 100 * W.width(), pj::num(P, "y") / 100 * W.height());
    t.rotate(pj::num(P, "rotation"));
    const double s = pj::num(P, "scale", 100) / 100;
    t.scale(s * (pj::boolean(P, "flipH") ? -1 : 1), s * (pj::boolean(P, "flipV") ? -1 : 1));
    t.translate(local.x(), local.y());
    set("mediaBoxSize", W);
    set("mediaMatrix", QMatrix4x4(t));
    set("mediaContentRect", r.translated(-local.topLeft()));
    set("mediaClip", fit == QLatin1String("cover"));   // the CPU path clips a covering picture to its frame
}

void GpuScene::apply(const GpuFrame &f) {
    if (!ok_ || !root_) return;
    last_ = f;
    set("outSize", QSizeF(f.out));

    const bool overlay = !f.overlay.isNull();
    set("overlayOn", overlay);
    overlay_->setImage(f.overlay);
    if (overlay) return;   // the CPU picture has everything in it

    // background
    set("bgColor", f.bgColor);
    set("bgPicture", f.bgPicture && (f.bgVideo || !f.bgStill.isNull()));
    set("bgIsVideo", f.bgVideo);
    set("bgDim", f.bgPicture ? std::clamp(f.bgDim, 0.0, 1.0) : 0.0);
    bgImage_->setImage(f.bgVideo ? QImage() : f.bgStill);

    // media layer
    const bool media = f.media.is_object();
    set("mediaOpacity", media ? std::clamp(f.mediaOpacity, 0.0, 1.0) : 0.0);
    if (media) {
        const Json P = SlideRenderer::mediaProps(f.media);
        set("mediaBg", hexColor(pj::str(P, "bg", "#000000")));
        set("mediaIsVideo", f.mediaVideo);
        set("mediaHasContent", f.mediaVideo || !f.mediaStill.isNull());
        set("contentOpacity", std::clamp(pj::num(P, "opacity", 1), 0.0, 1.0));
        mediaImage_->setImage(f.mediaVideo ? QImage() : f.mediaStill);
        const bool fx = ImageFx::hasColorFilter(P);
        set("fxOn", fx);
        if (fx) {
            const auto m = ImageFx::colorMatrix(P);
            set("fx0", QVector4D(float(m[0]), float(m[1]), float(m[2]), float(m[3])));
            set("fx1", QVector4D(float(m[4]), float(m[5]), float(m[6]), float(m[7])));
            set("fx2", QVector4D(float(m[8]), float(m[9]), float(m[10]), float(m[11])));
        }
        // CSS blur radius on a 1080p design, in output pixels (the blur runs on the output-sized stage)
        set("blurSigma", pj::num(P, "blur") * f.out.height() / 1080.0);
    } else {
        mediaImage_->setImage(QImage());
    }
    setVideoGeometry();

    // slide text and black screen
    for (int i = 0; i < 2; ++i) text_[i]->setImage(f.textAlpha[i] > 0.001 ? f.text[i] : QImage());
    set("textAlpha0", std::clamp(f.textAlpha[0], 0.0, 1.0));
    set("textAlpha1", std::clamp(f.textAlpha[1], 0.0, 1.0));
    set("black", std::clamp(f.black, 0.0, 1.0));
}
