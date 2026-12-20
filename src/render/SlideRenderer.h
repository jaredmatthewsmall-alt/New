// Draws Pillar slides with QPainter: theme background objects, the text box with auto-fitting text,
// text fills (colour, gradient, picture, cut out, invert/blur, fade), the scripture reference,
// the theme background (colour, picture or video frame) and the media layer.
// Everything is designed on a 1080p stage and scaled by U = height / 1080.
#pragma once

#include "core/Common.h"

#include <QImage>
#include <QPainter>
#include <QSize>

namespace SlideRenderer {

// Output size for the settings' resolution ("auto" uses settings.autoSize, else 1920x1080)
QSize resolve(const Json &settings);

// "ko", "ja", "zh" or "" from the characters in t
QString detectLang(const QString &t);

// The theme a payload is drawn with (its own, else the default theme, else legacy settings)
Json themeFor(const Json &payload, const Json &settings);

// True if the slide uses effects that look at what's behind it (background blur, text invert/blur);
// those are drawn straight onto the finished background instead of a cached layer.
// A text box's lines with its list markers: mode "bullet" (•) or "number" (1. 2. 3.), else unchanged
QString listed(const QString &text, const QString &mode);
bool needsBackdrop(const Json &payload, const Json &settings);

// Draw the slide's text layer (objects, text box, reference). `behind` is the picture already under
// the slide, the size of the painter's device; it's needed only when needsBackdrop() is true.
void drawSlide(QPainter &p, QSize size, const Json &payload, const Json &settings, const QImage *behind = nullptr);

// The theme background from Settings: colour, then picture or video frame (cover), then darkening.
void drawBackground(QPainter &p, QSize size, const Json &settings, const QImage &picture);

// A media layer frame with the Media Inspector settings (fit, zoom, position, rotation, flip,
// opacity, colour filters, screen colour behind it). `layerOpacity` is the fade in/out.
void drawMedia(QPainter &p, QSize size, const QImage &frame, const Json &media, double layerOpacity);

// Where a picture of size `img` goes inside `target` for a fit mode (contain, cover, fill, none, scale-down)
QRectF fitRect(const QRectF &target, QSizeF img, const QString &fit);
// The Media Inspector settings of a media item with defaults filled in
Json mediaProps(const Json &media);

// A whole picture of a slide (for thumbnails, the remote and theme previews)
QImage renderImage(QSize size, const Json &payload, const Json &settings, const QImage &background = QImage(),
                   const QImage &mediaFrame = QImage(), const Json &media = Json());

// Cached image loading (thumbnails and backgrounds load the same files many times)
QImage loadImage(const QString &path);

}  // namespace SlideRenderer
