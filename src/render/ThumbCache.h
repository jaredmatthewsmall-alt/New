// Slide thumbnails: rendered on demand and kept (they're drawn again every time a list repaints).
#pragma once

#include "core/Common.h"

#include <QCache>
#include <QImage>
#include <QObject>

class ThumbCache : public QObject {
    Q_OBJECT
public:
    static ThumbCache &instance();

    // A thumbnail of payload (+ optional media) with settings at size, or null if it isn't made yet
    // and the time budget for this paint is used up (ask again on the next paint).
    QImage get(const Json &payload, const Json &settings, const Json &media, QSize size, bool allowRender = true);
    // Start a new paint: thumbnails made from now on count against a fresh time budget
    void beginPaint();
    bool budgetLeft() const;
    void clear() { cache_.clear(); }

private:
    ThumbCache();
    QCache<QString, QImage> cache_;
    qint64 paintStart_ = 0;
};
