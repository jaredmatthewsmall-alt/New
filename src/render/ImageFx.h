// Image effects used by the slide renderer: blur, CSS-style colour filters, shadows.
#pragma once

#include "core/Common.h"

#include <array>

#include <QImage>
#include <QPainter>
#include <QPainterPath>

namespace ImageFx {

// Gaussian-like blur (three box blurs). radius is the CSS blur() value in pixels.
void blur(QImage &img, double radius);
QImage blurred(const QImage &img, double radius);
QImage inverted(const QImage &img);

// CSS filter chain from the Media Inspector: brightness, contrast, saturate (percent), hue (degrees),
// grayscale, sepia, invert (percent). Returns img unchanged when everything is at its default.
QImage colorFiltered(const QImage &img, const Json &props);
bool hasColorFilter(const Json &props);
// The same filter chain as one colour matrix: rows r, g, b = m[0..2]·rgb + m[3] (values 0..1).
// The GPU path passes it to a shader.
std::array<double, 12> colorMatrix(const Json &props);

// Draw a blurred, coloured copy of `path` (in the painter's current coordinates), offset by `offset`,
// like CSS text-shadow / box-shadow. clipOut: leave the inside of clipOutPath clear (box-shadow).
void drawShadow(QPainter &p, const QPainterPath &path, const QColor &color, double blurPx, QPointF offset,
                const QPainterPath *clipOutPath = nullptr);

// Draw `img` (same size as the device) clipped to `path` in the painter's current coordinates
void drawClipped(QPainter &p, const QPainterPath &path, const QImage &img);

// A transparent image the size of the painter's device
QImage deviceLayer(const QPainter &p);

}  // namespace ImageFx
