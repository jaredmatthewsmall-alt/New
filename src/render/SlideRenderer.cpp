#include "SlideRenderer.h"

#include "ImageFx.h"
#include "core/Themes.h"

#include <QCache>
#include <QFileInfo>
#include <QGlyphRun>
#include <QImageReader>
#include <QMutex>
#include <QPainterPathStroker>
#include <QRawFont>
#include <QRegularExpression>
#include <QTextLayout>
#include <QtMath>
#include <cmath>

namespace SlideRenderer {

QRectF fitRect(const QRectF &target, QSizeF img, const QString &fit) {
    if (img.isEmpty()) return target;
    if (fit == "fill") return target;
    double s = std::min(target.width() / img.width(), target.height() / img.height());
    if (fit == "cover") s = std::max(target.width() / img.width(), target.height() / img.height());
    if (fit == "none") s = 1.0;
    if (fit == "scale-down") s = std::min(1.0, s);
    QSizeF sz(img.width() * s, img.height() * s);
    return QRectF(target.center().x() - sz.width() / 2, target.center().y() - sz.height() / 2, sz.width(), sz.height());
}

namespace {

const QStringList kFallbackFamilies = {"Segoe UI", "Malgun Gothic", QString::fromUtf8("맑은 고딕"), "Yu Gothic UI", "Yu Gothic", "Meiryo",
                                       QString::fromUtf8("メイリオ"), "Noto Sans CJK KR", "Noto Sans CJK JP", "Microsoft YaHei", "Arial", "DejaVu Sans"};

QFont makeFont(const QString &family, int weight, bool italic, int px, double letterSpacing) {
    QFont f;
    QStringList fams = {family};
    for (const QString &x : kFallbackFamilies) if (x != family) fams << x;
    f.setFamilies(fams);
    f.setPixelSize(std::max(1, px));
    f.setWeight(QFont::Weight(std::clamp(weight, 1, 1000)));
    f.setItalic(italic);
    f.setHintingPreference(QFont::PreferNoHinting);
    f.setStyleStrategy(QFont::PreferAntialias);
    if (letterSpacing != 0) f.setLetterSpacing(QFont::AbsoluteSpacing, letterSpacing);
    f.setKerning(true);
    return f;
}

// Korean breaks lines only between words (CSS word-break: keep-all): glue syllables together
QString keepAllKorean(const QString &s) {
    QString out;
    out.reserve(s.size() * 2);
    auto hangul = [](QChar c) { ushort u = c.unicode(); return (u >= 0xac00 && u <= 0xd7af) || (u >= 0x1100 && u <= 0x11ff); };
    for (int i = 0; i < s.size(); ++i) {
        out += s[i];
        if (i + 1 < s.size() && hangul(s[i]) && !s[i + 1].isSpace() && (hangul(s[i + 1]) || s[i + 1].isLetterOrNumber()))
            out += QChar(0x2060);   // word joiner
    }
    return out;
}

QString applyCaps(const QString &s, const QString &caps) {
    if (caps == "upper") return s.toUpper();
    if (caps == "lower") return s.toLower();
    if (caps == "title") {
        QString out = s;
        bool start = true;
        for (int i = 0; i < out.size(); ++i) {
            if (out[i].isSpace()) { start = true; continue; }
            if (start) out[i] = out[i].toUpper();
            start = false;
        }
        return out;
    }
    return s;
}

struct TextStyle {
    QString family;
    int weight = 600;
    bool italic = false, underline = false, strike = false;
    QString caps, align, lang;
    double lineHeight = 1.22, letterSpacing = 0;
};

// One run of text with optional verse numbers
struct TextSource {
    QString text;
    const Json *parts = nullptr;   // [{n, text}]
    bool showNumbers = false;
};

struct Laid {
    QPainterPath path;      // the text (top-left of the text block at 0,0)
    QPainterPath numbers;   // verse numbers (drawn a little fainter)
    double width = 0;       // widest line
    double height = 0;      // lines * line height
    bool overflow = false;  // a word didn't fit the width
};

Laid layoutText(const TextSource &src, const TextStyle &st, int px, double width, bool noWrap) {
    Laid out;
    QString str;
    QList<QTextLayout::FormatRange> formats;
    const QFont font = makeFont(st.family, st.weight, st.italic, px, st.letterSpacing);
    if (src.parts && src.parts->is_array() && !src.parts->empty()) {
        QTextCharFormat small;
        small.setFont(makeFont(st.family, st.weight, st.italic, std::max(1, px / 2), st.letterSpacing));
        const int n = int(src.parts->size());
        for (int i = 0; i < n; ++i) {
            const Json &part = (*src.parts)[i];
            if (src.showNumbers && !pj::at(part, "n").is_null()) {
                QString num = pj::str(part, "n") + QChar(0x2009);
                formats.append({int(str.size()), int(num.size()), small});
                str += num;
            }
            str += applyCaps(pj::str(part, "text"), st.caps) + (i < n - 1 ? " " : "");
        }
    } else {
        str = applyCaps(src.text, st.caps);
    }
    if (st.lang == "ko") {
        // keep format ranges in step with the inserted joiners
        QString glued;
        QList<QTextLayout::FormatRange> moved;
        std::vector<int> map(str.size() + 1);
        QString k = keepAllKorean(str);
        int j = 0;
        for (int i = 0; i < str.size(); ++i) {
            map[i] = j;
            ++j;
            if (j < k.size() && k[j] == QChar(0x2060) && (i + 1 >= str.size() || str[i + 1] != QChar(0x2060))) ++j;
        }
        map[str.size()] = k.size();
        for (auto f : formats) { int a = map[f.start], b = map[f.start + f.length]; f.start = a; f.length = b - a; moved << f; }
        str = k;
        formats = moved;
    }
    str.replace('\n', QChar::LineSeparator);

    QTextLayout layout(str, font);
    QTextOption opt;
    opt.setWrapMode(noWrap ? QTextOption::NoWrap : QTextOption::WordWrap);
    opt.setAlignment(st.align == "justify" ? Qt::AlignJustify : Qt::AlignLeft);
    opt.setUseDesignMetrics(true);
    layout.setTextOption(opt);
    layout.setFormats(formats);
    layout.setCacheEnabled(true);

    const double lineBox = st.lineHeight * px;
    double y = 0;
    layout.beginLayout();
    for (;;) {
        QTextLine line = layout.createLine();
        if (!line.isValid()) break;
        line.setLineWidth(noWrap ? 1e6 : width);
        line.setPosition(QPointF(0, y + (lineBox - (line.ascent() + line.descent())) / 2));
        y += lineBox;
    }
    layout.endLayout();
    out.height = y;

    const double mainSize = px;
    for (int li = 0; li < layout.lineCount(); ++li) {
        QTextLine line = layout.lineAt(li);
        const double w = line.naturalTextWidth();
        out.width = std::max(out.width, w);
        if (w > width + 0.5) out.overflow = true;
        const int end = line.textStart() + line.textLength();
        const bool lastOfPara = li == layout.lineCount() - 1 || (end > 0 && end <= str.size() && str[end - 1] == QChar::LineSeparator);
        double x = 0;
        if (st.align == "center" || (st.align == "justify" && lastOfPara)) x = (width - w) / 2;
        else if (st.align == "right") x = width - w;
        const auto runs = line.glyphRuns();
        for (const QGlyphRun &run : runs) {
            const QRawFont raw = run.rawFont();
            const bool isNum = raw.pixelSize() < mainSize * 0.8;
            const auto idx = run.glyphIndexes();
            const auto pos = run.positions();
            QPainterPath &target = isNum ? out.numbers : out.path;
            const double rise = isNum ? -mainSize * 0.35 : 0;
            for (int g = 0; g < idx.size(); ++g) {
                QPainterPath gp = raw.pathForGlyph(idx[g]);
                if (!gp.isEmpty()) target.addPath(gp.translated(pos[g].x() + x, pos[g].y() + rise));
            }
        }
        if (st.underline || st.strike) {
            const double base = line.y() + line.ascent();
            const double th = std::max(1.0, mainSize / 14.0);
            if (st.underline) out.path.addRect(QRectF(x, base + mainSize * 0.12, w, th));
            if (st.strike) out.path.addRect(QRectF(x, base - mainSize * 0.3, w, th));
        }
    }
    out.path.setFillRule(Qt::WindingFill);
    out.numbers.setFillRule(Qt::WindingFill);
    return out;
}

// Largest size from min..max whose layout fits w x h (binary search, like the original)
int fitSize(const TextSource &src, const TextStyle &st, int lo, int hi, double w, double h, bool noWrap) {
    int best = lo;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        Laid l = layoutText(src, st, mid, w, noWrap);
        if (l.height <= h + 0.5 && !l.overflow && l.width <= w + 0.5) { best = mid; lo = mid + 1; }
        else hi = mid - 1;
    }
    return best;
}

// CSS linear-gradient(angle) over rect: start and end points
std::pair<QPointF, QPointF> gradientLine(const QRectF &r, double angleDeg) {
    double a = qDegreesToRadians(angleDeg);
    QPointF dir(std::sin(a), -std::cos(a));
    double len = std::abs(r.width() * std::sin(a)) + std::abs(r.height() * std::cos(a));
    QPointF c = r.center();
    return {c - dir * (len / 2), c + dir * (len / 2)};
}

void drawCover(QPainter &p, const QRectF &target, const QImage &img) {
    if (img.isNull()) return;
    double s = std::max(target.width() / img.width(), target.height() / img.height());
    QSizeF sz(img.width() * s, img.height() * s);
    QRectF r(target.center().x() - sz.width() / 2, target.center().y() - sz.height() / 2, sz.width(), sz.height());
    p.save();
    p.setClipRect(target, Qt::IntersectClip);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(r, img);
    p.restore();
}

void drawFit(QPainter &p, const QRectF &target, const QImage &img, const QString &fit) {
    if (img.isNull()) return;
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    if (fit == "cover") return drawCover(p, target, img);
    p.drawImage(fitRect(target, QSizeF(img.size()), fit), img);
}

// Painting context: the target image and a painter on it. Effects that need what's already drawn
// take a snapshot (the painter is paused for a moment).
struct Ctx {
    QImage *img;
    QPainter *p;
    QSize size;
    double U;
    QImage snapshot() {
        p->end();
        QImage copy = img->copy();
        p->begin(img);
        p->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
        return copy;
    }
};

QRectF boxRect(const Json &b, QSize size) {
    return QRectF(pj::num(b, "x") / 100 * size.width(), pj::num(b, "y") / 100 * size.height(), pj::num(b, "w") / 100 * size.width(),
                  pj::num(b, "h") / 100 * size.height());
}

// Move the painter to the box's centre, rotated; returns the box rect in those coordinates
QRectF enterBox(QPainter &p, const QRectF &r, double rotation) {
    p.translate(r.center());
    if (rotation) p.rotate(rotation);
    return QRectF(-r.width() / 2, -r.height() / 2, r.width(), r.height());
}

QPainterPath roundRect(const QRectF &r, double radius) {
    QPainterPath path;
    if (radius > 0) path.addRoundedRect(r, std::min(radius, std::min(r.width(), r.height()) / 2), std::min(radius, std::min(r.width(), r.height()) / 2));
    else path.addRect(r);
    return path;
}

// The box itself: shadow, fill (with optional holes), border; feathered if asked
void paintBoxFill(QPainter &p, const QRectF &local, const Json &b, double U, bool cutout, const QPainterPath *holes, const QPainterPath *outline = nullptr) {
    const double radius = pj::num(b, "radius") * U;
    const QPainterPath shape = outline ? *outline : roundRect(local, radius);
    const Json &fill = pj::at(b, "fill"), &stroke = pj::at(b, "stroke"), &shadow = pj::at(b, "shadow");
    const bool fillOn = pj::boolean(fill, "on");
    auto paint = [&](QPainter &q) {
        if (pj::boolean(shadow, "on"))
            ImageFx::drawShadow(q, shape, hexColor(pj::at(shadow, "color"), pj::num(shadow, "alpha", 0.6)), pj::num(shadow, "blur", 40) * U,
                                QPointF(pj::num(shadow, "x") * U, pj::num(shadow, "y", 12) * U), &shape);
        if (fillOn || cutout) {
            QColor c = hexColor(pj::at(fill, "color"), fillOn ? pj::num(fill, "alpha", 0.6) : 1.0);
            if (holes && !holes->isEmpty()) {
                // letters punched out of the fill
                QImage layer = ImageFx::deviceLayer(q);
                QPainter lp(&layer);
                lp.setRenderHint(QPainter::Antialiasing);
                lp.setTransform(q.transform());
                lp.fillPath(shape, c);
                lp.setCompositionMode(QPainter::CompositionMode_DestinationOut);
                lp.fillPath(*holes, Qt::black);
                lp.end();
                q.save();
                q.resetTransform();
                q.drawImage(0, 0, layer);
                q.restore();
            } else {
                q.fillPath(shape, c);
            }
        }
        if (pj::boolean(stroke, "on")) {
            double w = pj::num(stroke, "width", 4) * U;
            QPen pen(hexColor(pj::at(stroke, "color")), w);
            pen.setJoinStyle(Qt::MiterJoin);
            q.setPen(pen);
            q.setBrush(Qt::NoBrush);
            if (outline) {
                QPainterPath inner;
                inner.addEllipse(local.adjusted(w / 2, w / 2, -w / 2, -w / 2));
                q.drawPath(inner);
            } else {
                q.drawPath(roundRect(local.adjusted(w / 2, w / 2, -w / 2, -w / 2), std::max(0.0, radius - w / 2)));
            }
            q.setPen(Qt::NoPen);
        }
    };
    const Json &feather = pj::at(b, "feather");
    if (pj::boolean(feather, "on")) {
        QImage layer = ImageFx::deviceLayer(p);
        QPainter lp(&layer);
        lp.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        lp.setTransform(p.transform());
        lp.setOpacity(1);
        paint(lp);
        lp.end();
        ImageFx::blur(layer, pj::num(feather, "amount", 30) * U);
        p.save();
        p.resetTransform();
        p.drawImage(0, 0, layer);
        p.restore();
    } else {
        paint(p);
    }
}

struct TextBoxArgs {
    TextSource src;
    QString reference;   // main box only
    QString lang;
    bool isMain = false;
};

void drawTextBox(Ctx &c, const Json &T, const TextBoxArgs &a) {
    QPainter &p = *c.p;
    const double U = c.U;
    const Json &b = pj::at(T, "box"), &t = pj::at(T, "text"), &r = pj::at(T, "ref");
    const QRectF rect = boxRect(b, c.size);
    if (rect.width() < 1 || rect.height() < 1) return;
    const QString fillMode = pj::str(t, "fillMode", "color");
    QString fxMask, fxFilter;
    const bool cutout = fillMode == "cutout";
    const bool fx = Themes::isFxMode(fillMode, &fxMask, &fxFilter);
    const bool needBehind = fx || pj::boolean(pj::at(b, "blur"), "on");
    QImage behind;
    if (needBehind) behind = c.snapshot();   // before any transform is set

    TextStyle st;
    st.family = pj::str(t, "font", "Segoe UI");
    st.weight = pj::boolean(t, "bold") ? std::max(700, pj::integer(t, "weight", 600)) : pj::integer(t, "weight", 600);
    st.italic = pj::boolean(t, "italic");
    st.underline = pj::boolean(t, "underline");
    st.strike = pj::boolean(t, "strike");
    st.caps = pj::str(t, "caps", "none");
    st.align = pj::str(t, "align", "center");
    st.lineHeight = pj::num(t, "lineHeight", 1.22);
    st.letterSpacing = pj::num(t, "letterSpacing") * U;
    st.lang = a.lang.isEmpty() ? detectLang(a.src.text) : a.lang;

    // ----- layout -----
    const double pad = pj::num(b, "padding", 20) * U;
    const QRectF local0(-rect.width() / 2, -rect.height() / 2, rect.width(), rect.height());
    const QRectF inner = local0.adjusted(pad, pad, -pad, -pad);
    const QString refPos = pj::str(r, "position", "bottom");
    const bool showRef = a.isMain && !a.reference.isEmpty() && pj::boolean(r, "show", true);
    const double refPx = std::max(1.0, std::round(pj::num(r, "size", 46) * U));
    TextStyle refSt = st;
    refSt.weight = 600;
    refSt.caps = "none";
    refSt.underline = refSt.strike = false;
    refSt.italic = false;
    refSt.lineHeight = 1.25;
    refSt.letterSpacing = 0;
    refSt.align = st.align == "justify" ? "center" : st.align;
    Laid refBelow;
    double refBelowH = 0;
    if (showRef && refPos == "below") {
        refBelow = layoutText({a.reference, nullptr, false}, refSt, int(refPx), std::max(1.0, inner.width()), false);
        refBelowH = refBelow.height + refPx * 0.4;
    }
    const int max = int(std::lround(pj::num(t, "size", 110) * U));
    const bool keepLines = !(a.src.parts && a.src.parts->is_array() && !a.src.parts->empty()) && a.src.text.contains('\n');
    const double bw = std::max(1.0, inner.width()), bh = std::max(1.0, inner.height() - refBelowH);
    int size = max;
    bool noWrap = false;
    if (pj::str(t, "scaling", "fit") != "none") {
        const int lo = std::max(8, int(std::lround(16 * U)));
        if (keepLines) {
            int s = fitSize(a.src, st, std::min(lo, max), max, bw, bh, true);
            if (s >= max * 0.6) { size = s; noWrap = true; }
            else size = fitSize(a.src, st, std::min(lo, max), max, bw, bh, false);
        } else {
            size = fitSize(a.src, st, std::min(lo, max), max, bw, bh, false);
        }
    }
    Laid laid = layoutText(a.src, st, std::max(1, size), bw, noWrap);
    const double block = laid.height + refBelowH;
    const QString valign = pj::str(t, "valign", "middle");
    double top = inner.top();
    if (valign == "middle") top = inner.top() + (inner.height() - block) / 2;
    else if (valign == "bottom") top = inner.bottom() - block;
    const QRectF textRect(inner.left(), top, inner.width(), laid.height);
    QPainterPath textPath = laid.path.translated(textRect.topLeft());
    QPainterPath numPath = laid.numbers.translated(textRect.topLeft());
    QPainterPath refPath = refBelow.path.translated(inner.left(), top + laid.height + refPx * 0.4);

    // ----- draw -----
    p.save();
    p.setOpacity(p.opacity() * pj::num(b, "opacity", 1));
    const QRectF local = enterBox(p, rect, pj::num(b, "rotation"));
    const double radius = pj::num(b, "radius") * U;
    const QPainterPath shape = roundRect(local, radius);

    // background blur behind the box
    const Json &bblur = pj::at(b, "blur");
    if (pj::boolean(bblur, "on") && !behind.isNull())
        ImageFx::drawClipped(p, shape, ImageFx::blurred(behind, pj::num(bblur, "amount", 24) * U));

    // letters (and the reference under them) as one shape, for cut-outs and effects
    QPainterPath letters = textPath;
    letters.addPath(numPath);
    if (showRef && refPos == "below") letters.addPath(refPath);
    const Json &tstroke = pj::at(t, "stroke");
    if ((cutout || fx) && pj::boolean(tstroke, "on")) {
        QPainterPathStroker sk;
        sk.setWidth(pj::num(tstroke, "width", 3) * U);
        letters = letters.united(sk.createStroke(letters));
    }

    paintBoxFill(p, local, b, U, cutout, cutout ? &letters : nullptr);

    if (fx && !behind.isNull()) {
        // what the effect filters: everything under the box, including its own fill
        QImage base = behind;
        {
            QPainter bp(&base);
            bp.setRenderHint(QPainter::Antialiasing);
            bp.setTransform(p.transform());
            paintBoxFill(bp, local, b, U, false, nullptr);
        }
        QImage processed = fxFilter == "invert" ? ImageFx::inverted(base)
                                                : ImageFx::blurred(base, std::max(1.0, pj::num(pj::at(t, "fx"), "blur", 14)) * U);
        if (fxMask == "text") {
            ImageFx::drawClipped(p, letters, processed);
        } else {
            QImage layer = ImageFx::deviceLayer(p);
            QPainter lp(&layer);
            lp.setRenderHint(QPainter::Antialiasing);
            lp.setClipPath(p.transform().map(shape));
            lp.drawImage(0, 0, processed);
            lp.setClipping(false);
            lp.setTransform(p.transform());
            lp.setCompositionMode(QPainter::CompositionMode_DestinationOut);
            lp.fillPath(letters, Qt::black);
            lp.end();
            p.save();
            p.resetTransform();
            p.drawImage(0, 0, layer);
            p.restore();
        }
    }

    // ----- the text itself (clipped to the box, like overflow: hidden) -----
    p.setClipRect(local, Qt::IntersectClip);
    const QColor color = hexColor(pj::at(t, "color"));
    const Json &shadow = pj::at(t, "shadow");
    const bool shadowOn = pj::boolean(shadow, "on");
    auto drawShadowOf = [&](QPainter &q, const QPainterPath &path) {
        if (shadowOn)
            ImageFx::drawShadow(q, path, hexColor(pj::at(shadow, "color"), pj::num(shadow, "alpha", 0.85)), pj::num(shadow, "blur", 18) * U,
                                QPointF(pj::num(shadow, "x") * U, pj::num(shadow, "y", 4) * U));
    };
    auto drawStroke = [&](QPainter &q, const QPainterPath &path) {
        if (!pj::boolean(tstroke, "on")) return;
        QPen pen(hexColor(pj::at(tstroke, "color")), pj::num(tstroke, "width", 3) * U);
        pen.setJoinStyle(Qt::RoundJoin);
        q.strokePath(path, pen);
    };
    QPainterPath allText = textPath;
    allText.addPath(numPath);
    if (!cutout && !fx) {
        const bool fade = fillMode == "fade";
        QImage layer;
        QPainter *q = &p;
        QPainter lp;
        if (fade) {   // draw into a layer, then fade it out with a gradient mask
            layer = ImageFx::deviceLayer(p);
            lp.begin(&layer);
            lp.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
            lp.setTransform(p.transform());
            q = &lp;
        }
        drawShadowOf(*q, allText);
        drawStroke(*q, allText);
        if (fillMode == "gradient") {
            const Json &g = pj::at(t, "gradient");
            auto [a0, a1] = gradientLine(textRect, pj::num(g, "angle", 180));
            QLinearGradient grad(a0, a1);
            grad.setColorAt(0, hexColor(pj::at(g, "from")));
            grad.setColorAt(1, hexColor(pj::at(g, "to")));
            q->fillPath(textPath, grad);
            q->fillPath(numPath, grad);
        } else if (fillMode == "media" && pj::truthy(pj::at(t, "media"))) {
            QImage img = loadImage(pj::str(t, "media"));
            q->save();
            q->setClipPath(allText, Qt::IntersectClip);
            drawCover(*q, textRect, img);
            q->restore();
        } else {
            q->fillPath(textPath, color);
            QColor nc = color;
            nc.setAlphaF(nc.alphaF() * 0.75);
            q->fillPath(numPath, nc);
        }
        if (fade) {
            const Json &f = pj::at(t, "fade");
            auto [a0, a1] = gradientLine(textRect, pj::num(f, "angle", 180));
            QLinearGradient grad(a0, a1);
            grad.setColorAt(0, QColor(0, 0, 0, 255));
            grad.setColorAt(1, QColor(0, 0, 0, int(255 * std::clamp(pj::num(f, "to", 0.15), 0.0, 1.0))));
            lp.setCompositionMode(QPainter::CompositionMode_DestinationIn);
            lp.setClipping(false);
            lp.fillRect(local.adjusted(-local.width(), -local.height(), local.width(), local.height()), grad);
            lp.end();
            p.save();
            p.resetTransform();
            p.drawImage(0, 0, layer);
            p.restore();
        }
    }

    // ----- reference under the text -----
    if (showRef && refPos == "below" && !cutout && !fx) {
        QColor rc = fillMode == "gradient" ? hexColor(pj::path(t, "gradient.from")) : color;
        rc.setAlphaF(rc.alphaF() * 0.9);
        drawShadowOf(p, refPath);
        p.fillPath(refPath, rc);
    }
    p.restore();

    // ----- reference at the top or bottom of the screen -----
    if (showRef && (refPos == "top" || refPos == "bottom")) {
        TextStyle rs = refSt;
        rs.align = "center";
        rs.letterSpacing = refPx * 0.02;
        const double w = c.size.width() - 220 * U;
        Laid rl = layoutText({a.reference, nullptr, false}, rs, int(refPx), std::max(1.0, w), false);
        double y = refPos == "top" ? 30 * U : c.size.height() - 50 * U - rl.height;
        QPainterPath path = rl.path.translated(110 * U, y);
        QColor rc = fillMode == "gradient" ? hexColor(pj::path(t, "gradient.from")) : color;
        rc.setAlphaF(rc.alphaF() * 0.9);
        ImageFx::drawShadow(p, path, QColor(0, 0, 0, int(255 * 0.85)), 10 * U, QPointF(0, 3 * U));
        p.fillPath(path, rc);
    }
}

void drawShape(Ctx &c, const Json &O) {
    QPainter &p = *c.p;
    const Json &b = pj::at(O, "box");
    const QRectF rect = boxRect(b, c.size);
    if (rect.width() < 0.5 || rect.height() < 0.5) return;
    QImage behind;
    if (pj::boolean(pj::at(b, "blur"), "on")) behind = c.snapshot();
    p.save();
    p.setOpacity(p.opacity() * pj::num(b, "opacity", 1));
    const QRectF local = enterBox(p, rect, pj::num(b, "rotation"));
    const QString kind = pj::str(O, "shape", "rect");
    if (kind == "line" && pj::str(O, "type") != "image") {
        // a line across the middle of its box, in the border's colour and width (the fill's if the border is off)
        const Json &stroke = pj::at(b, "stroke"), &fill = pj::at(b, "fill");
        const bool so = pj::boolean(stroke, "on");
        const QColor col = so ? hexColor(pj::at(stroke, "color")) : hexColor(pj::at(fill, "color"), pj::num(fill, "alpha", 1));
        QPen pen(col, std::max(1.0, pj::num(stroke, "width", 6) * c.U), Qt::SolidLine, Qt::RoundCap);
        const QLineF ln(local.left(), local.center().y(), local.right(), local.center().y());
        if (pj::boolean(pj::at(b, "shadow"), "on")) {
            const Json &sh = pj::at(b, "shadow");
            QPainterPathStroker st;
            st.setWidth(pen.widthF());
            st.setCapStyle(Qt::RoundCap);
            QPainterPath lp;
            lp.moveTo(ln.p1());
            lp.lineTo(ln.p2());
            const QPainterPath outline = st.createStroke(lp);
            ImageFx::drawShadow(p, outline, hexColor(pj::at(sh, "color"), pj::num(sh, "alpha", 0.6)), pj::num(sh, "blur", 40) * c.U,
                                QPointF(pj::num(sh, "x") * c.U, pj::num(sh, "y", 12) * c.U), &outline);
        }
        p.setPen(pen);
        p.drawLine(ln);
        p.setPen(Qt::NoPen);
        p.restore();
        return;
    }
    QPainterPath shape;
    if (kind == "ellipse") shape.addEllipse(local);
    else shape = roundRect(local, pj::num(b, "radius") * c.U);
    if (!behind.isNull()) ImageFx::drawClipped(p, shape, ImageFx::blurred(behind, pj::num(pj::at(b, "blur"), "amount", 24) * c.U));
    paintBoxFill(p, local, b, c.U, false, nullptr, kind == "ellipse" ? &shape : nullptr);
    if (pj::str(O, "type") == "image" && pj::truthy(pj::at(O, "media"))) {
        QImage img = loadImage(pj::str(O, "media"));
        p.save();
        p.setClipPath(shape, Qt::IntersectClip);
        drawFit(p, local, img, pj::str(O, "fit", "contain"));
        p.restore();
    }
    p.restore();
}

}  // namespace

QSize resolve(const Json &settings) {
    QString r = pj::str(settings, "resolution", "1920x1080");
    if (r == "auto") {
        const Json &a = pj::at(settings, "autoSize");
        int w = pj::integer(a, "w"), h = pj::integer(a, "h");
        return w > 0 && h > 0 ? QSize(w, h) : QSize(1920, 1080);
    }
    static const QRegularExpression re(R"(^(\d+)x(\d+)$)");
    auto m = re.match(r);
    return m.hasMatch() ? QSize(m.captured(1).toInt(), m.captured(2).toInt()) : QSize(1920, 1080);
}

QString detectLang(const QString &t) {
    bool ko = false, zh = false;
    for (QChar ch : t) {
        ushort u = ch.unicode();
        if (u >= 0x3040 && u <= 0x30ff) return "ja";
        if ((u >= 0xac00 && u <= 0xd7af) || (u >= 0x1100 && u <= 0x11ff)) ko = true;
        if (u >= 0x4e00 && u <= 0x9fff) zh = true;
    }
    return ko ? "ko" : zh ? "zh" : "";
}

Json themeFor(const Json &payload, const Json &settings) {
    const Json &own = pj::at(payload, "theme");
    if (pj::truthy(own)) return Themes::normTheme(own);
    const Json &def = pj::at(settings, "theme");
    if (pj::truthy(def)) return Themes::normTheme(def);
    return Themes::fromLegacy(settings);
}

// A text box's list setting: "bullet" puts • before each line, "number" 1. 2. 3. (blank lines are skipped)
QString listed(const QString &text, const QString &mode) {
    if (mode != "bullet" && mode != "number") return text;
    QStringList lines = text.split('\n');
    int n = 0;
    for (QString &l : lines) {
        if (l.trimmed().isEmpty()) continue;
        ++n;
        l = (mode == "bullet" ? QString::fromUtf8("\u2022  ") : QString::number(n) + ".  ") + l;
    }
    return lines.join('\n');
}

bool needsBackdrop(const Json &payload, const Json &settings) {
    if (!pj::truthy(pj::at(payload, "text"))) return false;
    Json T = themeFor(payload, settings);
    if (pj::boolean(pj::path(T, "box.blur"), "on") || Themes::isFxMode(pj::str(pj::at(T, "text"), "fillMode"))) return true;
    Json objs = pj::at(T, "objects").is_array() ? pj::at(T, "objects") : Json::array();
    for (const auto &b : pj::at(payload, "boxes")) objs.push_back(b);
    for (const auto &o : objs)
        if (pj::str(o, "id") != "main" && (pj::boolean(pj::path(o, "box.blur"), "on") || Themes::isFxMode(pj::str(pj::at(o, "text"), "fillMode"))))
            return true;
    return false;
}

void drawSlide(QPainter &painter, QSize size, const Json &payload, const Json &settings, const QImage *) {
    // The painter must be painting on a QImage (so effects can read what's under them)
    QImage *img = dynamic_cast<QImage *>(painter.device());
    if (!img || !pj::truthy(pj::at(payload, "text"))) return;
    // No save()/restore() here: effects pause the painter (end/begin) to read the picture under them
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
    painter.setPen(Qt::NoPen);
    Ctx c{img, &painter, size, size.height() / 1080.0};
    const Json T = themeFor(payload, settings);
    // Layers, bottom to top. "main" is the slide's own text; if it isn't in the list it goes on top.
    Json list = pj::at(T, "objects").is_array() ? pj::at(T, "objects") : Json::array();
    bool hasMain = false;
    for (const auto &o : list) if (pj::str(o, "id") == "main") hasMain = true;
    if (!hasMain) list.push_back({{"id", "main"}});
    // a picture or video slide with only text boxes on it: the boxes alone, over the picture
    if (pj::boolean(payload, "boxesOnly")) list = Json::array();
    // a slide with its own objects and no words (Edit): its objects, without an empty words box
    const bool noMain = pj::boolean(payload, "noMain");
    // a picture or video on the slide takes the place of the theme's own background
    const bool overMedia = pj::boolean(payload, "overMedia");
    // text boxes added on this slide (Advanced Edit ▸ Objects) go on top
    for (const auto &b : pj::at(payload, "boxes")) list.push_back(b);
    const int idx = pj::integer(payload, "idx", -1);
    for (const auto &o : list) {
        if (pj::str(o, "id") == "main") {
            if (!noMain && pj::boolean(pj::at(T, "box"), "visible", true)) {
                TextBoxArgs a;
                a.src = {pj::str(payload, "text"), &pj::at(payload, "parts"), pj::boolean(payload, "showNumbers")};
                a.reference = pj::str(payload, "reference");
                a.lang = pj::str(payload, "lang");
                a.isMain = true;
                drawTextBox(c, T, a);
            }
            continue;
        }
        const Json O = Themes::normObject(o);
        if (!pj::boolean(pj::at(O, "box"), "visible", true)) continue;
        if (overMedia && pj::str(O, "type") != "text") {
            const Json &bx = pj::at(O, "box");
            if (pj::num(bx, "x") <= 0.5 && pj::num(bx, "y") <= 0.5 && pj::num(bx, "x") + pj::num(bx, "w") >= 99.5 &&
                pj::num(bx, "y") + pj::num(bx, "h") >= 99.5)
                continue;   // the whole-slide background shape
        }
        const Json &slides = pj::at(O, "slides");
        if (slides.is_array() && !slides.empty()) {
            bool on = false;
            for (const auto &s : slides) if (pj::toNumber(s, -99) == idx) on = true;
            if (!on) continue;
        }
        if (pj::str(O, "type") == "text") {
            TextBoxArgs a;
            const QString content = listed(pj::str(O, "content"), pj::str(pj::at(O, "text"), "list"));
            a.src = {content.isEmpty() ? " " : content, nullptr, false};
            a.lang = detectLang(content);
            drawTextBox(c, O, a);
        } else {
            drawShape(c, O);
        }
    }
}

void drawBackground(QPainter &p, QSize size, const Json &settings, const QImage &picture) {
    const Json &bg = pj::at(settings, "background");
    const QRectF all(QPointF(0, 0), QSizeF(size));
    p.fillRect(all, hexColor(pj::str(bg, "color", "#000000")));
    const QString type = pj::str(bg, "type", "color");
    if (type == "color") return;
    if (!picture.isNull()) drawCover(p, all, picture);
    p.fillRect(all, QColor(0, 0, 0, int(255 * std::clamp(pj::num(bg, "dim", 0.35), 0.0, 1.0))));
}

Json mediaProps(const Json &m) {
    Json P = {{"fit", ""}, {"scale", 100}, {"x", 0}, {"y", 0}, {"rotation", 0}, {"flipH", false}, {"flipV", false}, {"opacity", 1}, {"bg", "#000000"},
              {"brightness", 100}, {"contrast", 100}, {"saturate", 100}, {"hue", 0}, {"blur", 0}, {"grayscale", 0}, {"sepia", 0}, {"invert", 0},
              {"mute", false}, {"volume", 1}, {"rate", 1}, {"in", 0}, {"out", 0}, {"endAction", ""}};
    const Json &props = pj::at(m, "props");
    if (props.is_object())
        for (auto it = props.begin(); it != props.end(); ++it) P[it.key()] = it.value();
    if (pj::str(P, "fit").isEmpty()) P["fit"] = pj::str(m, "mode") == "background" ? "cover" : "contain";
    if (pj::str(P, "endAction").isEmpty()) P["endAction"] = pj::boolean(m, "loop") ? "loop" : "hold";
    return P;
}

void drawMedia(QPainter &p, QSize size, const QImage &frame, const Json &media, double layerOpacity) {
    if (layerOpacity <= 0) return;
    const Json P = mediaProps(media);
    const QRectF all(QPointF(0, 0), QSizeF(size));
    p.save();
    p.setOpacity(layerOpacity);
    p.fillRect(all, hexColor(pj::str(P, "bg", "#000000")));
    if (!frame.isNull()) {
        QImage img = ImageFx::colorFiltered(frame, P);
        const double blurPx = pj::num(P, "blur") * size.height() / 1080.0;
        p.translate(all.center());
        p.translate(pj::num(P, "x") / 100 * size.width(), pj::num(P, "y") / 100 * size.height());
        p.rotate(pj::num(P, "rotation"));
        const double s = pj::num(P, "scale", 100) / 100;
        p.scale(s * (pj::boolean(P, "flipH") ? -1 : 1), s * (pj::boolean(P, "flipV") ? -1 : 1));
        p.setOpacity(layerOpacity * std::clamp(pj::num(P, "opacity", 1), 0.0, 1.0));
        const QRectF local(-size.width() / 2.0, -size.height() / 2.0, size.width(), size.height());
        if (blurPx > 0.5) {
            // blur the frame as drawn, so it fades at its edges like CSS blur()
            QImage layer(size, QImage::Format_ARGB32_Premultiplied);
            layer.fill(Qt::transparent);
            QPainter lp(&layer);
            lp.setTransform(p.transform());
            drawFit(lp, local, img, pj::str(P, "fit"));
            lp.end();
            ImageFx::blur(layer, blurPx);
            p.resetTransform();
            p.drawImage(0, 0, layer);
        } else {
            drawFit(p, local, img, pj::str(P, "fit"));
        }
    }
    p.restore();
}

QImage renderImage(QSize size, const Json &payload, const Json &settings, const QImage &background, const QImage &mediaFrame, const Json &media) {
    QImage img(size, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::black);
    QPainter p(&img);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    drawBackground(p, size, settings, background);
    const bool withMedia = media.is_object() && (!mediaFrame.isNull() || pj::truthy(pj::at(media, "path")));
    if (withMedia) drawMedia(p, size, mediaFrame, media, 1.0);
    if (withMedia && !payload.contains("overMedia")) {
        Json p2 = payload;
        p2["overMedia"] = true;
        drawSlide(p, size, p2, settings);
    } else {
        drawSlide(p, size, payload, settings);
    }
    p.end();
    return img;
}

QImage loadImage(const QString &path) {
    if (path.isEmpty()) return QImage();
    static QCache<QString, QImage> cache(256 * 1024 * 1024);   // bytes
    static QMutex mutex;
    QMutexLocker lock(&mutex);
    if (QImage *hit = cache.object(path)) return *hit;
    QImageReader reader(path);
    reader.setAutoTransform(true);
    // very large photos: keep at most 4K
    QSize s = reader.size();
    if (s.isValid() && (s.width() > 3840 || s.height() > 2160)) reader.setScaledSize(s.scaled(3840, 2160, Qt::KeepAspectRatio));
    QImage img = reader.read();
    if (img.isNull()) return img;
    img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    cache.insert(path, new QImage(img), int(std::min<qsizetype>(img.sizeInBytes(), INT_MAX)));
    return img;
}

}  // namespace SlideRenderer
