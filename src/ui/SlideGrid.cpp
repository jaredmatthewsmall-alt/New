#include "SlideGrid.h"

#include "Style.h"
#include "core/I18n.h"
#include "render/MediaLayer.h"
#include "render/SlideRenderer.h"
#include "render/ThumbCache.h"

#include <QContextMenuEvent>
#include <QDragEnterEvent>
#include <QMimeData>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>
#include <QTextDocument>

namespace {
constexpr int kPad = 10, kGap = 10, kCap = 24, kHeader = 34;
}

SlideGrid::SlideGrid(QWidget *parent) : QAbstractScrollArea(parent) {
    setFrameShape(QFrame::NoFrame);
    setAcceptDrops(true);
    viewport()->setAcceptDrops(true);
    setFocusPolicy(Qt::ClickFocus);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    verticalScrollBar()->setSingleStep(30);
    QPalette p = viewport()->palette();
    p.setColor(QPalette::Window, QColor("#14161a"));
    viewport()->setPalette(p);
    viewport()->setAutoFillBackground(true);
    // Thumbnails are made a few at a time so a long list never freezes the window
    more_.setSingleShot(true);
    more_.setInterval(0);
    connect(&more_, &QTimer::timeout, viewport(), qOverload<>(&QWidget::update));
    scrollIdle_.setSingleShot(true);
    scrollIdle_.setInterval(120);
    connect(&scrollIdle_, &QTimer::timeout, this, [this] {
        if (autoScrolled() || sections_.size() < 2) return;
        int y = verticalScrollBar()->value() + 40, k = 0;
        for (size_t s = 0; s < sectionTop_.size(); ++s)
            if (sectionTop_[s] <= y) k = int(s);
        emit topSectionChanged(k);
    });
    connect(&VideoThumbs::instance(), &VideoThumbs::ready, this, [this](const QString &path) {
        bool any = false;
        const QString bg = pj::str(pj::at(settings_, "background"), "file");
        for (auto &s : sections_)
            for (auto &c : s.cards)
                if (pj::str(c.media, "path") == path || bg == path) { c.img = QImage(); any = true; }
        if (any) viewport()->update();
    });
}

void SlideGrid::setSettings(const Json &s) {
    settings_ = s;
    settings_["transition"] = 0;
    invalidateThumbs();
    relayout();
}

void SlideGrid::invalidateThumbs() {
    for (auto &s : sections_)
        for (auto &c : s.cards) c.img = QImage();
    viewport()->update();
}

void SlideGrid::setSections(std::vector<GridSection> sections, bool keepScroll) {
    const int keep = verticalScrollBar()->value();
    sections_ = std::move(sections);
    liveSec_ = liveIdx_ = -1;
    selSec_ = selFrom_ = selTo_ = -1;
    ctxSec_ = ctxIdx_ = -1;
    relayout();
    autoScrollAt_ = nowMs();
    verticalScrollBar()->setValue(keepScroll ? keep : 0);
    viewport()->update();
}

void SlideGrid::setThumbWidth(int w) {
    thumbW_ = std::clamp(w, 110, 480);
    invalidateThumbs();
    relayout();
}

QSize SlideGrid::thumbSize() const {
    QSize out = SlideRenderer::resolve(settings_);
    if (out.isEmpty()) out = QSize(1920, 1080);
    return QSize(thumbW_, std::max(20, qRound(thumbW_ * double(out.height()) / out.width())));
}

void SlideGrid::relayout() {
    const int W = viewport()->width();
    const QSize ts = thumbSize();
    cardH_ = ts.height() + kCap;
    cols_ = std::max(1, (W - 2 * kPad + kGap) / (thumbW_ + kGap));
    sectionTop_.clear();
    int y = kPad;
    for (auto &s : sections_) {
        sectionTop_.push_back(y);
        if (s.header) y += kHeader;
        int rows = (int(s.cards.size()) + cols_ - 1) / cols_;
        y += rows * (cardH_ + kGap);
        if (s.header) y += 8;
    }
    contentH_ = y + kPad;
    verticalScrollBar()->setRange(0, std::max(0, contentH_ - viewport()->height()));
    verticalScrollBar()->setPageStep(viewport()->height());
}

void SlideGrid::resizeEvent(QResizeEvent *) { relayout(); }

QRect SlideGrid::cardRect(int s, int i) const {
    if (s < 0 || s >= int(sections_.size()) || i < 0) return {};
    int y = sectionTop_[s] + (sections_[s].header ? kHeader : 0);
    int row = i / cols_, col = i % cols_;
    // centre the grid when there's spare room on the right
    return QRect(kPad + col * (thumbW_ + kGap), y + row * (cardH_ + kGap) - verticalScrollBar()->value(), thumbW_, cardH_);
}

SlideGrid::Hit SlideGrid::hitTest(QPoint p) const {
    Hit h;
    const int y = p.y() + verticalScrollBar()->value();
    for (int s = int(sections_.size()) - 1; s >= 0; --s) {
        if (y < sectionTop_[s]) continue;
        h.section = s;
        int top = sectionTop_[s];
        if (sections_[s].header && y < top + kHeader) { h.header = true; return h; }
        int cy = y - top - (sections_[s].header ? kHeader : 0);
        int row = cy / (cardH_ + kGap);
        if (cy % (cardH_ + kGap) > cardH_) return h;
        int cx = p.x() - kPad;
        if (cx < 0) return h;
        int col = cx / (thumbW_ + kGap);
        if (col >= cols_ || cx % (thumbW_ + kGap) > thumbW_) return h;
        int i = row * cols_ + col;
        if (i < int(sections_[s].cards.size())) {
            h.index = i;
            h.rightEdge = (cx % (thumbW_ + kGap)) > thumbW_ * 0.78;
        }
        return h;
    }
    return h;
}

void SlideGrid::paintEvent(QPaintEvent *ev) {
    QPainter p(viewport());
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
    const QRect vis = ev->rect();
    if (sections_.empty() || (sections_.size() == 1 && sections_[0].cards.empty() && !sections_[0].header)) {
        if (!empty_.isEmpty()) {
            QTextDocument doc;
            doc.setDefaultStyleSheet("b{color:#fff} kbd{color:#fdc906}");
            doc.setHtml("<div style='color:#8d939c; text-align:center'>" + empty_ + "</div>");
            doc.setTextWidth(std::min(viewport()->width() - 40, 640));
            p.translate((viewport()->width() - doc.textWidth()) / 2, std::max(30.0, (viewport()->height() - doc.size().height()) / 2.5));
            doc.drawContents(&p);
        }
        return;
    }
    ThumbCache::instance().beginPaint();
    const QSize ts = thumbSize();
    bool missing = false;
    const int sy = verticalScrollBar()->value();
    QFont capFont = font();
    capFont.setPointSizeF(8.5);
    QFont numFont = capFont;
    numFont.setBold(true);
    for (int s = 0; s < int(sections_.size()); ++s) {
        GridSection &sec = sections_[s];
        if (sec.header) {
            QRect hr(kPad, sectionTop_[s] - sy, viewport()->width() - 2 * kPad, kHeader - 6);
            if (hr.intersects(vis)) {
                const bool cur = s == curSection_, live = !liveKey_.isEmpty() && sec.key == liveKey_;
                p.setPen(Qt::NoPen);
                p.setBrush(cur ? QColor("#0b3275") : QColor("#1b1e23"));
                p.drawRoundedRect(hr, 6, 6);
                if (live) { p.setBrush(Style::live); p.drawRoundedRect(QRect(hr.left(), hr.top(), 4, hr.height()), 2, 2); }
                QFont hf = font();
                hf.setBold(true);
                p.setFont(hf);
                p.setPen(cur ? Qt::white : QColor("#c3c7ce"));
                p.drawText(hr.adjusted(12, 0, -10, 0), Qt::AlignVCenter | Qt::AlignLeft, sec.icon + "  " + sec.title);
                p.setFont(capFont);
                p.setPen(QColor("#8d939c"));
                p.drawText(hr.adjusted(12, 0, -10, 0), Qt::AlignVCenter | Qt::AlignRight, sec.count);
            }
        }
        for (int i = 0; i < int(sec.cards.size()); ++i) {
            QRect r = cardRect(s, i);
            if (!r.intersects(vis)) continue;
            GridCard &c = sec.cards[i];
            QRect tr(r.left(), r.top(), ts.width(), ts.height());
            if (c.img.isNull() || c.img.size() != ts * devicePixelRatioF()) {
                QSize px = ts * devicePixelRatioF();
                QImage img;
                if (c.payload.is_object() || c.media.is_object()) {
                    Json payload = c.payload.is_object() ? c.payload : Json{{"text", ""}};
                    img = ThumbCache::instance().get(payload, settings_, c.media, px, true);
                }
                if (!img.isNull()) { img.setDevicePixelRatio(devicePixelRatioF()); c.img = img; }
                else missing = true;
            }
            // card
            const bool live = s == liveSec_ && i == liveIdx_;
            const bool sel = s == selSec_ && ((c.v1 && c.v2) ? (c.v2 >= selFrom_ && c.v1 <= selTo_) : (i >= selFrom_ && i <= selTo_));
            const bool ctx = s == ctxSec_ && i == ctxIdx_;
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#1b1e23"));
            p.drawRoundedRect(r, 6, 6);
            QPainterPath clip;
            clip.addRoundedRect(QRectF(tr), 6, 6);
            p.save();
            p.setClipPath(clip);
            if (!c.img.isNull()) p.drawImage(tr, c.img);
            else p.fillRect(tr, Qt::black);
            if (c.disabled) p.fillRect(tr, QColor(0, 0, 0, 150));
            p.restore();
            // caption
            QRect cap(r.left(), tr.bottom() + 1, r.width(), kCap - 1);
            if (c.group.isValid()) {
                p.setBrush(c.group);
                QPainterPath cp;
                cp.addRoundedRect(QRectF(cap), 6, 6);
                cp.addRect(QRectF(cap.left(), cap.top(), cap.width(), 6));
                p.drawPath(cp.simplified());
            }
            p.setFont(numFont);
            p.setPen(c.group.isValid() ? QColor(255, 255, 255, 210) : QColor("#8d939c"));
            QString num = QString::number(i + 1);
            int nw = QFontMetrics(numFont).horizontalAdvance(num) + 12;
            p.drawText(cap.adjusted(6, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft, num);
            // the slide label (Repeat, Key change, …) at the right, like ProPresenter's
            int tagW = 0;
            if (!c.tag.isEmpty()) {
                QFont tf = capFont;
                tf.setBold(true);
                const QFontMetrics tm(tf);
                const int maxW = std::max(30, (cap.width() - nw) / 2);
                const QString tx = tm.elidedText(c.tag, Qt::ElideRight, maxW - 12);
                tagW = tm.horizontalAdvance(tx) + 12;
                const QRect tr2(cap.right() - 5 - tagW, cap.top() + 3, tagW, cap.height() - 6);
                p.setPen(Qt::NoPen);
                p.setBrush(c.group.isValid() ? QColor(0, 0, 0, 95) : QColor("#3a4049"));
                p.drawRoundedRect(tr2, 4, 4);
                p.setFont(tf);
                p.setPen(QColor("#fdc906"));
                p.drawText(tr2, Qt::AlignCenter, tx);
                tagW += 8;
            }
            p.setFont(capFont);
            p.setPen(Qt::white);
            p.drawText(cap.adjusted(nw, 0, -6 - tagW, 0), Qt::AlignVCenter | Qt::AlignLeft,
                       QFontMetrics(capFont).elidedText(c.caption, Qt::ElideRight, cap.width() - nw - 8 - tagW));
            // badges
            int bx = tr.right() - 4;
            auto badge = [&](const QString &g, const QColor &bgc) {
                QFont bf = capFont;
                bf.setPointSizeF(8);
                p.setFont(bf);
                int w = QFontMetrics(bf).horizontalAdvance(g) + 10;
                QRect br(bx - w, tr.top() + 4, w, 18);
                p.setPen(Qt::NoPen);
                p.setBrush(bgc);
                p.drawRoundedRect(br, 4, 4);
                p.setPen(Qt::white);
                p.drawText(br, Qt::AlignCenter, g);
                bx -= w + 3;
            };
            if (c.note) badge(QString::fromUtf8("✎"), QColor(253, 201, 6, 200));
            if (c.bgMark) badge(QString::fromUtf8("🎞"), QColor(11, 50, 117, 220));
            if (c.clearMark) badge(QString::fromUtf8("⊘"), QColor(120, 40, 40, 220));
            if (c.macroMark) badge(QString::fromUtf8("⚡"), QColor(122, 74, 0, 230));
            // outline
            QColor border = live ? Style::live : ctx ? Style::yellow : sel ? QColor("#4f86e8") : QColor("#30353d");
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(border, live || sel || ctx ? 3 : 1));
            p.drawRoundedRect(QRectF(r).adjusted(0.5, 0.5, -0.5, -0.5), 6, 6);
            if (dropping_ && drop_.section == s && drop_.index == i) {
                if (drop_.rightEdge) p.fillRect(QRect(r.right() + 2, r.top(), 4, r.height()), Style::yellow);
                else { p.setPen(QPen(Style::yellow, 3, Qt::DashLine)); p.drawRoundedRect(r, 6, 6); }
            }
        }
    }
    if (dropping_ && drop_.section < 0) {
        p.setPen(QPen(Style::yellow, 2, Qt::DashLine));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(viewport()->rect().adjusted(4, 4, -4, -4), 8, 8);
    }
    if (missing) more_.start();
}

void SlideGrid::setLive(int section, int index) {
    liveSec_ = section;
    liveIdx_ = index;
    viewport()->update();
}

void SlideGrid::setSelection(int section, int from, int to) {
    selSec_ = section;
    selFrom_ = from;
    selTo_ = to;
    viewport()->update();
}

void SlideGrid::scrollToCard(int s, int i, bool center) {
    QRect r = cardRect(s, i);
    if (r.isNull()) return;
    const int vh = viewport()->height();
    int v = verticalScrollBar()->value();
    if (center) v += r.center().y() - vh / 2;
    else if (r.top() < 0) v += r.top() - kPad;
    else if (r.bottom() > vh) v += r.bottom() - vh + kPad;
    else return;
    autoScrollAt_ = nowMs();
    verticalScrollBar()->setValue(v);
}

void SlideGrid::scrollToSection(int s) {
    if (s < 0 || s >= int(sectionTop_.size())) return;
    autoScrollAt_ = nowMs();
    verticalScrollBar()->setValue(sectionTop_[s] - kPad);
}

bool SlideGrid::autoScrolled() const { return nowMs() - autoScrollAt_ < 900; }

void SlideGrid::scrollContentsBy(int, int) {
    viewport()->update();
    scrollIdle_.start();
}

void SlideGrid::mousePressEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton) return;
    Hit h = hitTest(e->pos());
    if (h.header) emit headerClicked(h.section);
    else if (h.index >= 0) emit cardClicked(h.section, h.index, e->modifiers());
}

void SlideGrid::mouseDoubleClickEvent(QMouseEvent *e) {
    Hit h = hitTest(e->pos());
    if (h.index >= 0) emit cardDoubleClicked(h.section, h.index);
}

void SlideGrid::contextMenuEvent(QContextMenuEvent *e) {
    Hit h = hitTest(e->pos());
    if (h.index >= 0) emit cardContextMenu(h.section, h.index, e->globalPos());
}

void SlideGrid::keyPressEvent(QKeyEvent *e) {
    if (e->key() == Qt::Key_Delete) { emit deletePressed(); return; }
    e->ignore();   // navigation keys go to the control window
}

void SlideGrid::dragEnterEvent(QDragEnterEvent *e) {
    if (e->mimeData()->hasFormat(kMediaMime) || e->mimeData()->hasUrls()) e->acceptProposedAction();
}

void SlideGrid::dragMoveEvent(QDragMoveEvent *e) {
    if (e->mimeData()->hasFormat(kMediaMime)) {
        drop_ = hitTest(e->position().toPoint());
        dropping_ = true;
        e->acceptProposedAction();
        viewport()->update();
    } else if (e->mimeData()->hasUrls()) e->acceptProposedAction();
}

void SlideGrid::dragLeaveEvent(QDragLeaveEvent *) {
    dropping_ = false;
    viewport()->update();
}

void SlideGrid::dropEvent(QDropEvent *e) {
    dropping_ = false;
    viewport()->update();
    if (e->mimeData()->hasFormat(kMediaMime)) {
        Hit h = hitTest(e->position().toPoint());
        emit mediaDropped(h.index >= 0 ? h.section : -1, h.index, h.index >= 0 && h.rightEdge, QString::fromUtf8(e->mimeData()->data(kMediaMime)));
        e->acceptProposedAction();
        return;
    }
    QStringList paths;
    for (const QUrl &u : e->mimeData()->urls())
        if (u.isLocalFile()) paths << u.toLocalFile();
    if (!paths.isEmpty()) { emit filesDropped(paths); e->acceptProposedAction(); }
}
