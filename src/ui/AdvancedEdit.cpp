// Advanced Edit, built like ProPresenter's Edit view: a toolbar (add text, shapes and media; the slide's
// template and background; new, duplicate and delete slide), every slide of the open song or
// presentation down the left, the slide large in the middle (its objects picked, dragged and typed in on
// it), and on the right
//  - Objects and Shape: everything on the slide, front to back. Each slide is its own canvas: it starts
//    from its template and, from its first change, keeps its own copy (slideActions[i].theme with
//    canvas: true; see ControlWindow::slideCanvas). Objects added on it are marked "own" and stay when
//    another template is put on the slide.
//  - Text: the slide's words, and its font, size, weight, B/I/U/S, colour, alignment, capitals,
//    scaling, line and letter spacing, outline and shadow, for this slide or every slide. These are
//    kept as changes laid over the theme (textStyle), so the slides keep following their theme
//    otherwise and Reset goes back to it.
//  - Media: the picture or video on the slide, or the slide's background: fit, fill or stretch, zoom,
//    position, rotation, flip, opacity; brightness, contrast, saturation, hue, blur, black & white,
//    sepia, invert; mute, volume, speed, start and end. Kept for this slide only (the same file can
//    look different on another slide).
#include "ControlWindow.h"

#include "MediaPropsEditor.h"
#include "Style.h"
#include "core/FontLibrary.h"
#include "core/I18n.h"
#include "core/Themes.h"
#include "render/MediaLayer.h"
#include "render/SlideRenderer.h"
#include "render/ThumbCache.h"

#include <QButtonGroup>
#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFontComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QCheckBox>
#include <QPointer>
#include <cmath>
#include <QPushButton>
#include <QRadioButton>
#include <QGridLayout>
#include <QScrollArea>
#include <QSpinBox>
#include <QSplitter>
#include <QStyle>
#include <QTabWidget>
#include <QFrame>
#include <QApplication>
#include <QToolButton>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextEdit>
#include <QTextList>
#include <QTimer>
#include <QVBoxLayout>

using I18n::t;

namespace {
QString nm(const char *s) { return t(QString::fromUtf8(s)); }

// Remove a dotted key ("stroke.on") from an object, and objects it leaves empty
void erasePath(Json &j, const std::string &path) {
    if (!j.is_object()) return;
    const auto dot = path.find('.');
    if (dot == std::string::npos) { j.erase(path); return; }
    const std::string head = path.substr(0, dot);
    if (!j.contains(head)) return;
    erasePath(j[head], path.substr(dot + 1));
    if (j[head].is_object() && j[head].empty()) j.erase(head);
}

// Small white icons for the format bar over the slide: text alignment, place in the box, lists, bold
QIcon formatIcon(const QString &kind) {
    QPixmap pm(40, 40);
    pm.setDevicePixelRatio(2);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    const QColor ink("#e8eaee");
    p.setPen(QPen(ink, 1.6, Qt::SolidLine, Qt::RoundCap));
    if (kind == "left" || kind == "center" || kind == "right") {
        const double ys[4] = {4.5, 8.5, 12.5, 16.5}, ws[4] = {14, 9, 14, 9};
        for (int i = 0; i < 4; ++i) {
            const double x = kind == "left" ? 3 : kind == "right" ? 17 - ws[i] : 10 - ws[i] / 2;
            p.drawLine(QPointF(x, ys[i]), QPointF(x + ws[i], ys[i]));
        }
    } else if (kind == "top" || kind == "middle" || kind == "bottom") {
        p.setPen(QPen(QColor("#8a909c"), 1.2));
        p.drawRoundedRect(QRectF(3, 2.5, 14, 15), 2, 2);
        p.setPen(QPen(ink, 1.8, Qt::SolidLine, Qt::RoundCap));
        const double y = kind == "top" ? 6 : kind == "bottom" ? 14 : 10;
        p.drawLine(QPointF(6.5, y), QPointF(13.5, y));
    } else if (kind == "bullet" || kind == "number") {
        for (int i = 0; i < 3; ++i) {
            const double y = 5 + i * 5;
            if (kind == "bullet") {
                p.setBrush(ink);
                p.drawEllipse(QPointF(4.5, y), 1.3, 1.3);
                p.setBrush(Qt::NoBrush);
            } else {
                QFont f;
                f.setPixelSize(6);
                f.setBold(true);
                p.setFont(f);
                p.drawText(QRectF(1, y - 4, 6, 8), Qt::AlignCenter, QString::number(i + 1));
            }
            p.drawLine(QPointF(8.5, y), QPointF(17, y));
        }
    } else if (kind == "bold") {
        QFont f;
        f.setPixelSize(15);
        f.setBold(true);
        p.setFont(f);
        p.drawText(QRectF(0, 0, 20, 20), Qt::AlignCenter, "B");
    }
    p.end();
    return QIcon(pm);
}

// Calls a function for each event of the widget it watches (return true to stop the event)
class EventHook : public QObject {
public:
    std::function<bool(QEvent *)> fn;
    using QObject::QObject;
    bool eventFilter(QObject *, QEvent *e) override { return fn && fn(e); }
};

// The preview picture, scaled to the label's size. The slide's own text boxes (Objects) are outlined on
// it and can be picked, dragged and resized with the mouse, nudged with the arrow keys and deleted.
class Preview : public QLabel {
public:
    using QLabel::QLabel;
    std::vector<QRectF> boxes;   // in percent of the slide, like the boxes' own x, y, w, h
    std::vector<bool> pickable;  // false: picked from the Objects list only (hidden, or the whole-slide background)
    int sel = -1;
    std::function<void(int)> onSelect;                    // -1: none
    std::function<void(int, const QRectF &, bool)> onMove;  // while dragging (done = false), and when let go
    std::function<void(int)> onOpen;                      // double-click a box: type in it, on the slide
    std::function<void()> onOpenWords;                    // double-click the slide, not on a box: type its words on it
    std::function<void()> onLayout;                       // the picture moved or changed size
    std::function<void(int)> onDelete;

    void setImage(const QImage &img) {
        img_ = img;
        repaintImage();
    }
    // Where the slide picture is drawn in the label
    QRectF slideRect() const {
        const QPixmap pm = pixmap();
        if (pm.isNull()) return QRectF();
        const QSizeF s = pm.deviceIndependentSize();
        return QRectF(QPointF((width() - s.width()) / 2.0, (height() - s.height()) / 2.0), s);
    }
    QRectF toWidget(const QRectF &pc) const {
        const QRectF r = slideRect();
        return QRectF(r.left() + pc.x() * r.width() / 100.0, r.top() + pc.y() * r.height() / 100.0, pc.width() * r.width() / 100.0,
                      pc.height() * r.height() / 100.0);
    }

protected:
    void resizeEvent(QResizeEvent *e) override {
        QLabel::resizeEvent(e);
        repaintImage();
    }
    void paintEvent(QPaintEvent *e) override {
        QLabel::paintEvent(e);
        if (boxes.empty()) return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        for (int i = 0; i < int(boxes.size()); ++i) {
            const QRectF r = toWidget(boxes[i]);
            if (i != sel && i < int(pickable.size()) && !pickable[i]) continue;
            if (i == sel) {
                p.setPen(QPen(QColor("#fdc906"), 1.5));
                p.setBrush(Qt::NoBrush);
                p.drawRect(r);
                p.setBrush(QColor("#fdc906"));
                for (const QPointF &c : {r.topLeft(), r.topRight(), r.bottomLeft(), r.bottomRight()}) p.drawRect(QRectF(c - QPointF(4, 4), QSizeF(8, 8)));
            } else {
                p.setPen(QPen(QColor(140, 180, 255, 200), 1, Qt::DashLine));
                p.setBrush(Qt::NoBrush);
                p.drawRect(r);
            }
        }
    }
    // which corner (0 top-left, 1 top-right, 2 bottom-left, 3 bottom-right) of the chosen box is under the mouse
    int cornerAt(const QPointF &pos) const {
        if (sel < 0 || sel >= int(boxes.size())) return -1;
        const QRectF r = toWidget(boxes[sel]);
        const QPointF cs[] = {r.topLeft(), r.topRight(), r.bottomLeft(), r.bottomRight()};
        for (int k = 0; k < 4; ++k)
            if (std::abs(pos.x() - cs[k].x()) <= 7 && std::abs(pos.y() - cs[k].y()) <= 7) return k;
        return -1;
    }
    int boxAt(const QPointF &pos) const {
        for (int i = int(boxes.size()) - 1; i >= 0; --i)   // the top one first
            if ((i >= int(pickable.size()) || pickable[i]) && toWidget(boxes[i]).adjusted(-3, -3, 3, 3).contains(pos)) return i;
        return -1;
    }
    void mousePressEvent(QMouseEvent *e) override {
        setFocus();
        if (e->button() != Qt::LeftButton) return;
        corner_ = cornerAt(e->position());
        if (corner_ < 0) {
            const int i = boxAt(e->position());
            if (i != sel) {
                sel = i;
                if (onSelect) onSelect(i);
                update();
            }
        }
        dragging_ = sel >= 0 && sel < int(boxes.size());
        moved_ = false;
        start_ = e->position();
        startBox_ = dragging_ ? boxes[sel] : QRectF();
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (!dragging_) {
            setCursor(cornerAt(e->position()) == 0 || cornerAt(e->position()) == 3 ? Qt::SizeFDiagCursor
                      : cornerAt(e->position()) >= 0                              ? Qt::SizeBDiagCursor
                      : boxAt(e->position()) >= 0                                 ? Qt::SizeAllCursor
                                                                                  : Qt::ArrowCursor);
            return;
        }
        const QRectF sr = slideRect();
        if (sr.width() < 1) return;
        const double dx = (e->position().x() - start_.x()) * 100.0 / sr.width(), dy = (e->position().y() - start_.y()) * 100.0 / sr.height();
        if (!moved_ && std::hypot(e->position().x() - start_.x(), e->position().y() - start_.y()) < 3) return;
        moved_ = true;
        QRectF r = startBox_;
        if (corner_ < 0) {
            r.moveTo(std::clamp(r.x() + dx, -r.width() + 2, 98.0), std::clamp(r.y() + dy, -r.height() + 2, 98.0));
        } else {
            if (corner_ == 0 || corner_ == 2) r.setLeft(std::min(r.left() + dx, r.right() - 2));
            else r.setRight(std::max(r.right() + dx, r.left() + 2));
            if (corner_ == 0 || corner_ == 1) r.setTop(std::min(r.top() + dy, r.bottom() - 2));
            else r.setBottom(std::max(r.bottom() + dy, r.top() + 2));
        }
        boxes[sel] = r;
        update();
        if (onMove) onMove(sel, r, false);
    }
    void mouseReleaseEvent(QMouseEvent *) override {
        if (dragging_ && moved_ && onMove && sel >= 0 && sel < int(boxes.size())) onMove(sel, boxes[sel], true);
        dragging_ = moved_ = false;
    }
    void mouseDoubleClickEvent(QMouseEvent *e) override {
        const int i = boxAt(e->position());
        if (i >= 0) {
            if (onOpen) onOpen(i);
        } else if (slideRect().contains(e->position()) && onOpenWords) {
            onOpenWords();
        }
    }
    void keyPressEvent(QKeyEvent *e) override {
        if (sel < 0 || sel >= int(boxes.size())) return QLabel::keyPressEvent(e);
        if (e->key() == Qt::Key_Delete || e->key() == Qt::Key_Backspace) {
            if (onDelete) onDelete(sel);
            return;
        }
        const double step = e->modifiers() & Qt::ShiftModifier ? 2.0 : 0.5;
        QRectF r = boxes[sel];
        switch (e->key()) {
        case Qt::Key_Left: r.translate(-step, 0); break;
        case Qt::Key_Right: r.translate(step, 0); break;
        case Qt::Key_Up: r.translate(0, -step); break;
        case Qt::Key_Down: r.translate(0, step); break;
        default: return QLabel::keyPressEvent(e);
        }
        boxes[sel] = r;
        update();
        if (onMove) onMove(sel, r, true);
    }

private:
    void repaintImage() {
        if (img_.isNull()) { setPixmap(QPixmap()); return; }
        // made at the screen's real pixel size, and marked as such: with display scaling (125%, 150%)
        // an unmarked picture is drawn that much too big and its edges are cut off
        const qreal dpr = devicePixelRatioF();
        const QSize s = img_.size().scaled((size() - QSize(8, 8)).expandedTo(QSize(16, 9)), Qt::KeepAspectRatio);
        QPixmap pm = QPixmap::fromImage(img_.scaled(s * dpr, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        pm.setDevicePixelRatio(dpr);
        setPixmap(pm);
        if (onLayout) onLayout();
    }
    QImage img_;
    bool dragging_ = false, moved_ = false;
    int corner_ = -1;
    QPointF start_;
    QRectF startBox_;
};
}  // namespace

void ControlWindow::openAdvancedEdit(int start, bool withBox) {
    if (!cur_.on || slides_.empty()) { toast("Open a song or presentation first."); return; }
    Json *item0 = curItem();
    if (!item0 || !themeSource(*item0)) { toast("Open a song or presentation first."); return; }
    const QString itemKey = cur_.key;
    int cur = std::clamp(start < 0 ? (liveKey_ == cur_.key && liveIdx_ >= 0 ? liveIdx_ : 0) : start, 0, int(slides_.size()) - 1);
    bool allSlides = false;   // text changes: this slide (false) or every slide (true)
    bool filling = false;

    QDialog d(this);
    d.setObjectName("advancedEdit");
    d.setWindowTitle(t("Advanced Edit"));
    d.setWindowFlag(Qt::WindowMaximizeButtonHint);
    Style::fitToScreen(&d, 1380, 820);
    auto *v = new QVBoxLayout(&d);
    auto *head = new QHBoxLayout;
    auto *h2 = new QLabel(t("Advanced Edit"), &d);
    h2->setStyleSheet("font-size:14pt; font-weight:700;");
    auto *titleL = new QLabel(cur_.title, &d);
    titleL->setProperty("hint", true);
    // the toolbar, as in ProPresenter's editor: add text, shapes and media; the slide's template and
    // background; new, duplicate and delete slide
    auto *addBoxTop = Style::button(QString::fromUtf8("＋ T  ") + t("Text"), t("Add a text box on top of this slide (for names, notes, a prayer list …)"), &d);
    addBoxTop->setObjectName("aeAddBoxTop");
    auto menuButton = [&](const QString &name, const QString &label, const QString &tip) {
        auto *b = new QToolButton(&d);
        b->setObjectName(name);
        b->setText(label + QString::fromUtf8("  ▾"));
        b->setToolTip(tip);
        b->setPopupMode(QToolButton::InstantPopup);
        b->setStyleSheet("QToolButton::menu-indicator { image: none; width: 0; }");
        b->setMenu(new QMenu(b));
        return b;
    };
    auto *shapeMenuBtn = menuButton("aeShapeMenu", QString::fromUtf8("▭  ") + t("Shape"), t("Add a shape: rectangle, rounded rectangle, ellipse or line"));
    auto *mediaMenuBtn = menuButton("aeMediaMenu", QString::fromUtf8("🖼  ") + t("Media"), t("A picture on the slide, or the slide's background picture or video"));
    auto *templMenuBtn = menuButton("aeTemplateMenu", QString::fromUtf8("▦  ") + t("Template"), t("The theme this slide, or every slide, is built on"));
    auto *bgBtn = Style::button(t(QString::fromUtf8("Background…")), t("This slide's background colour"), &d);
    bgBtn->setObjectName("aeBgColor");
    auto *newSlideBtn = Style::button(QString::fromUtf8("＋ ") + t("Slide"), t("A new empty slide after this one"), &d);
    newSlideBtn->setObjectName("aeNewSlide");
    auto *dupSlideBtn = Style::button(t("Duplicate"), t("Duplicate slide"), &d);
    dupSlideBtn->setObjectName("aeDupSlide");
    auto *delSlideBtn = Style::button(t("Delete"), t("Delete slide"), &d);
    delSlideBtn->setObjectName("aeDelSlide");
    auto *doneBtn = Style::button(t("Done"), QString(), &d, true);
    auto vsep = [&] {
        auto *l = new QFrame(&d);
        l->setFixedSize(1, 22);
        l->setStyleSheet("background:#3a404c;");
        head->addSpacing(4);
        head->addWidget(l);
        head->addSpacing(4);
    };
    head->addWidget(h2);
    head->addWidget(titleL, 1);
    head->addWidget(doneBtn);
    v->addLayout(head);
    // the toolbar on its own row, so the window still fits a small laptop screen
    auto *toolsRow = new QHBoxLayout;
    std::swap(head, toolsRow);   // vsep adds to `head`
    head->addWidget(addBoxTop);
    head->addWidget(shapeMenuBtn);
    head->addWidget(mediaMenuBtn);
    vsep();
    head->addWidget(templMenuBtn);
    head->addWidget(bgBtn);
    vsep();
    head->addWidget(newSlideBtn);
    head->addWidget(dupSlideBtn);
    head->addWidget(delSlideBtn);
    head->addStretch(1);
    v->addLayout(head);

    auto *split = new QSplitter(Qt::Horizontal, &d);
    v->addWidget(split, 1);

    // ----- slides -----
    auto *list = new QListWidget(split);
    list->setObjectName("aeSlides");
    // thumbnails in a column, each with its number and group underneath
    list->setViewMode(QListView::IconMode);
    list->setFlow(QListView::TopToBottom);
    list->setWrapping(false);
    list->setMovement(QListView::Static);
    list->setResizeMode(QListView::Adjust);
    list->setIconSize(QSize(176, 99));
    list->setGridSize(QSize(192, 132));
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setMinimumWidth(214);
    list->setMaximumWidth(260);
    split->addWidget(list);

    // ----- the slide, large -----
    auto *mid = new QWidget(split);
    auto *mv = new QVBoxLayout(mid);
    mv->setContentsMargins(0, 0, 0, 0);
    auto *preview = new Preview(mid);
    preview->setObjectName("aePreview");
    preview->setAlignment(Qt::AlignCenter);
    preview->setMinimumSize(320, 180);
    preview->setStyleSheet("background:#111318; border-radius:6px;");
    mv->addWidget(preview, 1);
    auto *where = new QLabel(mid);
    where->setProperty("hint", true);
    mv->addWidget(where);
    split->addWidget(mid);

    // ----- inspector -----
    auto *tabs = new QTabWidget(split);
    tabs->setObjectName("aeTabs");
    tabs->setMinimumWidth(360);
    split->addWidget(tabs);
    split->setStretchFactor(1, 1);
    split->setSizes({220, 730, 430});

    // helpers on the item being edited (looked up again each time: the library can change under us)
    auto item = [this, itemKey]() -> Json * { return cur_.on && cur_.key == itemKey ? curItem() : nullptr; };
    auto source = [&]() -> Json * { Json *it = item(); return it ? themeSource(*it) : nullptr; };
    auto act = [&](int i) -> Json & {
        static Json none;
        Json *src = source();
        if (!src) { none = Json::object(); return none; }
        Json &acts = pj::obj(*src, "slideActions");
        const std::string key = std::to_string(i);
        if (!acts.contains(key) || !acts[key].is_object()) acts[key] = Json::object();
        return acts[key];
    };
    auto tidyAct = [&](int i) {   // drop a slide's record when nothing is left in it
        Json *src = source();
        if (!src || !pj::at(*src, "slideActions").is_object()) return;
        Json &acts = (*src)["slideActions"];
        const std::string key = std::to_string(i);
        if (acts.contains(key) && acts[key].is_object() && acts[key].empty()) acts.erase(key);
    };
    auto effTheme = [&](int i) {
        Json *it = item();
        return Themes::normTheme(it ? themeForSlide(*it, i) : Json());
    };
    auto slideMedia = [&](int i) -> Json {   // the slide's own picture/video, else its background
        if (i < 0 || i >= int(slides_.size())) return Json();
        if (slides_[i].hasMedia()) return slides_[i].media;
        Json *it = item();
        return it ? pj::at(slideAction(*it, i), "media") : Json();
    };
    int inlTarget = -2, inlSlide = -1;   // typing on the slide: a text box (0, 1 …) or the slide's words (-1); -2 not typing
    auto render = [&](int i, QSize px) {
        Json *it = item();
        if (!it || i < 0 || i >= int(slides_.size())) return QImage();
        const Slide &sl = slides_[i];
        const bool hasBoxes = sl.boxes.is_array() && !sl.boxes.empty();
        Json payload = sl.hasMedia() && sl.text.isEmpty() && !hasBoxes && !sl.canvas ? Json{{"text", ""}} : sl.renderPayload(i);
        Json th = themeForSlide(*it, i);
        if (sl.canvas || hasBoxes) {   // its own objects, text boxes among them (as they'll be once it's edited)
            th = slideCanvas(*it, i);
            payload.erase("boxes");
            payload.erase("boxesOnly");
            if (sl.text.isEmpty()) {
                payload["text"] = " ";
                payload["noMain"] = true;
            }
        }
        if (i == inlSlide && inlTarget >= 0 && inlTarget < int(pj::at(th, "objects").size()))
            th["objects"][inlTarget]["content"] = " ";   // the editor on top shows it while typing
        if (i == inlSlide && inlTarget == -1 && pj::truthy(pj::at(payload, "text"))) {
            payload["text"] = " ";
            payload.erase("parts");
        }
        payload["theme"] = th;
        const Json m = slideMedia(i);
        ThumbCache::instance().beginPaint();
        return ThumbCache::instance().get(payload, previewSettings(), m.is_object() ? m : Json(), px, true);
    };

    std::function<void()> fillAll;
    QTimer gridLater;   // the main window's slides catch up after a pause (sliders send many changes)
    gridLater.setSingleShot(true);
    gridLater.setInterval(250);
    connect(&gridLater, &QTimer::timeout, &d, [this] { renderSlides(); });
    // A text or theme change: redraw this editor, the slides, and the live screen if this item is live
    auto textChanged = [&] {
        saveSoon();
        slides_ = slidesFor(*curItem());
        if (!liveKey_.isEmpty() && liveKey_ == cur_.key && liveIdx_ >= 0 && liveIdx_ < int(slides_.size())) {
            noSlideMacro_ = true;
            goLive(liveIdx_);
            noSlideMacro_ = false;
        }
        gridLater.start();
        fillAll();
    };

    auto fillList = [&] {
        QSignalBlocker b(list);
        list->clear();
        QString group;
        for (int i = 0; i < int(slides_.size()); ++i) {
            const Slide &sl = slides_[i];
            if (!sl.label.isEmpty()) group = sl.label;
            auto *li = new QListWidgetItem(QIcon(QPixmap::fromImage(render(i, QSize(352, 198)))),
                                           QString("%1  %2").arg(i + 1).arg(!group.isEmpty() ? group : sl.hasMedia() ? pj::str(sl.media, "name") : QString()));
            const QColor gc = Slides::groupColor(group);
            if (gc.isValid()) li->setForeground(gc.lighter(150));
            list->addItem(li);
        }
        list->setCurrentRow(cur);
    };
    // A thumbnail that wasn't ready (a video's first frame comes a moment later) is filled in later
    QTimer thumbsLater;
    thumbsLater.setSingleShot(true);
    thumbsLater.setInterval(700);

    // ================= Text tab =================
    auto *textScroll = new QScrollArea;
    textScroll->setWidgetResizable(true);
    textScroll->setFrameShape(QFrame::NoFrame);
    auto *textW = new QWidget;
    textScroll->setWidget(textW);
    auto *tv = new QVBoxLayout(textW);
    tv->setSpacing(6);

    auto *wordsHead = new QLabel("<b>" + t("Words") + "</b>", textW);
    tv->addWidget(wordsHead);
    auto *words = new QPlainTextEdit(textW);
    words->setObjectName("aeWords");
    words->setMaximumHeight(130);
    words->setPlaceholderText(nm("This slide's words…"));
    tv->addWidget(words);
    auto *wordsNote = new QLabel(textW);
    wordsNote->setProperty("hint", true);
    wordsNote->setWordWrap(true);
    tv->addWidget(wordsNote);
    QTimer wordsLater;
    wordsLater.setSingleShot(true);
    wordsLater.setInterval(700);

    auto *scopeRow = new QWidget(textW);
    auto *sh = new QHBoxLayout(scopeRow);
    sh->setContentsMargins(0, 6, 0, 0);
    sh->addWidget(new QLabel("<b>" + t("Style changes apply to") + "</b>", scopeRow));
    auto *scopeOne = new QRadioButton(t("This slide"), scopeRow);
    scopeOne->setObjectName("aeScopeSlide");
    auto *scopeAll = new QRadioButton(t("All slides"), scopeRow);
    scopeAll->setObjectName("aeScopeAll");
    scopeOne->setChecked(true);
    sh->addWidget(scopeOne);
    sh->addWidget(scopeAll);
    sh->addStretch(1);
    tv->addWidget(scopeRow);

    auto *form = new QFormLayout;
    form->setLabelAlignment(Qt::AlignRight);
    tv->addLayout(form);
    std::vector<std::function<void(const Json &)>> loaders;   // fill a control from the slide's theme text

    // write one text setting (dotted key under text) for this slide or every slide
    auto setText = [&](const std::string &key, const Json &val) {
        if (filling) return;
        Json *src = source();
        if (!src) return;
        if (allSlides) {
            Json &over = pj::obj(*src, "textStyle");
            pj::setPath(over, key, val);
            // slides with their own objects keep their look in themselves: the change goes there as well
            if (pj::at(*src, "slideActions").is_object())
                for (auto it = (*src)["slideActions"].begin(); it != (*src)["slideActions"].end(); ++it)
                    if (it.value().is_object() && pj::boolean(pj::at(it.value(), "theme"), "canvas")) pj::setPath(it.value()["theme"]["text"], key, val);
            // a change to every slide wins over the same change made to one slide
            if (pj::at(*src, "slideActions").is_object())
                for (auto it = (*src)["slideActions"].begin(); it != (*src)["slideActions"].end(); ++it)
                    if (it.value().is_object() && it.value().contains("textStyle")) {
                        erasePath(it.value()["textStyle"], key);
                        if (it.value()["textStyle"].empty()) it.value().erase("textStyle");
                    }
        } else {
            pj::setPath(pj::obj(act(cur), "textStyle"), key, val);
        }
        textChanged();
    };

    auto *font = new QFontComboBox(textW);
    font->setObjectName("aeFont");
    font->setEditable(true);
    auto pickFont = [&, font](const QString &s) {
        const QString f = s.trimmed();
        if (f.isEmpty() || f == pj::str(pj::at(effTheme(cur), "text"), "font")) return;
        setText("font", ss(f));
    };
    connect(font, &QComboBox::textActivated, &d, pickFont);
    connect(font->lineEdit(), &QLineEdit::editingFinished, &d, [font, pickFont] { pickFont(font->currentText()); });
    auto *findFonts = Style::button(QString::fromUtf8("↻"), nm("Look for newly installed fonts"), textW);
    findFonts->setFixedWidth(34);
    connect(findFonts, &QPushButton::clicked, &d, [&d] {
        QPointer<QDialog> dp(&d);
        FontLibrary::instance().rescan([dp](const QStringList &fams) {
            if (!dp) return;
            Style::toast(dp, fams.isEmpty() ? t("No new fonts found. Fonts installed on this computer are all in the list.")
                                            : t("Found %1 new fonts: %2").arg(fams.size()).arg(fams.join(", ")));
        });
    });
    // fonts found while open: the list rebuilds itself and may change its text; put the slide's font back
    connect(&FontLibrary::instance(), &FontLibrary::fontsAdded, &d, [&] { fillAll(); });
    {
        auto *w = new QWidget(textW);
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        h->addWidget(font, 1);
        h->addWidget(findFonts);
        form->addRow(t("Font"), w);
    }
    auto *missing = new QLabel(textW);
    missing->setWordWrap(true);
    missing->setStyleSheet("color:#e0a040;");
    form->addRow(missing);
    loaders.push_back([font, missing](const Json &tx) {
        const QString f = pj::str(tx, "font");
        QSignalBlocker b(font);
        font->setCurrentText(f);
        const bool gone = !f.isEmpty() && !Fonts::isAvailable(f);
        missing->setText(gone ? t("“%1” isn't installed on this computer; Pillar shows a similar font instead.").arg(f) : QString());
        missing->setVisible(gone);
    });

    auto *size = new QSpinBox(textW);
    size->setObjectName("aeSize");
    size->setRange(8, 400);
    size->setKeyboardTracking(false);
    connect(size, &QSpinBox::valueChanged, &d, [&](int x) { setText("size", x); });
    auto *weight = new QComboBox(textW);
    weight->setObjectName("aeWeight");
    for (auto [w, l] : {std::pair{100, "Thin"}, {300, "Light"}, {400, "Regular"}, {500, "Medium"}, {600, "Semibold"}, {700, "Bold"}, {800, "Extra bold"}, {900, "Black"}})
        weight->addItem(nm(l), w);
    connect(weight, &QComboBox::activated, &d, [&, weight] { setText("weight", weight->currentData().toInt()); });
    {
        auto *w = new QWidget(textW);
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        h->addWidget(size);
        h->addWidget(weight, 1);
        form->addRow(t("Size"), w);
    }
    loaders.push_back([size, weight](const Json &tx) {
        QSignalBlocker b(size), b2(weight);
        size->setValue(int(pj::num(tx, "size", 110)));
        weight->setCurrentIndex(std::max(0, weight->findData(int(pj::num(tx, "weight", 600)))));
    });

    auto toggleRow = new QWidget(textW);
    auto *trh = new QHBoxLayout(toggleRow);
    trh->setContentsMargins(0, 0, 0, 0);
    for (auto [label, tip, key, css] : {std::tuple{"B", "Bold", "bold", "font-weight:800;"}, std::tuple{"I", "Italic", "italic", "font-style:italic;"},
                                        std::tuple{"U", "Underline", "underline", "text-decoration:underline;"},
                                        std::tuple{"S", "Strikethrough", "strike", "text-decoration:line-through;"}}) {
        auto *b = Style::button(label, nm(tip), toggleRow);
        b->setObjectName(QString("ae_") + key);
        b->setFixedWidth(34);
        b->setStyleSheet(css);
        const std::string k = key;
        connect(b, &QPushButton::clicked, &d, [&, k] { setText(k, !pj::boolean(pj::at(effTheme(cur), "text"), k.c_str())); });
        loaders.push_back([b, k](const Json &tx) {
            b->setProperty("on", pj::boolean(tx, k.c_str()));
            b->style()->unpolish(b);
            b->style()->polish(b);
        });
        trh->addWidget(b);
    }
    trh->addSpacing(12);
    auto *colorBtn = new QPushButton(toggleRow);
    colorBtn->setObjectName("aeColor");
    colorBtn->setToolTip(nm("Text colour"));
    colorBtn->setFixedSize(48, 24);
    connect(colorBtn, &QPushButton::clicked, &d, [&] {
        const QColor c = QColorDialog::getColor(QColor(pj::str(pj::at(effTheme(cur), "text"), "color", "#ffffff")), &d, t("Text colour"));
        if (!c.isValid()) return;
        setText("color", ss(c.name()));
        // a plain colour: also turn off a gradient or picture fill, or the colour wouldn't show
        if (pj::str(pj::at(effTheme(cur), "text"), "fillMode", "color") != "color") setText("fillMode", "color");
    });
    loaders.push_back([colorBtn](const Json &tx) {
        colorBtn->setStyleSheet("background:" + pj::str(tx, "color", "#ffffff") + "; border:1px solid #666; border-radius:4px;");
    });
    trh->addWidget(colorBtn);
    trh->addStretch(1);
    form->addRow(t("Style"), toggleRow);

    auto choiceRow = [&](const char *key, const std::vector<std::tuple<const char *, const char *, const char *>> &opts) {
        auto *w = new QWidget(textW);
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(4);
        const std::string k = key;
        for (auto [val, label, tip] : opts) {
            auto *b = Style::button(QString::fromUtf8(label), nm(tip), w);
            b->setObjectName(QString("ae_%1_%2").arg(key, val));
            b->setMinimumWidth(34);
            const QString vv = QString::fromUtf8(val);
            connect(b, &QPushButton::clicked, &d, [&, k, vv] { setText(k, ss(vv)); });
            loaders.push_back([b, k, vv](const Json &tx) {
                b->setProperty("on", pj::str(tx, k.c_str()) == vv);
                b->style()->unpolish(b);
                b->style()->polish(b);
            });
            h->addWidget(b);
        }
        h->addStretch(1);
        return w;
    };
    form->addRow(t("Align"), choiceRow("align", {{"left", "⯇≡", "Left"}, {"center", "≡", "Centre"}, {"right", "≡⯈", "Right"}, {"justify", "☰", "Justify"}}));
    form->addRow(t("Vertical"), choiceRow("valign", {{"top", "⤒", "Top"}, {"middle", "↕", "Middle"}, {"bottom", "⤓", "Bottom"}}));

    auto comboFor = [&](const char *key, const std::vector<std::pair<const char *, const char *>> &opts) {
        auto *c = new QComboBox(textW);
        c->setObjectName(QString("ae_") + key);
        for (auto [val, label] : opts) c->addItem(nm(label), QString::fromUtf8(val));
        const std::string k = key;
        connect(c, &QComboBox::activated, &d, [&, c, k] { setText(k, ss(c->currentData().toString())); });
        loaders.push_back([c, k](const Json &tx) {
            QSignalBlocker b(c);
            c->setCurrentIndex(std::max(0, c->findData(pj::str(tx, k.c_str()))));
        });
        return c;
    };
    form->addRow(t("Capitalization"), comboFor("caps", {{"none", "None"}, {"upper", "All Caps"}, {"lower", "lowercase"}, {"title", "Title Case"}}));
    form->addRow(t("Scaling"), comboFor("scaling", {{"fit", "Scale down to fit"}, {"none", "None (fixed size)"}}));

    auto spin = [&](const char *key, double mn, double mx, double step, int decimals, double def) {
        auto *s = new QDoubleSpinBox(textW);
        s->setObjectName(QString("ae_") + key);
        s->setRange(mn, mx);
        s->setSingleStep(step);
        s->setDecimals(decimals);
        s->setKeyboardTracking(false);
        const std::string k = key;
        connect(s, &QDoubleSpinBox::valueChanged, &d, [&, k](double x) { setText(k, x); });
        loaders.push_back([s, k, def](const Json &tx) {
            QSignalBlocker b(s);
            const Json &x = pj::path(tx, k);
            s->setValue(x.is_number() ? x.get<double>() : def);
        });
        return s;
    };
    {
        auto *w = new QWidget(textW);
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        h->addWidget(spin("lineHeight", 0.6, 3, 0.05, 2, 1.22));
        h->addWidget(new QLabel(t("Letter"), w));
        h->addWidget(spin("letterSpacing", -5, 30, 0.5, 1, 0));
        h->addStretch(1);
        form->addRow(t("Line spacing"), w);
    }
    auto onOff = [&](const char *key, const QString &label) {
        auto *b = Style::button(label, QString(), textW);
        b->setObjectName(QString("ae_") + QString(key).replace('.', '_'));
        const std::string k = key;
        connect(b, &QPushButton::clicked, &d, [&, k] { setText(k, !pj::truthy(pj::path(pj::at(effTheme(cur), "text"), k))); });
        loaders.push_back([b, k](const Json &tx) {
            b->setProperty("on", pj::truthy(pj::path(tx, k)));
            b->style()->unpolish(b);
            b->style()->polish(b);
        });
        return b;
    };
    auto colorOf = [&](const char *key) {
        auto *b = new QPushButton(textW);
        b->setFixedSize(40, 22);
        const std::string k = key;
        connect(b, &QPushButton::clicked, &d, [&, k] {
            const QColor c = QColorDialog::getColor(QColor(pj::toQString(pj::path(pj::at(effTheme(cur), "text"), k), "#000000")), &d);
            if (c.isValid()) setText(k, ss(c.name()));
        });
        loaders.push_back([b, k](const Json &tx) {
            b->setStyleSheet("background:" + pj::toQString(pj::path(tx, k), "#000000") + "; border:1px solid #666; border-radius:4px;");
        });
        return b;
    };
    {
        auto *w = new QWidget(textW);
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        h->addWidget(onOff("stroke.on", t("Outline")));
        h->addWidget(colorOf("stroke.color"));
        h->addWidget(spin("stroke.width", 0, 30, 0.5, 1, 3));
        h->addStretch(1);
        form->addRow(t("Stroke"), w);
    }
    {
        auto *w = new QWidget(textW);
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        h->addWidget(onOff("shadow.on", t("Shadow")));
        h->addWidget(colorOf("shadow.color"));
        h->addWidget(new QLabel(t("Blur"), w));
        h->addWidget(spin("shadow.blur", 0, 300, 1, 0, 18));
        h->addStretch(1);
        form->addRow(t("Shadow"), w);
    }

    auto *styleNote = new QLabel(textW);
    styleNote->setObjectName("aeStyleNote");
    styleNote->setProperty("hint", true);
    styleNote->setWordWrap(true);
    tv->addWidget(styleNote);
    auto *resetText = Style::button(nm("Reset text to the theme"), nm("Remove the text changes made here (for this slide, or for every slide)"), textW);
    resetText->setObjectName("aeResetText");
    connect(resetText, &QPushButton::clicked, &d, [&] {
        Json *src = source();
        if (!src) return;
        if (allSlides) {
            src->erase("textStyle");
            if (pj::at(*src, "slideActions").is_object())
                for (auto it = (*src)["slideActions"].begin(); it != (*src)["slideActions"].end(); ++it)
                    if (it.value().is_object()) it.value().erase("textStyle");
        } else {
            act(cur).erase("textStyle");
            tidyAct(cur);
        }
        textChanged();
    });
    {
        auto *w = new QWidget(textW);
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        h->addWidget(resetText);
        h->addStretch(1);
        tv->addWidget(w);
    }
    tv->addStretch(1);
    tabs->addTab(textScroll, t("Text"));

    // ================= Media tab =================
    auto *mediaW = new QWidget;
    auto *mvv = new QVBoxLayout(mediaW);
    auto *mediaHead = new QLabel(mediaW);
    mediaHead->setObjectName("aeMediaHead");
    mediaHead->setWordWrap(true);
    mvv->addWidget(mediaHead);
    auto *mediaEd = new MediaPropsEditor(mediaW);
    mediaEd->setObjectName("aeMedia");
    mvv->addWidget(mediaEd, 1);
    auto *mediaBtns = new QWidget(mediaW);
    auto *mbh = new QHBoxLayout(mediaBtns);
    mbh->setContentsMargins(0, 0, 0, 0);
    auto *chooseBg = Style::button(nm("Choose background…"), nm("A picture or video to show behind this slide"), mediaBtns);
    auto *removeBg = Style::button(nm("Remove background"), QString(), mediaBtns);
    auto *resetMedia = Style::button(nm("Reset media settings"), nm("Use the media file's own settings on this slide again"), mediaBtns);
    resetMedia->setObjectName("aeResetMedia");
    mbh->addWidget(chooseBg);
    mbh->addWidget(removeBg);
    mbh->addStretch(1);
    mbh->addWidget(resetMedia);
    mvv->addWidget(mediaBtns);
    // scrolls on a short screen, so the window fits a small laptop
    auto *mediaScroll = new QScrollArea;
    mediaScroll->setWidgetResizable(true);
    mediaScroll->setFrameShape(QFrame::NoFrame);
    mediaScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    mediaScroll->setWidget(mediaW);
    tabs->addTab(mediaScroll, t("Media"));

    // ================= Objects tab: everything on the slide, as in ProPresenter =================
    // The slide's canvas: its template's look and objects (background, bars, logo …), its words ("Slide
    // text"), and the text boxes, shapes and pictures added on it. Kept with the slide
    // (slideActions[i].theme, canvas: true) from its first change; until then it follows its template.
    auto *objScroll = new QScrollArea;
    objScroll->setWidgetResizable(true);
    objScroll->setFrameShape(QFrame::NoFrame);
    objScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *objW = new QWidget;
    objScroll->setWidget(objW);
    auto *ov = new QVBoxLayout(objW);
    ov->setSpacing(6);
    ov->addWidget(new QLabel("<b>" + t("Objects on this slide") + "</b>", objW));
    auto *objHint = new QLabel(t("Click an object on the slide to pick it, drag it to move it, drag a corner to resize it. Double-click text to type in it. Arrow keys nudge it; Delete removes it. Top of the list is in front."), objW);
    objHint->setProperty("hint", true);
    objHint->setWordWrap(true);
    ov->addWidget(objHint);
    auto *objBtns = new QHBoxLayout;
    auto *addBox = Style::button(QString::fromUtf8("＋ ") + t("Text box"), t("Add a text box to this slide"), objW, true);
    addBox->setObjectName("aeAddBox");
    auto *dupBox = Style::button(t("Duplicate"), QString(), objW);
    dupBox->setObjectName("aeDupBox");
    auto *delBox = Style::button(t("Delete"), QString(), objW);
    delBox->setObjectName("aeDelBox");
    objBtns->addWidget(addBox);
    objBtns->addWidget(dupBox);
    objBtns->addWidget(delBox);
    objBtns->addStretch(1);
    ov->addLayout(objBtns);
    auto *boxList = new QListWidget(objW);
    boxList->setObjectName("aeBoxes");
    boxList->setMinimumHeight(120);
    boxList->setMaximumHeight(190);
    ov->addWidget(boxList);
    auto *arrange = new QHBoxLayout;
    QPushButton *arr[4];
    {
        const char *glyph[4] = {"⤒", "▲", "▼", "⤓"}, *tip[4] = {"Bring to front", "Bring forward", "Send backward", "Send to back"}, *nmx[4] = {"Front", "Forward", "Backward", "Back"};
        for (int k = 0; k < 4; ++k) {
            arr[k] = Style::iconButton(QString::fromUtf8(glyph[k]), t(tip[k]), objW);
            arr[k]->setObjectName(QString("aeArrange%1").arg(nmx[k]));
            arrange->addWidget(arr[k]);
        }
    }
    auto *boxVisible = new QCheckBox(t("Show"), objW);
    boxVisible->setObjectName("aeBoxVisible");
    boxVisible->setToolTip(t("Untick to hide this object on the slide"));
    arrange->addSpacing(8);
    arrange->addWidget(boxVisible);
    arrange->addStretch(1);
    ov->addLayout(arrange);
    auto *boxEd = new QWidget(objW);
    auto *bv = new QVBoxLayout(boxEd);
    bv->setContentsMargins(0, 0, 0, 0);
    auto *boxText = new QPlainTextEdit(boxEd);
    boxText->setObjectName("aeBoxText");
    boxText->setPlaceholderText(t("Type here (one name per line)"));
    boxText->setMinimumHeight(110);
    bv->addWidget(boxText);
    auto *bform = new QFormLayout;
    bform->setLabelAlignment(Qt::AlignRight);
    auto *boxFont = new QFontComboBox(boxEd);
    boxFont->setObjectName("aeBoxFont");
    boxFont->setEditable(true);
    boxFont->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    boxFont->setMinimumContentsLength(8);
    bform->addRow(t("Font"), boxFont);
    auto *boxSize = new QSpinBox(boxEd);
    boxSize->setObjectName("aeBoxSize");
    boxSize->setRange(8, 400);
    auto *boxColor = Style::button(QString(), t("Text colour"), boxEd);
    boxColor->setObjectName("aeBoxColor");
    boxColor->setFixedWidth(46);
    auto *boxBold = new QCheckBox(t("Bold"), boxEd);
    boxBold->setObjectName("aeBoxBold");
    auto *boxAlign = new QComboBox(boxEd);
    boxAlign->setObjectName("aeBoxAlign");
    boxAlign->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    boxAlign->setMinimumContentsLength(5);
    for (auto [k, l] : {std::pair{"left", "Left"}, std::pair{"center", "Centre"}, std::pair{"right", "Right"}}) boxAlign->addItem(t(l), QString(k));
    boxAlign->setToolTip(t("Across the box"));
    auto *boxVAlign = new QComboBox(boxEd);   // where the text sits in the box: from the top (a list), the middle or the bottom
    boxVAlign->setObjectName("aeBoxVAlign");
    boxVAlign->setToolTip(t("Up and down in the box"));
    boxVAlign->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    boxVAlign->setMinimumContentsLength(5);
    for (auto [k, l] : {std::pair{"top", "Top"}, std::pair{"middle", "Middle"}, std::pair{"bottom", "Bottom"}}) boxVAlign->addItem(t(l), QString(k));
    auto *boxListStyle = new QComboBox(boxEd);   // bullets or numbers before each line
    boxListStyle->setObjectName("aeBoxList");
    boxListStyle->addItem(t("No list"), QString());
    boxListStyle->addItem(QString::fromUtf8("\u2022  ") + t("Bullets"), QString("bullet"));
    boxListStyle->addItem("1.  " + t("Numbers"), QString("number"));
    {
        auto *w = new QWidget(boxEd);
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        h->addWidget(boxSize);
        h->addWidget(boxColor);
        h->addWidget(boxBold, 1);
        bform->addRow(t("Size"), w);
    }
    {
        auto *w = new QWidget(boxEd);
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        h->addWidget(boxAlign, 1);
        h->addWidget(boxVAlign, 1);
        bform->addRow(t("Align"), w);
    }
    bform->addRow(t("List"), boxListStyle);
    bv->addLayout(bform);
    auto *toAll = Style::button(t("Put this on every slide"), t("Copy this object to the other slides of this song or presentation"), objW);
    toAll->setObjectName("aeBoxToAll");
    ov->addWidget(boxEd);
    ov->addWidget(toAll, 0, Qt::AlignLeft);
    ov->addStretch(1);
    tabs->addTab(objScroll, t("Objects"));

    // ================= Shape tab: the picked object's place, size and look =================
    auto *shpScroll = new QScrollArea;
    shpScroll->setWidgetResizable(true);
    shpScroll->setFrameShape(QFrame::NoFrame);
    shpScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *shpW = new QWidget;
    shpScroll->setWidget(shpW);
    auto *spv = new QVBoxLayout(shpW);
    spv->setSpacing(6);
    auto *shpHead = new QLabel(shpW);
    shpHead->setObjectName("aeShapeHead");
    shpHead->setWordWrap(true);
    spv->addWidget(shpHead);
    auto *shpBody = new QWidget(shpW);
    auto *sform = new QFormLayout(shpBody);
    sform->setContentsMargins(0, 0, 0, 0);
    sform->setLabelAlignment(Qt::AlignRight);
    spv->addWidget(shpBody);
    auto dspin = [&](const QString &name, double mn, double mx, double step, int dec, const QString &suffix) {
        auto *sp = new QDoubleSpinBox(shpBody);
        sp->setObjectName(name);
        sp->setRange(mn, mx);
        sp->setSingleStep(step);
        sp->setDecimals(dec);
        sp->setSuffix(suffix);
        sp->setKeyboardTracking(false);
        return sp;
    };
    QDoubleSpinBox *boxPos[4];
    {
        auto *w = new QWidget(shpBody);
        auto *h = new QGridLayout(w);   // two by two, so it fits a narrow panel
        h->setContentsMargins(0, 0, 0, 0);
        const char *keys[4] = {"X", "Y", "W", "H"};
        for (int k = 0; k < 4; ++k) {
            boxPos[k] = dspin(QString("aeBox%1").arg(keys[k]), k < 2 ? -100 : 1, k < 2 ? 200 : 300, 0.5, 1, "%");
            boxPos[k]->setPrefix(QString(keys[k]) + " ");
            h->addWidget(boxPos[k], k / 2, k % 2);
        }
        sform->addRow(t("Position"), w);
    }
    auto *shpRot = dspin("aeShpRotation", -360, 360, 1, 0, QString::fromUtf8("°"));
    auto *shpRadius = dspin("aeShpRadius", 0, 540, 1, 0, QString());
    shpRadius->setToolTip(t("Corner radius"));
    {
        auto *w = new QWidget(shpBody);
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        h->addWidget(shpRot);
        h->addWidget(new QLabel(t("Corners"), w));
        h->addWidget(shpRadius);
        h->addStretch(1);
        sform->addRow(t("Rotation"), w);
    }
    auto *shpOpacity = dspin("aeShpOpacity", 0, 100, 5, 0, "%");
    sform->addRow(t("Opacity"), shpOpacity);
    auto *shpPad = dspin("aeShpPadding", 0, 200, 1, 0, QString());
    shpPad->setToolTip(t("Space between the box's edge and its text"));
    sform->addRow(t("Padding"), shpPad);
    auto colorBtn2 = [&](const QString &name) {
        auto *b = new QPushButton(shpBody);
        b->setObjectName(name);
        b->setFixedSize(40, 22);
        return b;
    };
    auto *fillOn = new QCheckBox(shpBody);
    fillOn->setObjectName("aeShpFill");
    auto *fillColor = colorBtn2("aeShpFillColor");
    auto *fillAlpha = dspin("aeShpFillAlpha", 0, 100, 5, 0, "%");
    {
        auto *w = new QWidget(shpBody);
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        h->addWidget(fillOn);
        h->addWidget(fillColor);
        h->addWidget(fillAlpha);
        h->addStretch(1);
        sform->addRow(t("Fill"), w);
    }
    auto *strokeOn = new QCheckBox(shpBody);
    strokeOn->setObjectName("aeShpStroke");
    auto *strokeColor = colorBtn2("aeShpStrokeColor");
    auto *strokeW = dspin("aeShpStrokeWidth", 0, 120, 1, 0, QString());
    {
        auto *w = new QWidget(shpBody);
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        h->addWidget(strokeOn);
        h->addWidget(strokeColor);
        h->addWidget(strokeW);
        h->addStretch(1);
        sform->addRow(t("Border"), w);
    }
    auto *shadowOn = new QCheckBox(shpBody);
    shadowOn->setObjectName("aeShpShadow");
    auto *shadowColor = colorBtn2("aeShpShadowColor");
    auto *shadowBlur = dspin("aeShpShadowBlur", 0, 300, 1, 0, QString());
    shadowBlur->setToolTip(t("Blur"));
    {
        auto *w = new QWidget(shpBody);
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        h->addWidget(shadowOn);
        h->addWidget(shadowColor);
        h->addWidget(shadowBlur);
        h->addStretch(1);
        sform->addRow(t("Shadow"), w);
    }
    auto *shpKind = new QComboBox(shpBody);
    shpKind->setObjectName("aeShpKind");
    for (auto [k, l] : {std::pair{"rect", "Rectangle"}, std::pair{"ellipse", "Ellipse"}, std::pair{"line", "Line"}}) shpKind->addItem(t(l), QString(k));
    auto *shpKindLabel = new QLabel(t("Shape"), shpBody);
    sform->addRow(shpKindLabel, shpKind);
    auto *imgPick = Style::button(nm("Choose picture…"), QString(), shpBody);
    imgPick->setObjectName("aeShpPicture");
    auto *imgFit = new QComboBox(shpBody);
    imgFit->setObjectName("aeShpFit");
    for (auto [k, l] : {std::pair{"contain", "Fit"}, std::pair{"cover", "Fill"}, std::pair{"fill", "Stretch"}}) imgFit->addItem(t(l), QString(k));
    auto *imgRow = new QWidget(shpBody);
    {
        auto *h = new QHBoxLayout(imgRow);
        h->setContentsMargins(0, 0, 0, 0);
        h->addWidget(imgPick);
        h->addWidget(imgFit);
        h->addStretch(1);
    }
    auto *imgLabel = new QLabel(t("Picture"), shpBody);
    sform->addRow(imgLabel, imgRow);
    spv->addStretch(1);
    tabs->addTab(shpScroll, t("Shape"));

    int selBox = -1;   // the picked object: its place in the slide's objects (bottom first), -1 none
    QTimer boxLater;   // typing: the slide list, main window and projector catch up after a pause
    boxLater.setSingleShot(true);
    boxLater.setInterval(500);
    // the slide's objects as they are now (its template's, until it has its own)
    auto canvasView = [&](int i) -> Json {
        Json *it = item();
        return it && i >= 0 && i < int(slides_.size()) ? slideCanvas(*it, i) : Json::object();
    };
    auto viewObj = [&](int i, int k) -> Json {
        const Json cv = canvasView(i);
        const Json &L = pj::at(cv, "objects");
        if (k < 0 || k >= int(L.size())) return Json::object();
        if (pj::str(L[k], "id") == "main") return {{"id", "main"}, {"type", "main"}, {"box", pj::at(cv, "box")}, {"text", pj::at(cv, "text")}};
        return Themes::normObject(L[k]);
    };
    auto boxCount = [&](int i) { return int(pj::at(canvasView(i), "objects").size()); };
    // the slide keeps its own objects from now on (the first change made here)
    auto ensureCanvas = [&](int i) -> Json * {
        Json *cv = makeCanvas(i);
        if (cv && i >= 0 && i < int(slides_.size())) {
            slides_[i].canvas = true;
            slides_[i].boxes = Json();
        }
        return cv;
    };
    // an object to change (the slide's own copy); the slide text's box is the canvas's own box
    auto objRef = [&](int k) -> Json & {
        static Json none;
        Json *cv = ensureCanvas(cur);
        if (!cv) { none = Json::object(); return none; }
        Json &L = (*cv)["objects"];
        if (!L.is_array() || k < 0 || k >= int(L.size())) { none = Json::object(); return none; }
        return pj::str(L[k], "id") == "main" ? *cv : L[k];
    };
    auto objName = [](const Json &o) {
        const QString type = pj::str(o, "type");
        if (type == "main") return t("Slide text");
        QString n = pj::str(o, "name");
        if (type == "text") {
            const QString c = pj::str(o, "content").trimmed();
            const QString first = c.section('\n', 0, 0);
            if (!first.isEmpty()) return first + (c.contains('\n') ? QString::fromUtf8("…") : QString());
            return n.isEmpty() || n == "Text" ? t("Text") : n;
        }
        if (!n.isEmpty()) return t(n);
        if (type == "image") return baseName(pj::str(o, "media"));
        const QString k = pj::str(o, "shape", "rect");
        return t(k == "ellipse" ? "Ellipse" : k == "line" ? "Line" : "Shape");
    };
    auto objIcon = [](const Json &o) {
        const QString type = pj::str(o, "type");
        if (type == "main") return QString::fromUtf8("¶");
        if (type == "text") return QString("T");
        if (type == "image") return QString::fromUtf8("🖼");
        const QString k = pj::str(o, "shape", "rect");
        return k == "ellipse" ? QString::fromUtf8("◯") : k == "line" ? QString::fromUtf8("╱") : QString::fromUtf8("▭");
    };
    // the slide's look after an object change: this editor now, everything else (and live) now or shortly
    auto boxesChanged = [&](bool everywhere) {
        Json *src = source();
        if (!src) return;
        if (everywhere) {
            boxLater.stop();
            textChanged();
            return;
        }
        saveSoon();
        slides_ = slidesFor(*curItem());
        preview->setImage(render(cur, QSize(1280, 720)));
        boxLater.start();
    };
    std::function<void()> fillBoxes = [&] {
        const Json cv = canvasView(cur);
        const Json &L = pj::at(cv, "objects");
        const int n = int(L.size());
        selBox = n ? std::clamp(selBox, -1, n - 1) : -1;
        preview->boxes.clear();
        preview->pickable.clear();
        {
            QSignalBlocker b(boxList);
            boxList->clear();
            for (int k = 0; k < n; ++k) {
                const Json o = viewObj(cur, k);
                const Json &box = pj::at(o, "box");
                const QRectF r(pj::num(box, "x"), pj::num(box, "y"), pj::num(box, "w", 30), pj::num(box, "h", 10));
                const bool vis = pj::at(box, "visible") != Json(false);
                // the whole-slide background is picked from the list, so clicks reach what's on it
                const bool whole = r.x() <= 0.5 && r.y() <= 0.5 && r.right() >= 99.5 && r.bottom() >= 99.5 && pj::str(o, "type") != "main";
                preview->boxes.push_back(r);
                preview->pickable.push_back(vis && !whole);
            }
            for (int k = n - 1; k >= 0; --k) {   // top of the list is in front
                const Json o = viewObj(cur, k);
                auto *li = new QListWidgetItem(objIcon(o) + "   " + objName(o));
                li->setData(Qt::UserRole, k);
                if (pj::at(pj::at(o, "box"), "visible") == Json(false)) li->setForeground(QColor("#6b717a"));
                boxList->addItem(li);
                if (k == selBox) boxList->setCurrentItem(li);
            }
            if (selBox < 0) boxList->setCurrentRow(-1);
        }
        preview->sel = selBox;
        preview->update();
        const Json B = selBox >= 0 ? viewObj(cur, selBox) : Json::object();
        const QString type = pj::str(B, "type");
        const bool isText = type == "text", isMain = type == "main";
        boxEd->setVisible(isText);
        boxEd->setEnabled(isText);
        dupBox->setEnabled(selBox >= 0 && !isMain);
        delBox->setEnabled(selBox >= 0 && !isMain);
        toAll->setEnabled(selBox >= 0 && !isMain);
        for (auto *a : arr) a->setEnabled(selBox >= 0);
        boxVisible->setEnabled(selBox >= 0);
        shpBody->setEnabled(selBox >= 0);
        shpHead->setText(selBox < 0 ? t("Pick an object on the slide, or in the Objects list.") : "<b>" + objIcon(B) + "  " + objName(B).toHtmlEscaped() + "</b>");
        const bool was = filling;
        filling = true;
        {
            QSignalBlocker b(boxVisible);
            boxVisible->setChecked(pj::at(pj::at(B, "box"), "visible") != Json(false));
        }
        // the Shape tab
        const Json &bb = pj::at(B, "box");
        const double v[4] = {pj::num(bb, "x"), pj::num(bb, "y"), pj::num(bb, "w"), pj::num(bb, "h")};
        for (int k = 0; k < 4; ++k) {
            QSignalBlocker b(boxPos[k]);
            boxPos[k]->setValue(v[k]);
        }
        auto setSp = [](QDoubleSpinBox *sp, double x) { QSignalBlocker b(sp); sp->setValue(x); };
        auto setCk = [](QCheckBox *c, bool on) { QSignalBlocker b(c); c->setChecked(on); };
        auto swatch = [](QPushButton *b, const QString &c) { b->setStyleSheet("background:" + c + "; border:1px solid #666; border-radius:4px;"); };
        setSp(shpRot, pj::num(bb, "rotation"));
        setSp(shpRadius, pj::num(bb, "radius"));
        setSp(shpOpacity, pj::num(bb, "opacity", 1) * 100);
        setSp(shpPad, pj::num(bb, "padding", 20));
        const Json &fl = pj::at(bb, "fill"), &sk = pj::at(bb, "stroke"), &sh = pj::at(bb, "shadow");
        setCk(fillOn, pj::boolean(fl, "on"));
        swatch(fillColor, pj::str(fl, "color", "#011f53"));
        setSp(fillAlpha, pj::num(fl, "alpha", 1) * 100);
        setCk(strokeOn, pj::boolean(sk, "on"));
        swatch(strokeColor, pj::str(sk, "color", "#ffffff"));
        setSp(strokeW, pj::num(sk, "width", 4));
        setCk(shadowOn, pj::boolean(sh, "on"));
        swatch(shadowColor, pj::str(sh, "color", "#000000"));
        setSp(shadowBlur, pj::num(sh, "blur", 40));
        const bool isShape = type == "shape", isImage = type == "image";
        shpKind->setVisible(isShape);
        shpKindLabel->setVisible(isShape);
        {
            QSignalBlocker b(shpKind);
            shpKind->setCurrentIndex(std::max(0, shpKind->findData(pj::str(B, "shape", "rect"))));
        }
        imgRow->setVisible(isImage);
        imgLabel->setVisible(isImage);
        {
            QSignalBlocker b(imgFit);
            imgFit->setCurrentIndex(std::max(0, imgFit->findData(pj::str(B, "fit", "contain"))));
        }
        shpPad->setEnabled(isText || isMain);
        if (!isText) { filling = was; return; }
        if (!boxText->hasFocus()) {
            QSignalBlocker b(boxText);
            boxText->setPlainText(pj::str(B, "content"));
        }
        const Json tx = pj::at(B, "text");
        boxFont->setCurrentFont(QFont(pj::str(tx, "font", "Segoe UI")));
        boxFont->setEditText(pj::str(tx, "font", "Segoe UI"));
        boxSize->setValue(int(pj::num(tx, "size", 60)));
        boxColor->setStyleSheet(QString("background:%1;").arg(pj::str(tx, "color", "#ffffff")));
        boxBold->setChecked(pj::num(tx, "weight", 600) >= 600 || pj::boolean(tx, "bold"));
        boxAlign->setCurrentIndex(std::max(0, boxAlign->findData(pj::str(tx, "align", "center"))));
        boxVAlign->setCurrentIndex(std::max(0, boxVAlign->findData(pj::str(tx, "valign", "middle"))));
        boxListStyle->setCurrentIndex(std::max(0, boxListStyle->findData(pj::str(tx, "list"))));
        filling = was;
    };
    auto setBox = [&](const std::string &path, const Json &val, bool everywhere) {
        if (filling || selBox < 0 || selBox >= boxCount(cur)) return;
        pj::setPath(objRef(selBox), path, val);
        boxesChanged(everywhere);
        fillBoxes();
    };
    auto ownCount = [&](int i) {
        int n = 0;
        const Json cv = canvasView(i);
        for (const auto &o : pj::at(cv, "objects")) if (pj::boolean(o, "own")) ++n;
        return n;
    };
    auto newBox = [&](int at) {
        // in the slide's own font and text colour, at the top left, ready to type in
        const Json tx = pj::at(effTheme(at), "text");
        Json b = {{"id", uid()}, {"type", "text"}, {"name", "Text"}, {"content", ""}, {"own", true},
                  {"box", {{"x", 30}, {"y", 38}, {"w", 40}, {"h", 24}, {"padding", 4}, {"fill", {{"on", false}}}}},
                  {"text", {{"font", ss(pj::str(tx, "font", "Segoe UI"))}, {"size", 60}, {"weight", 600}, {"color", ss(pj::str(tx, "color", "#ffffff"))},
                            {"align", "left"}, {"valign", "top"}, {"scaling", "fit"}, {"shadow", pj::at(tx, "shadow")}}}};
        const int n = ownCount(at);   // each new one a little lower and to the right, so it doesn't hide the last
        b["box"]["x"] = 30 + (n % 5) * 3;
        b["box"]["y"] = 38 + (n % 5) * 3;
        return b;
    };
    // a new object on top of the slide, picked
    auto addObj = [&](const Json &o) {
        Json *cv = ensureCanvas(cur);
        if (!cv) return -1;
        (*cv)["objects"].push_back(o);
        selBox = int((*cv)["objects"].size()) - 1;
        return selBox;
    };
    // Settings ▸ "Type and format on the slide": no side text box, a new box opens for typing on the slide
    const bool onSlide = pj::boolean(S(), "editOnSlide");
    std::function<void(int)> openOnSlide;   // set below, with the editor over the slide
    auto addTextBox = [&] {
        if (!source()) return;
        if (addObj(newBox(cur)) < 0) return;
        tabs->setCurrentWidget(objScroll);
        boxesChanged(true);
        if (onSlide && openOnSlide) {
            const int i = selBox;
            QTimer::singleShot(0, &d, [&, i] { openOnSlide(i); });
        } else {
            boxText->setFocus();
        }
    };
    // shapes: rectangle, rounded rectangle, ellipse, line
    auto addShape = [&](const QString &kind) {
        if (!source()) return;
        const int n = ownCount(cur) % 5;
        Json o = {{"id", uid()}, {"type", "shape"}, {"own", true}, {"name", ""}, {"shape", ss(kind == "round" ? QString("rect") : kind)},
                  {"box", {{"x", 30 + n * 3}, {"y", 30 + n * 3}, {"w", 40}, {"h", 30}, {"padding", 0}, {"radius", kind == "round" ? 40 : 0},
                           {"fill", {{"on", true}, {"color", "#2f5fc4"}, {"alpha", 1}}}, {"stroke", {{"on", false}, {"color", "#ffffff"}, {"width", 6}}}}}};
        if (kind == "ellipse") { o["box"]["w"] = 30; o["box"]["h"] = 30 * 16.0 / 9.0; o["box"]["y"] = 20 + n * 3; o["box"]["x"] = 35 + n * 3; }
        if (kind == "line") {
            o["box"] = {{"x", 20 + n * 3}, {"y", 48 + n * 3}, {"w", 60}, {"h", 4}, {"padding", 0},
                        {"fill", {{"on", false}, {"color", "#ffffff"}, {"alpha", 1}}}, {"stroke", {{"on", true}, {"color", "#ffffff"}, {"width", 8}}}};
        }
        addObj(o);
        tabs->setCurrentWidget(shpScroll);
        boxesChanged(true);
    };
    auto addPicture = [&](const QString &path) {
        if (!source() || path.isEmpty()) return;
        QSize px = SlideRenderer::loadImage(path).size();
        double w = 40, h = 40;
        if (px.width() > 0 && px.height() > 0) h = std::min(80.0, w * px.height() / px.width() * 16.0 / 9.0);
        const int n = ownCount(cur) % 5;
        addObj({{"id", uid()}, {"type", "image"}, {"own", true}, {"name", ""}, {"media", ss(path)}, {"fit", "contain"},
                {"box", {{"x", 30 + n * 3}, {"y", (100 - h) / 2 + n * 3}, {"w", w}, {"h", h}, {"padding", 0}, {"fill", {{"on", false}}}}}});
        tabs->setCurrentWidget(shpScroll);
        boxesChanged(true);
    };
    connect(addBox, &QPushButton::clicked, &d, addTextBox);
    connect(dupBox, &QPushButton::clicked, &d, [&] {
        if (selBox < 0 || viewObj(cur, selBox)["type"] == "main") return;
        Json b = objRef(selBox);
        b["id"] = uid();
        b["own"] = true;
        b["box"]["x"] = pj::num(b["box"], "x") + 3;
        b["box"]["y"] = pj::num(b["box"], "y") + 3;
        addObj(b);
        boxesChanged(true);
    });
    auto deleteBox = [&](int i) {
        if (i < 0 || i >= boxCount(cur)) return;
        if (viewObj(cur, i)["type"] == "main") {
            Style::toast(&d, t("The slide text can't be deleted. Untick Show to hide it."));
            return;
        }
        Json *cv = ensureCanvas(cur);
        if (!cv) return;
        Json &arr2 = (*cv)["objects"];
        arr2.erase(arr2.begin() + i);
        selBox = std::min(i, int(arr2.size()) - 1);
        boxesChanged(true);
    };
    connect(delBox, &QPushButton::clicked, &d, [&] { deleteBox(selBox); });
    connect(toAll, &QPushButton::clicked, &d, [&] {
        if (selBox < 0 || viewObj(cur, selBox)["type"] == "main") return;
        const Json b = objRef(selBox);
        int added = 0;
        for (int i = 0; i < int(slides_.size()); ++i) {
            if (i == cur) continue;
            Json c = b;
            c["id"] = uid();
            c["own"] = true;
            if (Json *cv = ensureCanvas(i)) {
                (*cv)["objects"].push_back(c);
                ++added;
            }
        }
        boxesChanged(true);
        Style::toast(&d, t(QString("Added to %1 more slides").arg(added)));
    });
    // layer order: to the front, one up, one down, to the back
    for (int k = 0; k < 4; ++k)
        connect(arr[k], &QPushButton::clicked, &d, [&, k] {
            if (selBox < 0) return;
            Json *cv = ensureCanvas(cur);
            if (!cv) return;
            Json &L = (*cv)["objects"];
            const int n = int(L.size()), i = selBox;
            const int to = k == 0 ? n - 1 : k == 1 ? std::min(n - 1, i + 1) : k == 2 ? std::max(0, i - 1) : 0;
            if (to == i) return;
            Json o = L[i];
            L.erase(L.begin() + i);
            L.insert(L.begin() + to, o);
            selBox = to;
            boxesChanged(true);
        });
    connect(boxVisible, &QCheckBox::toggled, &d, [&](bool on) { setBox("box.visible", on, true); });
    connect(boxList, &QListWidget::currentRowChanged, &d, [&](int r) {
        if (filling) return;
        QListWidgetItem *li = boxList->item(r);
        selBox = li ? li->data(Qt::UserRole).toInt() : -1;
        fillBoxes();
    });
    connect(boxText, &QPlainTextEdit::textChanged, &d, [&] {
        if (filling || selBox < 0 || viewObj(cur, selBox)["type"] != "text") return;
        Json &b = objRef(selBox);
        b["content"] = ss(boxText->toPlainText());
        for (int r = 0; r < boxList->count(); ++r)
            if (boxList->item(r)->data(Qt::UserRole).toInt() == selBox) boxList->item(r)->setText("T   " + objName(Themes::normObject(b)));
        boxesChanged(false);
    });
    connect(&boxLater, &QTimer::timeout, &d, [&] {
        if (!item()) return;
        noSlideMacro_ = true;
        if (!liveKey_.isEmpty() && liveKey_ == cur_.key && liveIdx_ == cur) goLive(liveIdx_);
        noSlideMacro_ = false;
        gridLater.start();
        if (QListWidgetItem *li = list->item(cur)) li->setIcon(QIcon(QPixmap::fromImage(render(cur, QSize(352, 198)))));
    });
    connect(boxFont, &QComboBox::textActivated, &d, [&](const QString &f) { if (!f.trimmed().isEmpty()) setBox("text.font", ss(f.trimmed()), true); });
    connect(boxSize, &QSpinBox::valueChanged, &d, [&](int v) { setBox("text.size", v, true); });
    connect(boxBold, &QCheckBox::toggled, &d, [&](bool on) { setBox("text.weight", on ? 700 : 400, true); });
    connect(boxAlign, &QComboBox::activated, &d, [&] { setBox("text.align", ss(boxAlign->currentData().toString()), true); });
    connect(boxVAlign, &QComboBox::activated, &d, [&] { setBox("text.valign", ss(boxVAlign->currentData().toString()), true); });
    connect(boxListStyle, &QComboBox::activated, &d, [&] { setBox("text.list", ss(boxListStyle->currentData().toString()), true); });
    connect(boxColor, &QPushButton::clicked, &d, [&] {
        if (selBox < 0) return;
        const QColor c = QColorDialog::getColor(QColor(pj::str(pj::at(viewObj(cur, selBox), "text"), "color", "#ffffff")), &d, t("Text colour"));
        if (c.isValid()) setBox("text.color", ss(c.name()), true);
    });
    for (int k = 0; k < 4; ++k) {
        static const char *keys[4] = {"box.x", "box.y", "box.w", "box.h"};
        connect(boxPos[k], &QDoubleSpinBox::valueChanged, &d, [&, k](double v) { setBox(keys[k], v, true); });
    }
    connect(shpRot, &QDoubleSpinBox::valueChanged, &d, [&](double v) { setBox("box.rotation", v, true); });
    connect(shpRadius, &QDoubleSpinBox::valueChanged, &d, [&](double v) { setBox("box.radius", v, true); });
    connect(shpOpacity, &QDoubleSpinBox::valueChanged, &d, [&](double v) { setBox("box.opacity", v / 100.0, true); });
    connect(shpPad, &QDoubleSpinBox::valueChanged, &d, [&](double v) { setBox("box.padding", v, true); });
    connect(fillOn, &QCheckBox::toggled, &d, [&](bool on) { setBox("box.fill.on", on, true); });
    connect(fillAlpha, &QDoubleSpinBox::valueChanged, &d, [&](double v) { setBox("box.fill.alpha", v / 100.0, true); });
    connect(strokeOn, &QCheckBox::toggled, &d, [&](bool on) { setBox("box.stroke.on", on, true); });
    connect(strokeW, &QDoubleSpinBox::valueChanged, &d, [&](double v) { setBox("box.stroke.width", v, true); });
    connect(shadowOn, &QCheckBox::toggled, &d, [&](bool on) { setBox("box.shadow.on", on, true); });
    connect(shadowBlur, &QDoubleSpinBox::valueChanged, &d, [&](double v) { setBox("box.shadow.blur", v, true); });
    auto pickColor = [&](QPushButton *b, const std::string &path, const char *def, bool turnOn) {
        connect(b, &QPushButton::clicked, &d, [&, path, def, turnOn] {
            if (selBox < 0) return;
            const QColor c = QColorDialog::getColor(QColor(pj::toQString(pj::path(viewObj(cur, selBox), path), def)), &d);
            if (!c.isValid()) return;
            setBox(path, ss(c.name()), true);
            if (turnOn) setBox(path.substr(0, path.rfind('.')) + ".on", true, true);   // picking a colour turns it on
        });
    };
    pickColor(fillColor, "box.fill.color", "#011f53", true);
    pickColor(strokeColor, "box.stroke.color", "#ffffff", true);
    pickColor(shadowColor, "box.shadow.color", "#000000", true);
    connect(shpKind, &QComboBox::activated, &d, [&] { setBox("shape", ss(shpKind->currentData().toString()), true); });
    connect(imgFit, &QComboBox::activated, &d, [&] { setBox("fit", ss(imgFit->currentData().toString()), true); });
    connect(imgPick, &QPushButton::clicked, &d, [&] {
        const QString f = QFileDialog::getOpenFileName(&d, t("Picture"), QString(), nm("Pictures (*.png *.jpg *.jpeg *.gif *.bmp *.webp);;All files (*)"));
        if (!f.isEmpty()) setBox("media", ss(f), true);
    });
    // the slide picture: pick, drag and resize objects
    preview->setFocusPolicy(Qt::ClickFocus);
    preview->setMouseTracking(true);
    preview->onSelect = [&](int i) {
        selBox = i;
        if (i >= 0) {
            const QString type = pj::str(viewObj(cur, i), "type");
            if (type == "text") tabs->setCurrentWidget(objScroll);
            else if (type != "main" || tabs->currentWidget() == objScroll) tabs->setCurrentWidget(shpScroll);
        }
        fillBoxes();
    };
    preview->onMove = [&](int i, const QRectF &r, bool done) {
        if (i < 0 || i >= boxCount(cur)) return;
        Json &b = objRef(i)["box"];
        b["x"] = std::round(r.x() * 10) / 10;
        b["y"] = std::round(r.y() * 10) / 10;
        b["w"] = std::round(r.width() * 10) / 10;
        b["h"] = std::round(r.height() * 10) / 10;
        if (!done) {   // only this editor's picture while the mouse moves
            if (item()) preview->setImage(render(cur, QSize(960, 540)));
            return;
        }
        boxesChanged(true);
    };
    preview->onDelete = deleteBox;


    // a media setting changed: keep it on this slide, and update the projector in place if it's showing
    connect(mediaEd, &MediaPropsEditor::changed, &d, [&] {
        Json *src = source();
        if (!src || cur >= int(slides_.size())) return;
        const Json P = mediaEd->props();
        QString path;
        if (slides_[cur].hasMedia()) {
            act(cur)["mediaProps"] = P;
            slides_[cur].media["props"] = P;
            path = pj::str(slides_[cur].media, "path");
        } else if (pj::at(act(cur), "media").is_object()) {
            act(cur)["media"]["props"] = P;
            path = pj::str(act(cur)["media"], "path");
        } else {
            return;
        }
        saveSoon();
        if (media_.is_object() && liveKey_ == cur_.key && liveIdx_ == cur && pj::str(media_, "path") == path) {
            media_["props"] = P;
            engine_->updateProps(P);
            paintMediaBar();
        }
        gridLater.start();
        preview->setImage(render(cur, QSize(1280, 720)));
        if (QListWidgetItem *li = list->item(cur)) li->setIcon(QIcon(QPixmap::fromImage(render(cur, QSize(352, 198)))));
    });
    connect(resetMedia, &QPushButton::clicked, &d, [&] {
        if (!source()) return;
        Json &a = act(cur);
        a.erase("mediaProps");
        if (pj::at(a, "media").is_object()) a["media"]["props"] = nullptr;
        tidyAct(cur);
        saveSoon();
        slides_ = slidesFor(*curItem());
        gridLater.start();
        fillAll();
    });
    connect(chooseBg, &QPushButton::clicked, &d, [&] {
        const QString f = QFileDialog::getOpenFileName(&d, nm("Choose background…"), QString(),
                                                       nm("Pictures and videos (*.png *.jpg *.jpeg *.gif *.bmp *.webp *.mp4 *.mov *.m4v *.avi *.mkv *.webm *.wmv);;All files (*)"));
        if (f.isEmpty()) return;
        mediaDropped(-1, cur, false, f);
        slides_ = slidesFor(*curItem());
        fillAll();
    });
    connect(removeBg, &QPushButton::clicked, &d, [&] {
        removeSlideBackground(cur);
        slides_ = slidesFor(*curItem());
        fillAll();
    });

    // ================= filling =================
    fillAll = [&] {
        if (!item() || slides_.empty()) return;
        cur = std::clamp(cur, 0, int(slides_.size()) - 1);
        filling = true;
        const Slide &sl = slides_[cur];
        const Json th = effTheme(cur);
        const Json tx = pj::at(th, "text");
        for (auto &f : loaders) f(tx);
        // words
        const bool canWords = slideSource().obj && sl.src >= 0;
        if (!words->hasFocus()) {
            QSignalBlocker b(words);
            words->setPlainText(sl.text);
        }
        words->setReadOnly(!canWords);
        wordsNote->setText(canWords ? QString() : cur_.kind == "bible" ? t("Scripture text can't be edited here.") : QString());
        wordsNote->setVisible(!wordsNote->text().isEmpty());
        // where the look comes from
        Json *src = source();
        const bool slideOwn = pj::at(act(cur), "textStyle").is_object();
        tidyAct(cur);
        const bool itemOwn = src && pj::at(*src, "textStyle").is_object() && !pj::at(*src, "textStyle").empty();
        QString note = t("Text changes are laid over the slide's theme, so it keeps the rest of its look.");
        if (slideOwn) note += " " + t("This slide has its own text changes.");
        if (itemOwn) note += " " + t("Every slide has text changes.");
        styleNote->setText(note);
        // media
        const Json m = slideMedia(cur);
        const bool own = sl.hasMedia(), bg = !own && m.is_object();
        if (m.is_object()) {
            mediaHead->setText("<b>" + (own ? t("Picture or video on this slide") : t("Background of this slide")) + ":</b> " +
                               pj::str(m, "name").toHtmlEscaped() + "<br><span style='color:#9aa3ad'>" +
                               t("These settings are for this slide only. To change the file everywhere, use Media properties in the media bin.") + "</span>");
            mediaEd->setEnabled(true);
            mediaEd->setProps(SlideRenderer::mediaProps(m), pj::str(m, "type") == "video");
        } else {
            mediaHead->setText(t("This slide has no picture or video. Choose a background, or drag one from the media bin onto the slide."));
            mediaEd->setEnabled(false);
        }
        removeBg->setVisible(bg);
        resetMedia->setVisible(m.is_object());
        chooseBg->setVisible(!own);
        where->setText(t(QString("Slide %1 of %2").arg(cur + 1).arg(slides_.size())) + (sl.label.isEmpty() ? QString() : QString::fromUtf8(" · ") + sl.label));
        preview->setImage(render(cur, QSize(1280, 720)));
        if (list->count() != int(slides_.size())) fillList();
        else {
            for (int i = 0; i < list->count(); ++i) list->item(i)->setIcon(QIcon(QPixmap::fromImage(render(i, QSize(352, 198)))));
            QSignalBlocker b(list);
            list->setCurrentRow(cur);
        }
        filling = false;
        fillBoxes();
        thumbsLater.start();
    };
    connect(&thumbsLater, &QTimer::timeout, &d, [&] {
        if (!item()) return;
        for (int i = 0; i < list->count() && i < int(slides_.size()); ++i) list->item(i)->setIcon(QIcon(QPixmap::fromImage(render(i, QSize(352, 198)))));
        preview->setImage(render(cur, QSize(1280, 720)));
    });

    auto saveWords = [&] {
        wordsLater.stop();
        if (!slideSource().obj || cur >= int(slides_.size()) || words->isReadOnly()) return;
        const QString text = words->toPlainText().trimmed();
        if (text == slides_[cur].text) return;
        const int keep = cur;
        noSlideMacro_ = true;
        editSourceSlides(cur, [&](std::vector<Slide> &all, int s, QString &) {
            all[s].text = text;
            return true;
        });
        noSlideMacro_ = false;
        cur = std::min(keep, int(slides_.size()) - 1);
        fillAll();
    };
    connect(words, &QPlainTextEdit::textChanged, &d, [&] { if (!filling) wordsLater.start(); });
    connect(&wordsLater, &QTimer::timeout, &d, saveWords);

    // Typing on the slide itself (double-click a text box, or the slide's words): an editor laid over the
    // picture in the slide's own font, size, colour and alignment, with a small format bar above a text box.
    // It keeps the side panel in step. Settings ▸ "Type and format on the slide" hides the side text box.
    auto *inl = new QTextEdit(preview);
    inl->setObjectName("aeInline");
    inl->setAcceptRichText(false);
    inl->setFrameShape(QFrame::NoFrame);
    inl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    inl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    inl->viewport()->setAutoFillBackground(false);
    inl->document()->setDocumentMargin(0);
    inl->hide();
    QString inlValign = "middle";
    Qt::Alignment inlAlign = Qt::AlignHCenter;
    QRectF inlPc;   // where it is, in percent of the slide
    QString inlList;   // "bullet", "number" or none
    double inlSize = 60, inlPad = 0;   // text size and the box's inner margin, in 1080-line units like the slide
    bool inlBusy = false;               // a colour window is open from the format bar: keep typing afterwards

    // the format bar: font, size, colour, bold, across, up and down, list
    auto *bar = new QFrame(preview);
    bar->setObjectName("aeFormatBar");
    bar->setStyleSheet("#aeFormatBar{background:#1d2129; border:1px solid #3a404c; border-radius:7px;}"
                       "#aeFormatBar QToolButton{border:none; border-radius:4px; padding:3px; min-width:24px; min-height:24px; color:#e8eaee;}"
                       "#aeFormatBar QToolButton:hover{background:#2c323d;}"
                       "#aeFormatBar QToolButton:checked{background:#2f5fc4;}");
    auto *bh = new QHBoxLayout(bar);
    bh->setContentsMargins(6, 4, 6, 4);
    bh->setSpacing(2);
    auto *fbFont = new QFontComboBox(bar);
    fbFont->setObjectName("aeFbFont");
    fbFont->setMaximumWidth(150);
    fbFont->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    fbFont->setMinimumContentsLength(8);
    auto *fbSize = new QSpinBox(bar);
    fbSize->setObjectName("aeFbSize");
    fbSize->setRange(8, 400);
    fbSize->setToolTip(t("Size"));
    auto tool = [&](const QString &name, const QIcon &icon, const QString &tip, bool checkable) {
        auto *b = new QToolButton(bar);
        b->setObjectName(name);
        b->setIcon(icon);
        b->setIconSize(QSize(18, 18));
        b->setToolTip(tip);
        b->setCheckable(checkable);
        b->setFocusPolicy(Qt::NoFocus);   // clicking it keeps the typing going
        return b;
    };
    auto *fbColor = tool("aeFbColor", QIcon(), t("Text colour"), false);
    auto *fbBold = tool("aeFbBold", formatIcon("bold"), t("Bold"), true);
    QToolButton *fbAlign[3], *fbVAlign[3], *fbList[2];
    const char *alignKeys[3] = {"left", "center", "right"}, *alignTips[3] = {"Left", "Centre", "Right"};
    const char *vKeys[3] = {"top", "middle", "bottom"}, *vTips[3] = {"Top", "Middle", "Bottom"};
    const char *listKeys[2] = {"bullet", "number"}, *listTips[2] = {"Bullets", "Numbers"};
    bh->addWidget(fbFont);
    bh->addWidget(fbSize);
    bh->addWidget(fbColor);
    bh->addWidget(fbBold);
    auto sepLine = [&] {
        auto *l = new QFrame(bar);
        l->setFixedSize(1, 20);
        l->setStyleSheet("background:#3a404c;");
        bh->addSpacing(3);
        bh->addWidget(l);
        bh->addSpacing(3);
    };
    sepLine();
    for (int k = 0; k < 3; ++k) {
        fbAlign[k] = tool(QString("aeFbAlign_%1").arg(alignKeys[k]), formatIcon(alignKeys[k]), t(alignTips[k]), true);
        bh->addWidget(fbAlign[k]);
    }
    sepLine();
    for (int k = 0; k < 3; ++k) {
        fbVAlign[k] = tool(QString("aeFbVAlign_%1").arg(vKeys[k]), formatIcon(vKeys[k]), t(vTips[k]), true);
        bh->addWidget(fbVAlign[k]);
    }
    sepLine();
    for (int k = 0; k < 2; ++k) {
        fbList[k] = tool(QString("aeFbList_%1").arg(listKeys[k]), formatIcon(listKeys[k]), t(listTips[k]), true);
        bh->addWidget(fbList[k]);
    }
    bar->hide();

    auto placeInline = [&] {
        if (inlTarget == -2) return;
        if (inlTarget >= 0 && inlTarget < int(preview->boxes.size())) inlPc = preview->boxes[inlTarget];
        const double sc = preview->slideRect().height() / 1080.0;
        const QRectF outer = preview->toWidget(inlPc);
        const QRectF r = outer.adjusted(inlPad * sc, inlPad * sc, -inlPad * sc, -inlPad * sc);
        if (r.width() < 4 || r.height() < 4) return;
        QFont f = inl->font();
        f.setPixelSize(std::max(6, int(std::lround(inlSize * sc))));
        inl->setFont(f);
        inl->document()->setIndentWidth(f.pixelSize() * 1.4);
        inl->document()->setTextWidth(r.width());
        // like the slide ("fit"), longer text gets smaller so it stays inside the box
        while (inl->document()->size().height() > r.height() && f.pixelSize() > 8) {
            f.setPixelSize(std::max(8, int(f.pixelSize() * 0.92)));
            inl->setFont(f);
            inl->document()->setTextWidth(r.width());
        }
        const double h = std::min(r.height(), inl->document()->size().height() + 2);
        const double y = inlValign == "top" ? r.top() : inlValign == "bottom" ? r.bottom() - h : r.center().y() - h / 2;
        inl->setGeometry(QRectF(r.left(), y, r.width(), h).toAlignedRect());
        if (inlTarget >= 0) {   // the format bar just above the box (below it if there's no room)
            bar->adjustSize();
            const int bx = std::clamp(int(outer.left()), 2, std::max(2, preview->width() - bar->width() - 2));
            int by = int(outer.top()) - bar->height() - 8;
            if (by < 2) by = std::min(int(outer.bottom()) + 8, preview->height() - bar->height() - 2);
            if (by < 2) by = 2;
            bar->move(bx, by);
            bar->show();
            bar->raise();
        }
    };
    // font, colour, alignment and list from the box (or the theme, for the slide's words)
    auto styleInline = [&] {
        Json *it = item();
        if (inlTarget == -2 || !it) return;
        QString font = "Segoe UI", color = "#ffffff", align = "center";
        double weight = 600;
        if (inlTarget >= 0) {
            if (inlTarget >= boxCount(cur)) return;
            const Json B = viewObj(cur, inlTarget);
            const Json &tx = pj::at(B, "text");
            font = pj::str(tx, "font", font);
            color = pj::str(tx, "color", color);
            align = pj::str(tx, "align", align);
            inlValign = pj::str(tx, "valign", "middle");
            inlSize = pj::num(tx, "size", 60);
            inlPad = pj::num(pj::at(B, "box"), "padding", 20);
            inlList = pj::str(tx, "list");
            weight = pj::boolean(tx, "bold") ? 700 : pj::num(tx, "weight", 600);
        } else {
            const Json T = Themes::normTheme(themeForSlide(*it, cur));
            const Json &tx = pj::at(T, "text"), &bx = pj::at(T, "box");
            font = pj::str(tx, "font", font);
            color = pj::str(tx, "color", color);
            align = pj::str(tx, "align", align);
            inlValign = pj::str(tx, "valign", "middle");
            inlSize = pj::num(tx, "size", 72);
            inlPad = pj::num(bx, "padding", 20);
            inlList.clear();
            weight = pj::num(tx, "weight", 700);
            inlPc = QRectF(pj::num(bx, "x", 5.73), pj::num(bx, "y", 8.33), pj::num(bx, "w", 88.54), pj::num(bx, "h", 77.78));
        }
        inlAlign = align == "left" ? Qt::AlignLeft : align == "right" ? Qt::AlignRight : align == "justify" ? Qt::AlignJustify : Qt::AlignHCenter;
        QFont f(font);
        f.setWeight(QFont::Weight(std::clamp(int(weight), 100, 900)));
        inl->setFont(f);
        inl->setStyleSheet(QString("QTextEdit{background:transparent; border:none; color:%1; selection-background-color:#3d6fd9; selection-color:#ffffff;}").arg(color));
        {
            QSignalBlocker b(inl);
            QTextOption o = inl->document()->defaultTextOption();
            o.setAlignment(inlAlign);
            inl->document()->setDefaultTextOption(o);
            QTextCursor c(inl->document());
            c.select(QTextCursor::Document);
            QTextBlockFormat bf;
            bf.setAlignment(inlAlign);
            c.mergeBlockFormat(bf);
            // bullets or numbers, shown while typing as on the slide
            for (QTextBlock blk = inl->document()->begin(); blk.isValid(); blk = blk.next())
                if (QTextList *l = blk.textList()) l->remove(blk);
            if (!inlList.isEmpty()) {
                QTextListFormat lf;
                lf.setStyle(inlList == "number" ? QTextListFormat::ListDecimal : QTextListFormat::ListDisc);
                lf.setIndent(1);
                c.createList(lf);
            }
        }
        // the format bar shows the box's settings
        {
            const QSignalBlocker b1(fbFont), b2(fbSize);
            fbFont->setCurrentFont(QFont(font));
            fbFont->setEditText(font);
            fbSize->setValue(int(inlSize));
        }
        QPixmap sw(36, 36);
        sw.setDevicePixelRatio(2);
        sw.fill(Qt::transparent);
        {
            QPainter p(&sw);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(QPen(QColor("#8a909c"), 1));
            p.setBrush(QColor(color));
            p.drawRoundedRect(QRectF(2.5, 2.5, 13, 13), 3, 3);
        }
        fbColor->setIcon(QIcon(sw));
        fbBold->setChecked(weight >= 600);
        for (int k = 0; k < 3; ++k) fbAlign[k]->setChecked(align == alignKeys[k]);
        for (int k = 0; k < 3; ++k) fbVAlign[k]->setChecked(inlValign == vKeys[k]);
        for (int k = 0; k < 2; ++k) fbList[k]->setChecked(inlList == listKeys[k]);
    };
    auto finishInline = [&] {
        if (inlTarget == -2) return;
        inlTarget = -2;
        inlSlide = -1;
        inl->hide();
        bar->hide();
        if (wordsLater.isActive()) saveWords();
        preview->setImage(render(cur, QSize(1280, 720)));
    };
    auto openInline = [&](int target) {   // target: a text box, or -1 for the slide's words
        finishInline();
        Json *it = item();
        if (!it || cur >= int(slides_.size())) return;
        QString text;
        if (target >= 0 && viewObj(cur, target)["type"] == "main") target = -1;   // the slide text: its words
        if (target >= 0) {
            if (target >= boxCount(cur) || viewObj(cur, target)["type"] != "text") return;
            ensureCanvas(cur);   // typed into here, it becomes the slide's own
            selBox = target;
            tabs->setCurrentWidget(objScroll);
            fillBoxes();
            text = pj::str(viewObj(cur, target), "content");
        } else {
            if (words->isReadOnly()) {
                Style::toast(&d, t("This slide's words are changed in the song's lyrics."));
                return;
            }
            tabs->setCurrentWidget(textScroll);
            text = words->toPlainText();
        }
        inlTarget = target;
        inlSlide = cur;
        {
            QSignalBlocker b(inl);
            inl->setPlainText(text);
        }
        styleInline();
        preview->setImage(render(cur, QSize(1280, 720)));   // the drawn text goes; the editor shows it
        placeInline();
        inl->show();
        inl->raise();
        inl->setFocus();
        inl->moveCursor(QTextCursor::End);
    };
    connect(inl, &QTextEdit::textChanged, &d, [&] {
        if (inlTarget == -2) return;
        const QString txt = inl->toPlainText();
        if (inlTarget >= 0) {
            if (selBox != inlTarget) { selBox = inlTarget; fillBoxes(); }
            boxText->setPlainText(txt);   // saves it, like typing in the side panel
        } else {
            words->setPlainText(txt);
        }
        placeInline();
    });
    // a format bar change: saved on the box, then the editor takes it on and the typing carries on
    auto formatBox = [&](const std::string &path, const Json &val) {
        if (inlTarget < 0 || inlTarget >= boxCount(cur)) return;
        selBox = inlTarget;
        setBox(path, val, true);
        styleInline();
        placeInline();
        inl->setFocus();
    };
    connect(fbFont, &QComboBox::textActivated, &d, [&](const QString &f) { if (!f.trimmed().isEmpty()) formatBox("text.font", ss(f.trimmed())); });
    connect(fbSize, &QSpinBox::valueChanged, &d, [&](int v) {
        if (inlTarget < 0) return;
        selBox = inlTarget;
        setBox("text.size", v, true);
        styleInline();
        placeInline();
    });
    connect(fbSize, &QSpinBox::editingFinished, &d, [&] { if (inlTarget >= 0) inl->setFocus(); });
    connect(fbBold, &QToolButton::clicked, &d, [&](bool on) { formatBox("text.weight", on ? 700 : 400); });
    for (int k = 0; k < 3; ++k) {
        connect(fbAlign[k], &QToolButton::clicked, &d, [&, k] { formatBox("text.align", alignKeys[k]); });
        connect(fbVAlign[k], &QToolButton::clicked, &d, [&, k] { formatBox("text.valign", vKeys[k]); });
    }
    for (int k = 0; k < 2; ++k)
        connect(fbList[k], &QToolButton::clicked, &d, [&, k](bool on) { formatBox("text.list", on ? listKeys[k] : ""); });
    connect(fbColor, &QToolButton::clicked, &d, [&] {
        if (inlTarget < 0 || inlTarget >= boxCount(cur)) return;
        inlBusy = true;
        const QColor c = QColorDialog::getColor(QColor(pj::str(pj::at(viewObj(cur, inlTarget), "text"), "color", "#ffffff")), &d, t("Text colour"));
        inlBusy = false;
        if (c.isValid()) formatBox("text.color", ss(c.name()));
        else inl->setFocus();
    });
    // typing stops when the focus goes anywhere but the editor and its format bar
    auto maybeFinish = [&] {
        QTimer::singleShot(0, &d, [&] {
            if (inlTarget == -2 || inlBusy || inl->hasFocus() || QApplication::activePopupWidget()) return;
            QWidget *f = QApplication::focusWidget();
            if (f && (f == inl || bar->isAncestorOf(f))) return;
            finishInline();
        });
    };
    auto *inlHook = new EventHook(inl);
    inlHook->fn = [&](QEvent *e) {
        if (e->type() == QEvent::KeyPress) {
            auto *k = static_cast<QKeyEvent *>(e);
            if (k->key() == Qt::Key_Escape || ((k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) && (k->modifiers() & Qt::ControlModifier))) {
                finishInline();
                preview->setFocus();
                return true;
            }
        } else if (e->type() == QEvent::FocusOut) {
            maybeFinish();
        }
        return false;
    };
    inl->installEventFilter(inlHook);
    auto *barHook = new EventHook(bar);
    barHook->fn = [&](QEvent *e) {
        if (e->type() == QEvent::FocusOut) maybeFinish();
        return false;
    };
    fbFont->installEventFilter(barHook);
    fbSize->installEventFilter(barHook);
    preview->onOpen = [&](int i) { openInline(i); };
    preview->onOpenWords = [&] { openInline(-1); };
    preview->onLayout = [&] { placeInline(); };
    openOnSlide = [&](int i) { openInline(i); };
    if (onSlide) boxText->hide();

    connect(list, &QListWidget::currentRowChanged, &d, [&](int r) {
        if (r < 0 || r == cur) return;
        finishInline();
        if (wordsLater.isActive()) saveWords();
        cur = r;
        selBox = -1;
        words->clearFocus();
        fillAll();
    });
    connect(scopeOne, &QRadioButton::toggled, &d, [&](bool on) { allSlides = !on; });
    // ----- the toolbar -----
    {
        QMenu *m = shapeMenuBtn->menu();
        m->addAction(QString::fromUtf8("▭   ") + t("Rectangle"), &d, [&] { addShape("rect"); })->setObjectName("aeAddRect");
        m->addAction(QString::fromUtf8("▢   ") + t("Rounded rectangle"), &d, [&] { addShape("round"); })->setObjectName("aeAddRound");
        m->addAction(QString::fromUtf8("◯   ") + t("Ellipse"), &d, [&] { addShape("ellipse"); })->setObjectName("aeAddEllipse");
        m->addAction(QString::fromUtf8("╱   ") + t("Line"), &d, [&] { addShape("line"); })->setObjectName("aeAddLine");
    }
    {
        QMenu *m = mediaMenuBtn->menu();
        m->addAction(QString::fromUtf8("🖼   ") + nm("Picture on the slide…"), &d, [&] {
            const QString f = QFileDialog::getOpenFileName(&d, t("Picture"), QString(), nm("Pictures (*.png *.jpg *.jpeg *.gif *.bmp *.webp);;All files (*)"));
            addPicture(f);
        })->setObjectName("aeAddPicture");
        m->addAction(QString::fromUtf8("🎞   ") + nm("Background picture or video…"), &d, [&] { chooseBg->click(); });
        QAction *rm = m->addAction(nm("Remove background"), &d, [&] { removeBg->click(); });
        connect(m, &QMenu::aboutToShow, &d, [&, rm] { rm->setEnabled(removeBg->isVisible()); });
    }
    // Template: the theme the slide is built on (its own objects stay), for this slide or every slide
    connect(templMenuBtn->menu(), &QMenu::aboutToShow, &d, [&] {
        QMenu *m = templMenuBtn->menu();
        m->clear();
        Json s2 = previewSettings();
        s2["transition"] = 0;
        Json sample = cur < int(slides_.size()) ? slides_[cur].renderPayload(cur) : Json{{"text", "Amazing grace"}};
        sample.erase("boxes");
        sample.erase("noMain");
        if (pj::str(sample, "text").trimmed().isEmpty()) sample["text"] = ss(t("Slide text"));
        auto icon = [&](const Json &theme) {
            Json payload = sample;
            payload["theme"] = theme.is_object() ? theme : pj::at(S(), "theme");
            QImage img = SlideRenderer::renderImage(QSize(192, 108), payload, s2);
            img.setDevicePixelRatio(2);
            return QIcon(QPixmap::fromImage(img));
        };
        auto apply = [&](const QString &ref, bool all) {
            finishInline();
            if (ref.isEmpty()) clearItemTheme(all ? -1 : cur);
            else useLayout(ref, all ? -1 : cur);
            slides_ = slidesFor(*curItem());
            selBox = -1;
            fillAll();
        };
        for (bool all : {false, true}) {
            QMenu *sub = m->addMenu(all ? t("All slides") : t("This slide"));
            sub->setObjectName(all ? "aeTemplateAll" : "aeTemplateOne");
            sub->addAction(icon(Json()), t("Default theme"), &d, [apply, all] { apply(QString(), all); });
            for (const auto &th : pj::at(st(), "themes"))
                for (const auto &l : pj::at(th, "slides")) {
                    const QString ref = pj::str(th, "id") + "/" + pj::str(l, "id");
                    const QString name = pj::at(th, "slides").size() > 1 ? pj::str(th, "name") + QString::fromUtf8(" ▸ ") + pj::str(l, "name") : pj::str(th, "name");
                    sub->addAction(icon(pj::at(l, "theme")), name, &d, [apply, ref, all] { apply(ref, all); });
                }
        }
        m->addSeparator();
        m->addAction(QString::fromUtf8("✎  ") + nm("Edit this slide's look in the theme editor…"), &d, [&] {
            finishInline();
            if (cur < int(slides_.size())) {
                Json smp = slides_[cur].renderPayload(cur);
                if (pj::str(smp, "text").isEmpty()) smp["text"] = " ";
                openThemeEditor("slide", QString(), smp, false, cur);
            } else {
                openThemeEditor("item");
            }
            slides_ = slidesFor(*curItem());
            fillAll();
        });
    });
    // Background colour: a colour filling the slide, behind everything on it
    connect(bgBtn, &QPushButton::clicked, &d, [&] {
        if (!source()) return;
        const Json L0 = pj::at(canvasView(cur), "objects");
        int at = -1;
        for (int k = 0; k < int(L0.size()); ++k) {
            const Json o = viewObj(cur, k);
            const Json &b = pj::at(o, "box");
            if (pj::str(o, "type") == "shape" && pj::str(o, "shape", "rect") == "rect" && pj::num(b, "x") <= 0.5 && pj::num(b, "y") <= 0.5 &&
                pj::num(b, "x") + pj::num(b, "w") >= 99.5 && pj::num(b, "y") + pj::num(b, "h") >= 99.5) { at = k; break; }
        }
        const QColor was = at >= 0 ? QColor(pj::str(pj::at(pj::at(viewObj(cur, at), "box"), "fill"), "color", "#000000")) : QColor("#000000");
        const QColor c = QColorDialog::getColor(was, &d, t("Background colour"));
        if (!c.isValid()) return;
        Json *cv = ensureCanvas(cur);
        if (!cv) return;
        Json &L = (*cv)["objects"];
        if (at < 0) {
            L.insert(L.begin(), Json{{"id", uid()}, {"type", "shape"}, {"own", true}, {"name", "Background"}, {"shape", "rect"},
                                     {"box", {{"x", 0}, {"y", 0}, {"w", 100}, {"h", 100}, {"padding", 0}, {"fill", {{"on", true}, {"color", ss(c.name())}, {"alpha", 1}}}}}});
            at = 0;
        } else {
            L[at]["box"]["fill"]["on"] = true;
            L[at]["box"]["fill"]["color"] = ss(c.name());
            L[at]["box"]["fill"]["alpha"] = 1;
        }
        selBox = at;
        boxesChanged(true);
    });
    // building slides: a new empty one after this, a copy of this, or delete it
    connect(newSlideBtn, &QPushButton::clicked, &d, [&] {
        finishInline();
        if (wordsLater.isActive()) saveWords();
        if (!slideSource().obj) { Style::toast(&d, t("Slides can be added to songs and presentations.")); return; }
        std::vector<Slide> all = slideCopies();
        const int at = std::min(cur + 1, int(all.size()));
        all.insert(all.begin() + at, Slide());
        if (Json *o = slideActsOwner()) shiftSlideActions(*o, at, 1);
        writeSlides(all);   // (a song with an arrangement says why it can't)
        cur = std::min(at, int(slides_.size()) - 1);
        selBox = -1;
        fillList();
        fillAll();
    });
    connect(dupSlideBtn, &QPushButton::clicked, &d, [&] {
        finishInline();
        if (wordsLater.isActive()) saveWords();
        const int n = int(slides_.size());
        slideCtxAction("dup", cur);
        if (int(slides_.size()) > n) ++cur;
        fillList();
        fillAll();
    });
    connect(delSlideBtn, &QPushButton::clicked, &d, [&] {
        finishInline();
        if (wordsLater.isActive()) saveWords();
        if (slides_.size() <= 1) { Style::toast(&d, t("A song or presentation keeps at least one slide.")); return; }
        slideCtxAction("del", cur);
        cur = std::min(cur, int(slides_.size()) - 1);
        selBox = -1;
        fillList();
        fillAll();
    });
    connect(doneBtn, &QPushButton::clicked, &d, &QDialog::accept);

    fillList();
    fillAll();
    if (withBox) QTimer::singleShot(0, &d, addTextBox);
    d.exec();
    if (wordsLater.isActive()) saveWords();
    gridLater.stop();
    if (cur_.on) rebuildCur();
}
