#include "ImageFx.h"

#include <QtMath>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace ImageFx {

namespace {

// One horizontal + vertical box blur pass on premultiplied ARGB32
void boxBlurPass(QImage &img, int r) {
    if (r < 1) return;
    const int w = img.width(), h = img.height();
    std::vector<uint32_t> line(std::max(w, h));
    const int div = 2 * r + 1;
    auto pass = [&](int count, int len, auto get, auto set) {
        for (int i = 0; i < count; ++i) {
            for (int k = 0; k < len; ++k) line[k] = get(i, k);
            int sa = 0, sr = 0, sg = 0, sb = 0;
            auto add = [&](uint32_t px, int sign) {
                sa += sign * int(qAlpha(px)); sr += sign * int(qRed(px)); sg += sign * int(qGreen(px)); sb += sign * int(qBlue(px));
            };
            for (int k = -r; k <= r; ++k) add(line[std::clamp(k, 0, len - 1)], 1);
            for (int k = 0; k < len; ++k) {
                set(i, k, qRgba(sr / div, sg / div, sb / div, sa / div));
                add(line[std::clamp(k + r + 1, 0, len - 1)], 1);
                add(line[std::clamp(k - r, 0, len - 1)], -1);
            }
        }
    };
    uchar *bits = img.bits();
    const qsizetype bpl = img.bytesPerLine();
    auto px = [&](int x, int y) -> uint32_t & { return reinterpret_cast<uint32_t *>(bits + y * bpl)[x]; };
    pass(h, w, [&](int y, int x) { return px(x, y); }, [&](int y, int x, uint32_t v) { px(x, y) = v; });
    pass(w, h, [&](int x, int y) { return px(x, y); }, [&](int x, int y, uint32_t v) { px(x, y) = v; });
}

}  // namespace

void blur(QImage &img, double radius) {
    if (radius < 0.5 || img.isNull()) return;
    if (img.format() != QImage::Format_ARGB32_Premultiplied) img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    // Large blurs: work on a smaller copy (much faster, looks the same)
    double scale = 1.0;
    if (radius > 8) scale = std::max(0.08, 8.0 / radius);
    QImage work = scale < 1 ? img.scaled(std::max(1, int(img.width() * scale)), std::max(1, int(img.height() * scale)), Qt::IgnoreAspectRatio,
                                         Qt::SmoothTransformation)
                            : img;
    if (work.format() != QImage::Format_ARGB32_Premultiplied) work = work.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    // CSS blur(r) is a Gaussian with sigma = r; three box blurs of this size approximate it
    double sigma = radius * scale;
    int box = std::max(1, int(std::lround(std::sqrt(12.0 * sigma * sigma / 3.0 + 1.0) / 2.0)));
    for (int i = 0; i < 3; ++i) boxBlurPass(work, box);
    img = scale < 1 ? work.scaled(img.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation) : work;
}

QImage blurred(const QImage &img, double radius) {
    QImage copy = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    blur(copy, radius);
    return copy;
}

QImage inverted(const QImage &img) {
    QImage copy = img.convertToFormat(QImage::Format_ARGB32);
    copy.invertPixels(QImage::InvertRgb);
    return copy.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

bool hasColorFilter(const Json &P) {
    return pj::num(P, "brightness", 100) != 100 || pj::num(P, "contrast", 100) != 100 || pj::num(P, "saturate", 100) != 100 ||
           pj::num(P, "hue") != 0 || pj::num(P, "grayscale") != 0 || pj::num(P, "sepia") != 0 || pj::num(P, "invert") != 0;
}

std::array<double, 12> colorMatrix(const Json &P) {
    // Compose the CSS filters (each an affine colour transform) into one 3x4 matrix, in CSS order
    using M = std::array<double, 12>;   // rows: r, g, b = m[0..2]*rgb + m[3]
    M m = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    auto then = [&](const M &f) {   // m = f ∘ m
        M o{};
        for (int r = 0; r < 3; ++r) {
            for (int c = 0; c < 3; ++c) o[r * 4 + c] = f[r * 4] * m[c] + f[r * 4 + 1] * m[4 + c] + f[r * 4 + 2] * m[8 + c];
            o[r * 4 + 3] = f[r * 4] * m[3] + f[r * 4 + 1] * m[7] + f[r * 4 + 2] * m[11] + f[r * 4 + 3];
        }
        m = o;
    };
    auto lin = [](double a, double b, double c, double d, double e, double f, double g, double h, double i) { return M{a, b, c, 0, d, e, f, 0, g, h, i, 0}; };
    double br = pj::num(P, "brightness", 100) / 100.0;
    if (br != 1) then(lin(br, 0, 0, 0, br, 0, 0, 0, br));
    double ct = pj::num(P, "contrast", 100) / 100.0;
    if (ct != 1) then(M{ct, 0, 0, 0.5 - 0.5 * ct, 0, ct, 0, 0.5 - 0.5 * ct, 0, 0, ct, 0.5 - 0.5 * ct});
    double s = pj::num(P, "saturate", 100) / 100.0;
    if (s != 1)
        then(lin(0.213 + 0.787 * s, 0.715 - 0.715 * s, 0.072 - 0.072 * s, 0.213 - 0.213 * s, 0.715 + 0.285 * s, 0.072 - 0.072 * s,
                 0.213 - 0.213 * s, 0.715 - 0.715 * s, 0.072 + 0.928 * s));
    double hue = qDegreesToRadians(pj::num(P, "hue"));
    if (hue != 0) {
        double c = std::cos(hue), sn = std::sin(hue);
        then(lin(0.213 + c * 0.787 - sn * 0.213, 0.715 - c * 0.715 - sn * 0.715, 0.072 - c * 0.072 + sn * 0.928,
                 0.213 - c * 0.213 + sn * 0.143, 0.715 + c * 0.285 + sn * 0.140, 0.072 - c * 0.072 - sn * 0.283,
                 0.213 - c * 0.213 - sn * 0.787, 0.715 - c * 0.715 + sn * 0.715, 0.072 + c * 0.928 + sn * 0.072));
    }
    double g = std::clamp(pj::num(P, "grayscale") / 100.0, 0.0, 1.0);
    if (g) then(lin(0.2126 + 0.7874 * (1 - g), 0.7152 - 0.7152 * (1 - g), 0.0722 - 0.0722 * (1 - g), 0.2126 - 0.2126 * (1 - g),
                    0.7152 + 0.2848 * (1 - g), 0.0722 - 0.0722 * (1 - g), 0.2126 - 0.2126 * (1 - g), 0.7152 - 0.7152 * (1 - g),
                    0.0722 + 0.9278 * (1 - g)));
    double sp = std::clamp(pj::num(P, "sepia") / 100.0, 0.0, 1.0);
    if (sp) then(lin(0.393 + 0.607 * (1 - sp), 0.769 - 0.769 * (1 - sp), 0.189 - 0.189 * (1 - sp), 0.349 - 0.349 * (1 - sp),
                     0.686 + 0.314 * (1 - sp), 0.168 - 0.168 * (1 - sp), 0.272 - 0.272 * (1 - sp), 0.534 - 0.534 * (1 - sp),
                     0.131 + 0.869 * (1 - sp)));
    double inv = std::clamp(pj::num(P, "invert") / 100.0, 0.0, 1.0);
    if (inv) then(M{1 - 2 * inv, 0, 0, inv, 0, 1 - 2 * inv, 0, inv, 0, 0, 1 - 2 * inv, inv});
    return m;
}

QImage colorFiltered(const QImage &src, const Json &P) {
    if (!hasColorFilter(P)) return src;
    const std::array<double, 12> m = colorMatrix(P);
    QImage img = src.convertToFormat(QImage::Format_ARGB32);
    // integer matrix for speed (fixed point, 1/1024)
    std::array<int, 12> k{};
    for (int i = 0; i < 12; ++i) k[i] = int(std::lround(m[i] * 1024 * ((i % 4 == 3) ? 255 : 1)));
    for (int y = 0; y < img.height(); ++y) {
        QRgb *row = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            QRgb p = row[x];
            int r = qRed(p), gg = qGreen(p), b = qBlue(p);
            int nr = (k[0] * r + k[1] * gg + k[2] * b + k[3]) >> 10;
            int ng = (k[4] * r + k[5] * gg + k[6] * b + k[7]) >> 10;
            int nb = (k[8] * r + k[9] * gg + k[10] * b + k[11]) >> 10;
            row[x] = qRgba(std::clamp(nr, 0, 255), std::clamp(ng, 0, 255), std::clamp(nb, 0, 255), qAlpha(p));
        }
    }
    return img;
}

QImage deviceLayer(const QPainter &p) {
    QPaintDevice *d = p.device();
    QImage layer(d ? d->width() : 1, d ? d->height() : 1, QImage::Format_ARGB32_Premultiplied);
    layer.fill(Qt::transparent);
    return layer;
}

void drawShadow(QPainter &p, const QPainterPath &path, const QColor &color, double blurPx, QPointF offset, const QPainterPath *clipOutPath) {
    if (path.isEmpty() || color.alpha() == 0) return;
    const QTransform tf = p.transform();
    QPainterPath dev = tf.map(path.translated(offset));
    double pad = blurPx * 2 + 2;
    QRectF bounds = dev.boundingRect().adjusted(-pad, -pad, pad, pad);
    if (QPaintDevice *d = p.device()) bounds = bounds.intersected(QRectF(0, 0, d->width(), d->height()).adjusted(-pad, -pad, pad, pad));
    if (bounds.width() < 1 || bounds.height() < 1) return;
    QImage layer(bounds.size().toSize() + QSize(1, 1), QImage::Format_ARGB32_Premultiplied);
    layer.fill(Qt::transparent);
    {
        QPainter lp(&layer);
        lp.setRenderHint(QPainter::Antialiasing);
        lp.translate(-bounds.topLeft());
        lp.fillPath(dev, color);
    }
    // CSS shadows' blur radius is twice the Gaussian's sigma
    blur(layer, blurPx / 2.0);
    p.save();
    if (clipOutPath) {
        QPainterPath all;
        all.addRect(tf.inverted().mapRect(QRectF(bounds)).adjusted(-pad, -pad, pad, pad));
        p.setClipPath(all.subtracted(*clipOutPath), Qt::IntersectClip);
    }
    p.resetTransform();
    p.drawImage(bounds.topLeft(), layer);
    p.restore();
}

void drawClipped(QPainter &p, const QPainterPath &path, const QImage &img) {
    p.save();
    p.setClipPath(path, Qt::IntersectClip);
    p.resetTransform();
    p.drawImage(0, 0, img);
    p.restore();
}

}  // namespace ImageFx
