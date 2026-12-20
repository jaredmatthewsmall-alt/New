// Advanced Edit, like ProPresenter's editor: every slide of the open song or presentation down the
// left, the slide large in the middle, and on the right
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
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QSplitter>
#include <QStyle>
#include <QTabWidget>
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

// The preview picture, scaled to the label's size
class Preview : public QLabel {
public:
    using QLabel::QLabel;
    void setImage(const QImage &img) {
        img_ = img;
        repaintImage();
    }

protected:
    void resizeEvent(QResizeEvent *e) override {
        QLabel::resizeEvent(e);
        repaintImage();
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
    }
    QImage img_;
};
}  // namespace

void ControlWindow::openAdvancedEdit(int start) {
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
    auto *shapeBtn = Style::button(Style::amp(nm("Shape, box & objects…")), nm("The full Shape & Text editor for this slide's style: the text box, its fill and objects"), &d);
    auto *doneBtn = Style::button(t("Done"), QString(), &d, true);
    head->addWidget(h2);
    head->addWidget(titleL);
    head->addStretch(1);
    head->addWidget(shapeBtn);
    head->addWidget(doneBtn);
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
    auto render = [&](int i, QSize px) {
        Json *it = item();
        if (!it || i < 0 || i >= int(slides_.size())) return QImage();
        const Slide &sl = slides_[i];
        Json payload = sl.hasMedia() && sl.text.isEmpty() ? Json{{"text", ""}} : sl.renderPayload(i);
        payload["theme"] = themeForSlide(*it, i);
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

    connect(list, &QListWidget::currentRowChanged, &d, [&](int r) {
        if (r < 0 || r == cur) return;
        if (wordsLater.isActive()) saveWords();
        cur = r;
        words->clearFocus();
        fillAll();
    });
    connect(scopeOne, &QRadioButton::toggled, &d, [&](bool on) { allSlides = !on; });
    connect(shapeBtn, &QPushButton::clicked, &d, [&] {
        openThemeEditor("item");
        slides_ = slidesFor(*curItem());
        fillAll();
    });
    connect(doneBtn, &QPushButton::clicked, &d, &QDialog::accept);

    fillList();
    fillAll();
    d.exec();
    if (wordsLater.isActive()) saveWords();
    gridLater.stop();
    if (cur_.on) rebuildCur();
}
