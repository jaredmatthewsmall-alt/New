#include "StageView.h"

#include "core/I18n.h"
#include "core/StageTimer.h"
#include "render/SlideRenderer.h"
#include "render/SlideView.h"

#include <QDateTime>
#include <QPainter>
#include <QTextLayout>

namespace {

const QColor kBlue("#011f53"), kYellow("#fdc906"), kLine("#3b3f45"), kLight("#c3c7ce");

QFont stageFont(double px, int weight = 600) {
    QFont f;
    f.setFamilies({"Segoe UI", "Malgun Gothic", "Yu Gothic UI", "Meiryo", "Noto Sans CJK KR", "Arial"});
    f.setPixelSize(std::max(1, int(px)));
    f.setWeight(QFont::Weight(weight));
    return f;
}

// Height of text wrapped to width w at font f (line height lh)
QSizeF measure(const QString &text, const QFont &f, double w, double lh) {
    QFontMetricsF fm(f);
    double lineH = f.pixelSize() * lh, maxW = 0, h = 0;
    for (const QString &para : text.split('\n')) {
        QTextLayout layout(para, f);
        QTextOption o;
        o.setWrapMode(QTextOption::WordWrap);
        layout.setTextOption(o);
        layout.beginLayout();
        int lines = 0;
        for (;;) {
            QTextLine l = layout.createLine();
            if (!l.isValid()) break;
            l.setLineWidth(w);
            maxW = std::max(maxW, l.naturalTextWidth());
            ++lines;
        }
        layout.endLayout();
        h += std::max(1, lines) * lineH;
    }
    return {maxW, h};
}

// Largest font (up to max px) whose text fits r; draws it there
void drawFit(QPainter &p, const QRectF &r, const QString &text, double maxPx, const QColor &color, int weight, Qt::Alignment align,
             double lh = 1.18) {
    if (text.isEmpty() || r.width() < 4 || r.height() < 4) return;
    int lo = 12, hi = std::max(12, int(maxPx)), best = lo;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        QSizeF s = measure(text, stageFont(mid, weight), r.width(), lh);
        if (s.height() <= r.height() && s.width() <= r.width() + 0.5) { best = mid; lo = mid + 1; }
        else hi = mid - 1;
    }
    QFont f = stageFont(best, weight);
    QSizeF s = measure(text, f, r.width(), lh);
    double y = r.top();
    if (align & Qt::AlignVCenter) y = r.top() + (r.height() - s.height()) / 2;
    else if (align & Qt::AlignBottom) y = r.bottom() - s.height();
    p.save();
    p.setClipRect(r);
    p.setFont(f);
    p.setPen(color);
    const double lineH = best * lh;
    for (const QString &para : text.split('\n')) {
        QTextLayout layout(para, f);
        QTextOption o;
        o.setWrapMode(QTextOption::WordWrap);
        layout.setTextOption(o);
        layout.beginLayout();
        QList<QTextLine> lines;
        for (;;) {
            QTextLine l = layout.createLine();
            if (!l.isValid()) break;
            l.setLineWidth(r.width());
            lines << l;
        }
        layout.endLayout();
        if (lines.isEmpty()) { y += lineH; continue; }
        for (QTextLine &l : lines) {
            double x = r.left();
            if (align & Qt::AlignHCenter) x = r.left() + (r.width() - l.naturalTextWidth()) / 2;
            else if (align & Qt::AlignRight) x = r.right() - l.naturalTextWidth();
            l.draw(&p, QPointF(x - l.x(), y + (lineH - l.height()) / 2 - l.y()));
            y += lineH;
        }
    }
    p.restore();
}

void drawLine(QPainter &p, const QRectF &r, const QString &text, double px, const QColor &color, int weight, Qt::Alignment align) {
    p.save();
    p.setFont(stageFont(px, weight));
    p.setPen(color);
    QString el = QFontMetricsF(p.font()).elidedText(text, Qt::ElideRight, r.width());
    p.drawText(r, align | Qt::AlignVCenter | Qt::TextSingleLine, el);
    p.restore();
}

bool blinkOn(int periodMs) { return (QDateTime::currentMSecsSinceEpoch() / (periodMs / 2)) % 2 == 0; }

}  // namespace

const std::vector<std::pair<QString, QString>> &StageView::builtinLayouts() {
    static const std::vector<std::pair<QString, QString>> l = {
        {"standard", "Current + Next"}, {"slides", "Slide images"}, {"lyrics", "Lyrics (large)"}, {"speaker", "Speaker timer"}};
    return l;
}

StageView::StageView(MediaEngine *engine, QWidget *parent) : QWidget(parent), engine_(engine) {
    setAttribute(Qt::WA_OpaquePaintEvent);
    curView_ = new SlideView(engine_, this);
    nextView_ = new SlideView(nullptr, this);
    curView_->setInstant(true);
    nextView_->setInstant(true);
    curView_->hide();
    nextView_->hide();
    tick_.setInterval(250);
    connect(&tick_, &QTimer::timeout, this, qOverload<>(&QWidget::update));
    tick_.start();
}

void StageView::setSettings(const Json &s) {
    settings_ = s;
    curView_->setSettings(s);
    nextView_->setSettings(s);
    update();
}

void StageView::setLive(const Json &p) {
    live_ = p.is_object() ? p : Json::object();
    const bool hidden = pj::boolean(live_, "hideText") || pj::boolean(live_, "black");
    curView_->showPayload(hidden ? Json{{"text", ""}} : live_);
    QString next = pj::str(live_, "nextText");
    nextView_->showPayload(next.isEmpty() ? Json{{"text", ""}} : Json{{"text", ss(next)}});
    update();
}

void StageView::setStage(const Json &s) {
    stage_ = s.is_object() ? s : Json::object();
    relayout();
    update();
}

QString StageView::layoutName() const {
    QString l = pj::str(stage_, "layout", "standard");
    if (l.startsWith("custom:")) return pj::at(stage_, "custom").is_object() ? "custom" : "standard";
    for (auto &[k, v] : builtinLayouts()) if (k == l) return l;
    return "standard";
}

void StageView::resizeEvent(QResizeEvent *) { relayout(); }

QRectF StageView::placeSlide(SlideView *v, const QRectF &r) {
    QSizeF s = QSizeF(16, 9).scaled(r.size(), Qt::KeepAspectRatio);
    QRectF out(r.center().x() - s.width() / 2, r.center().y() - s.height() / 2, s.width(), s.height());
    v->setGeometry(out.toRect());
    v->show();
    return out;
}

void StageView::relayout() {
    // slide pictures are child widgets; everything else is painted
    const QString lay = layoutName();
    curView_->hide();
    nextView_->hide();
    const double W = width(), H = height(), vh = H / 100, vw = W / 100;
    if (lay == "slides") {
        double top = 9 * vh + 2 * vh;
        double bottom = H - (pj::str(live_, "notes").isEmpty() ? 2 * vh : 12 * vh);
        double lbl = 3 * vh;
        placeSlide(curView_, QRectF(1.4 * vw, top + lbl, W / 2 - 2.8 * vw, bottom - top - lbl));
        placeSlide(nextView_, QRectF(W / 2 + 1.4 * vw, top + lbl, W / 2 - 2.8 * vw, bottom - top - lbl));
    } else if (lay == "custom") {
        for (const auto &o : pj::at(pj::at(stage_, "custom"), "objects")) {
            QString t = pj::str(o, "type");
            if (t != "curslide" && t != "nextslide") continue;
            QRectF r(pj::num(o, "x") * vw, pj::num(o, "y") * vh, pj::num(o, "w") * vw, pj::num(o, "h") * vh);
            double pad = 0.7 * vh;
            r.adjust(pad, pad + (pj::boolean(o, "label") ? 2.4 * vh : 0), -pad, -pad);
            placeSlide(t == "curslide" ? curView_ : nextView_, r);
        }
    }
}

void StageView::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    const double W = width(), H = height(), vh = H / 100, vw = W / 100;
    const QString lang = I18n::lang();
    const QString lay = layoutName();
    // ----- content -----
    Json L = live_;
    if (sample_) {
        L = {{"text", "Amazing grace! How sweet the sound\nThat saved a wretch like me!"}, {"nextText", "I once was lost, but now am found;\nWas blind, but now I see."},
             {"notes", "Slow down on the last line"}, {"label", "Amazing Grace — Verse 1"}, {"position", "1 / 8"}};
    }
    const bool hidden = pj::boolean(L, "hideText") || pj::boolean(L, "black");
    const QString cur = hidden ? QString() : pj::str(L, "text");
    const QString next = pj::str(L, "nextText");
    const QString notes = pj::str(L, "notes");
    const QString title = pj::str(L, "label"), position = pj::str(L, "position");
    const QString clock = StageTimer::clock(QDateTime::currentDateTime(), pj::boolean(settings_, "clock24"), lang);
    const Json &timer = pj::at(stage_, "timer");
    const bool hasTimer = timer.is_object() && pj::str(timer, "mode") != "off";
    const long long tv = hasTimer ? StageTimer::value(timer) : 0;
    const QString timerText = hasTimer ? StageTimer::format(tv) : QString();
    const bool countup = pj::str(timer, "mode") == "countup";
    const bool over = hasTimer && !countup && tv < 0, warn = hasTimer && !countup && tv >= 0 && tv <= 60;
    const bool idle = hasTimer && !pj::boolean(timer, "running") && pj::str(timer, "mode") != "totime";
    const Json &msg = pj::at(stage_, "message");
    const bool msgOn = (pj::boolean(msg, "on") && !pj::str(msg, "text").isEmpty()) || (sample_ && lay == "custom");
    const QString msgText = sample_ && !pj::boolean(msg, "on") ? I18n::t("Message to the stage") : pj::str(msg, "text");
    const bool msgFlash = pj::boolean(msg, "flash");

    auto timerColor = [&] { return over ? kBlue : warn ? kYellow : idle ? kLight : QColor(Qt::white); };
    auto drawTimer = [&](const QRectF &r, double px, Qt::Alignment al) {
        if (!hasTimer) return;
        if (over) {
            QFontMetricsF fm(stageFont(px, 700));
            double w = fm.horizontalAdvance(timerText) + 2 * vw;
            QRectF box(al & Qt::AlignHCenter ? r.center().x() - w / 2 : al & Qt::AlignRight ? r.right() - w : r.left(), r.center().y() - px * 0.6, w, px * 1.2);
            QColor bg = kYellow;
            if (!blinkOn(1000)) bg.setAlphaF(0.45);
            p.setPen(Qt::NoPen);
            p.setBrush(bg);
            p.drawRoundedRect(box, 0.8 * vh, 0.8 * vh);
            drawLine(p, box, timerText, px, kBlue, 700, Qt::AlignHCenter);
        } else {
            drawLine(p, r, timerText, px, timerColor(), 700, al);
        }
    };
    // message banner: returns its height
    auto drawMsg = [&](double y) -> double {
        if (!msgOn) return 0;
        QFont f = stageFont(6.5 * vh, 800);
        QSizeF s = measure(msgText, f, W - 6 * vw, 1.2);
        double h = s.height() + 4 * vh;
        QColor bg = kYellow, fg = kBlue;
        if (msgFlash && !blinkOn(1200)) { bg.setAlphaF(0.45); fg.setAlphaF(0.45); }
        p.fillRect(QRectF(0, y, W, h), bg);
        drawFit(p, QRectF(3 * vw, y + 2 * vh, W - 6 * vw, h - 4 * vh), msgText, 6.5 * vh, fg, 800, Qt::AlignHCenter | Qt::AlignVCenter, 1.2);
        return h;
    };
    auto drawBar = [&]() -> double {
        double h = 9 * vh;
        p.fillRect(QRectF(0, 0, W, h), kBlue);
        p.fillRect(QRectF(0, h - 0.4 * vh, W, 0.4 * vh), kYellow);
        QFont cf = stageFont(6 * vh, 700);
        double clockW = QFontMetricsF(cf).horizontalAdvance(clock) + 1 * vw;
        double timerW = hasTimer ? QFontMetricsF(cf).horizontalAdvance(timerText) + 3 * vw : 0;
        double right = W - 1.8 * vw;
        drawLine(p, QRectF(right - clockW, 0, clockW, h), clock, 6 * vh, Qt::white, 700, Qt::AlignRight);
        right -= clockW + 2 * vw;
        drawTimer(QRectF(right - timerW, 0, timerW, h), 6 * vh, Qt::AlignRight);
        if (hasTimer) right -= timerW + 2 * vw;
        QRectF tr(1.8 * vw, 0, right - 1.8 * vw, h);
        p.setFont(stageFont(3.4 * vh, 600));
        QString t = title;
        double tw = QFontMetricsF(p.font()).horizontalAdvance(t);
        drawLine(p, tr, t, 3.4 * vh, Qt::white, 600, Qt::AlignLeft);
        if (!position.isEmpty()) drawLine(p, QRectF(tr.left() + tw + 1 * vw, 0, tr.width() - tw - 1 * vw, h), position, 3.4 * vh, kLight, 400, Qt::AlignLeft);
        return h;
    };
    auto drawLabel = [&](double x, double y, const QString &t, const QColor &c) {
        QFont f = stageFont(1.7 * vh, 600);
        f.setCapitalization(QFont::AllUppercase);
        f.setLetterSpacing(QFont::AbsoluteSpacing, 0.18 * 1.7 * vh);
        p.setFont(f);
        p.setPen(c);
        p.drawText(QPointF(x, y + 1.7 * vh), I18n::t(t));
        return 2.5 * vh;
    };
    auto drawNotes = [&](const QRectF &area) -> double {   // at the bottom of area; returns height
        if (notes.isEmpty()) return 0;
        QSizeF s = measure(notes, stageFont(3.2 * vh, 600), area.width() - 2.5 * vw, 1.25);
        double h = s.height() + 1.2 * vh;
        QRectF r(area.left(), area.bottom() - h, area.width(), h);
        p.fillRect(r, QColor(253, 201, 6, 20));
        p.fillRect(QRectF(r.left(), r.top(), 0.5 * vw, r.height()), kYellow);
        drawFit(p, r.adjusted(1.5 * vw, 0.6 * vh, -1 * vw, -0.6 * vh), notes, 3.2 * vh, kYellow, 600, Qt::AlignLeft | Qt::AlignTop, 1.25);
        return h + 1.2 * vh;
    };

    // ----- custom layout -----
    if (lay == "custom") {
        const Json &def = pj::at(stage_, "custom");
        p.fillRect(rect(), hexColor(pj::str(def, "bg", "#000000")));
        for (const auto &o : pj::at(def, "objects")) {
            const QString type = pj::str(o, "type");
            QRectF r(pj::num(o, "x") * vw, pj::num(o, "y") * vh, pj::num(o, "w") * vw, pj::num(o, "h") * vh);
            if (type == "message" && !msgOn) continue;
            QString bg = pj::str(o, "bg");
            if (!bg.isEmpty() && pj::at(o, "bgOn") != Json(false)) p.fillRect(r, hexColor(bg, pj::num(o, "bgAlpha", 1)));
            if (pj::boolean(o, "border")) {
                double bw = std::max(1.0, pj::num(o, "borderWidth", 3)) * H / 1080;
                QPen pen(hexColor(pj::str(o, "borderColor", "#fdc906")), bw);
                pen.setJoinStyle(Qt::MiterJoin);
                p.setPen(pen);
                p.setBrush(Qt::NoBrush);
                p.drawRect(r.adjusted(bw / 2, bw / 2, -bw / 2, -bw / 2));
            }
            QRectF inner = r.adjusted(0.8 * vw, 0.6 * vh, -0.8 * vw, -0.6 * vh);
            if (pj::boolean(o, "label")) {
                static const QHash<QString, QString> lbl = {{"current", "Current"}, {"next", "Next"}, {"notes", "Notes"}, {"clock", "Clock"},
                                                            {"timer", "Timer"}, {"message", "Message"}, {"title", "Slide"},
                                                            {"curslide", "Current slide"}, {"nextslide", "Next slide"}};
                QString lt = pj::str(o, "labelText");
                QFont f = stageFont(1.6 * vh, 700);
                f.setCapitalization(QFont::AllUppercase);
                f.setLetterSpacing(QFont::AbsoluteSpacing, 0.14 * 1.6 * vh);
                p.setFont(f);
                p.setPen(hexColor(pj::str(o, "labelColor", "#fdc906")));
                p.drawText(QPointF(inner.left(), inner.top() + 1.6 * vh), lt.isEmpty() ? I18n::t(lbl.value(type)) : lt);
                inner.setTop(inner.top() + 2.4 * vh);
            }
            if (type == "curslide" || type == "nextslide") continue;
            QString text;
            QColor color = hexColor(pj::str(o, "color", "#ffffff"));
            if (type == "current") text = cur;
            else if (type == "next") text = next;
            else if (type == "notes") text = notes;
            else if (type == "clock") text = clock;
            else if (type == "timer") { text = sample_ && !hasTimer ? "05:00" : timerText; if (hasTimer && (over || warn)) color = kYellow; }
            else if (type == "message") text = msgText;
            else if (type == "title") text = title;
            else text = pj::str(o, "text");
            if (type == "message" && msgFlash && !blinkOn(1200)) color.setAlphaF(0.45);
            QString al = pj::str(o, "align", "left"), va = pj::str(o, "valign", "middle");
            Qt::Alignment a = (al == "center" ? Qt::AlignHCenter : al == "right" ? Qt::AlignRight : Qt::AlignLeft) |
                              (va == "top" ? Qt::AlignTop : va == "bottom" ? Qt::AlignBottom : Qt::AlignVCenter);
            drawFit(p, inner, text, pj::num(o, "size", 80) * H / 1080, color, pj::at(o, "bold") == Json(false) ? 500 : 700, a, 1.15);
        }
        return;
    }

    p.fillRect(rect(), Qt::black);
    if (lay == "standard") {
        double y = drawBar();
        y += drawMsg(y);
        QRectF left(0, y, W * 0.64, H - y), right(W * 0.64, y, W * 0.36, H - y);
        p.fillRect(right, QColor("#0c0d10"));
        p.fillRect(QRectF(right.left(), right.top(), 0.3 * vh, right.height()), kLine);
        QRectF lb = left.adjusted(1.8 * vw, 1.6 * vh, -1.8 * vw, -1.6 * vh);
        double lh = drawLabel(lb.left(), lb.top(), "Current", kYellow);
        double nh = drawNotes(lb);
        drawFit(p, QRectF(lb.left(), lb.top() + lh, lb.width(), lb.height() - lh - nh), cur, 13 * vh, Qt::white, 600, Qt::AlignLeft | Qt::AlignVCenter);
        QRectF rb = right.adjusted(1.8 * vw, 1.6 * vh, -1.8 * vw, -1.6 * vh);
        double rh = drawLabel(rb.left(), rb.top(), "Next", kLight);
        drawFit(p, QRectF(rb.left(), rb.top() + rh, rb.width(), rb.height() - rh), next, 7 * vh, kYellow, 500, Qt::AlignLeft | Qt::AlignVCenter);
    } else if (lay == "slides") {
        double y = drawBar();
        y += drawMsg(y);
        drawLabel(1.4 * vw, y + 2 * vh, "Current slide", kYellow);
        drawLabel(W / 2 + 1.4 * vw, y + 2 * vh, "Next slide", kLight);
        for (auto [v, c] : {std::pair{curView_, kYellow}, std::pair{nextView_, kLine}}) {
            if (!v->isVisible()) continue;
            QPen pen(c, 0.4 * vh);
            p.setPen(pen);
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(QRectF(v->geometry()).adjusted(-0.4 * vh, -0.4 * vh, 0.4 * vh, 0.4 * vh), vh, vh);
        }
        drawNotes(QRectF(1.4 * vw, y, W - 2.8 * vw, H - y - 2 * vh));
    } else if (lay == "lyrics") {
        double y = drawMsg(0);
        QFont f = stageFont(4.5 * vh, 700);
        double cw = QFontMetricsF(f).horizontalAdvance(clock);
        drawLine(p, QRectF(W - 1.8 * vw - cw - 1 * vw, y + 1.5 * vh, cw + vw, 5 * vh), clock, 4.5 * vh, kLight, 700, Qt::AlignRight);
        if (hasTimer) {
            double tw = QFontMetricsF(f).horizontalAdvance(timerText) + 2 * vw;
            drawTimer(QRectF(W - 1.8 * vw - cw - 3 * vw - tw, y + 1.5 * vh, tw, 5 * vh), 4.5 * vh, Qt::AlignRight);
        }
        double nextH = next.isEmpty() ? 0 : 9.5 * vh;
        drawFit(p, QRectF(3 * vw, y + 3 * vh, W - 6 * vw, H - y - 4 * vh - nextH), cur, 22 * vh, Qt::white, 600, Qt::AlignHCenter | Qt::AlignVCenter);
        if (!next.isEmpty()) {
            p.fillRect(QRectF(0, H - nextH, W, 0.3 * vh), kLine);
            drawLine(p, QRectF(3 * vw, H - nextH + 1.5 * vh, W - 6 * vw, 6 * vh), QString::fromUtf8("▸ ") + next.section('\n', 0, 0), 5 * vh, kYellow, 600,
                     Qt::AlignLeft);
        }
    } else {   // speaker
        double y = drawMsg(0);
        double bigH = 26 * vh;
        if (hasTimer) {
            drawTimer(QRectF(3 * vw, y + 3 * vh, W / 2 - 4.5 * vw, bigH - 4 * vh), 22 * vh, Qt::AlignHCenter);
            drawLine(p, QRectF(W / 2 + 1.5 * vw, y + 3 * vh, W / 2 - 4.5 * vw, bigH - 4 * vh), clock, 13 * vh, kLight, 700, Qt::AlignHCenter);
        } else {
            drawLine(p, QRectF(3 * vw, y + 3 * vh, W - 6 * vw, bigH - 4 * vh), clock, 22 * vh, Qt::white, 700, Qt::AlignHCenter);
        }
        y += bigH;
        p.fillRect(QRectF(0, y, W, 0.3 * vh), kLine);
        double footH = 6.5 * vh;
        QRectF box(1.8 * vw, y + 1.6 * vh, W - 3.6 * vw, H - y - footH - 3.2 * vh);
        double nh = drawNotes(box);
        drawFit(p, QRectF(box.left(), box.top(), box.width(), box.height() - nh), cur, 7 * vh, Qt::white, 600, Qt::AlignHCenter | Qt::AlignVCenter);
        drawLine(p, QRectF(3 * vw, H - footH, W / 2 - 3 * vw, footH - 2.5 * vh), title, 3 * vh, kLight, 600, Qt::AlignLeft);
        if (!next.isEmpty())
            drawLine(p, QRectF(W / 2, H - footH, W / 2 - 3 * vw, footH - 2.5 * vh), QString::fromUtf8("▸ ") + next.section('\n', 0, 0), 3 * vh, kLight, 600,
                     Qt::AlignRight);
    }
}
