#include "ThumbCache.h"

#include "MediaLayer.h"
#include "SlideRenderer.h"

#include <QCryptographicHash>

ThumbCache &ThumbCache::instance() {
    static ThumbCache t;
    return t;
}

ThumbCache::ThumbCache() : cache_(160 * 1024 * 1024) {}

void ThumbCache::beginPaint() { paintStart_ = nowMs(); }

bool ThumbCache::budgetLeft() const { return nowMs() - paintStart_ < 60; }   // keep the window responsive

QImage ThumbCache::get(const Json &payload, const Json &settings, const Json &media, QSize size, bool allowRender) {
    const Json &bg = pj::at(settings, "background");
    QString bgPath = pj::str(bg, "file"), mPath = pj::str(media, "path");
    const bool bgVideo = pj::str(bg, "type") == "video", mVideo = pj::str(media, "type") == "video";
    QImage bgImg = pj::str(bg, "type") == "image" ? SlideRenderer::loadImage(bgPath) : bgVideo ? VideoThumbs::instance().get(bgPath) : QImage();
    QImage mImg = mPath.isEmpty() ? QImage() : mVideo ? VideoThumbs::instance().get(mPath) : SlideRenderer::loadImage(mPath);
    QCryptographicHash h(QCryptographicHash::Sha1);
    h.addData(QByteArray::fromStdString(payload.dump()));
    h.addData(QByteArray::fromStdString(pj::at(settings, "theme").dump()));
    h.addData(QByteArray::fromStdString(bg.dump()));
    h.addData(QByteArray::fromStdString(media.dump()));
    h.addData(QString("%1x%2|%3|%4").arg(size.width()).arg(size.height()).arg(bgImg.isNull()).arg(mImg.isNull()).toUtf8());
    const QString key = QString::fromLatin1(h.result().toHex());
    if (QImage *hit = cache_.object(key)) return *hit;
    if (!allowRender || !budgetLeft()) return QImage();
    QImage img = SlideRenderer::renderImage(size, payload, settings, bgImg, mImg, media);
    cache_.insert(key, new QImage(img), int(img.sizeInBytes()));
    return img;
}
