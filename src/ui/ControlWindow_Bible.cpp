// The Bible panel: type a reference or search words, browse books and chapters, show verses,
// add passages to the playlist or into a presentation.
#include "ControlWindow.h"

#include "Style.h"
#include "core/BibleRef.h"
#include "core/I18n.h"
#include "core/Store.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSlider>
#include <QSplitter>
#include <QStackedWidget>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>

using I18n::t;

QWidget *ControlWindow::buildBiblePanel() {
    auto *w = new QFrame(this);
    w->setObjectName("panel");
    w->setMinimumHeight(160);
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(8, 6, 8, 4);
    v->setSpacing(4);
    // row 1
    auto *r1 = new QHBoxLayout;
    bibleSearch_ = new QLineEdit(w);
    bibleSearch_->setPlaceholderText("John 3:16");
    bibleSearch_->setToolTip(t("Type a reference and press Enter to show it"));
    bibleSearch_->setMinimumWidth(200);
    bibleSearch_->installEventFilter(this);
    bibleWords_ = new QLineEdit(w);
    bibleWords_->setPlaceholderText(QString::fromUtf8("🔍 ") + t("Search"));
    bibleWords_->setToolTip(t("Search for words"));
    bibleWords_->installEventFilter(this);
    bibleTargetName_ = new QLabel(w);
    bibleTargetName_->setProperty("hint", true);
    btnBibleToPres_ = Style::button(QString::fromUtf8("＋ ") + t("Add to presentation"), QString(), w, true);
    auto *pick = Style::button(QString::fromUtf8("▾"), t("Choose which presentation"), w, true);
    auto *addPl = Style::button(QString::fromUtf8("＋ ") + t("Add to playlist"), t("Add the selected passage to the playlist"), w);
    auto *close = Style::iconButton(QString::fromUtf8("✕"), t("Close (Esc)"), w);
    r1->addWidget(bibleSearch_);
    r1->addWidget(bibleWords_);
    r1->addStretch(1);
    r1->addWidget(bibleTargetName_);
    r1->addWidget(btnBibleToPres_);
    r1->addWidget(pick);
    r1->addWidget(addPl);
    r1->addWidget(close);
    v->addLayout(r1);
    // row 2
    auto *r2 = new QHBoxLayout;
    bibleSelect_ = new QComboBox(w);
    bibleSelect_->setToolTip(t("Translation"));
    bibleSelect_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);   // long names shrink with the panel
    bibleSelect_->setMinimumContentsLength(8);
    bibleSelect_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    auto *imp = Style::iconButton(QString::fromUtf8("＋"), t("Import another translation (JSON)"), w);
    vpsSelect_ = new QComboBox(w);
    vpsSelect_->setToolTip(t("Verses per slide"));
    vpsSelect_->addItem(t("1 verse / slide"), 1);
    vpsSelect_->addItem(t("2 verses"), 2);
    vpsSelect_->addItem(t("3 verses"), 3);
    vpsSelect_->addItem(t("4 verses"), 4);
    vpsSelect_->setCurrentIndex(std::clamp(int(pj::num(S(), "versesPerSlide", 1)) - 1, 0, 3));
    bibleSplit_ = new QComboBox(w);
    bibleSplit_->setToolTip(t("Spread long verses over more slides, breaking at a full stop or comma"));
    for (auto [v2, l] : {std::pair{0, "Off"}, std::pair{110, "Short slides"}, std::pair{170, "Medium"}, std::pair{250, "Long"}}) bibleSplit_->addItem(t(l), v2);
    bibleSplit_->setCurrentIndex(std::max(0, bibleSplit_->findData(int(pj::num(S(), "bibleSplit", 0)))));
    bibleRefPos_ = new QComboBox(w);
    bibleRefPos_->setToolTip(t("Where the reference goes"));
    for (auto [k, l] : {std::pair{"theme", "As the theme says"}, std::pair{"bottom", "Bottom of screen"}, std::pair{"top", "Top of screen"},
                        std::pair{"below", "Under the text"}, std::pair{"none", "Hide"}})
        bibleRefPos_->addItem(t(l), QString(k));
    bibleRefPos_->setCurrentIndex(std::max(0, bibleRefPos_->findData(pj::str(S(), "bibleRef", "theme"))));
    numToggle_ = new QCheckBox(t("Verse #"), w);
    numToggle_->setChecked(pj::boolean(S(), "verseNumbers"));
    refHint_ = new QLabel(w);
    refHint_->setProperty("hint", true);
    refHint_->setText(I18n::html("refHint"));
    refHint_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);   // long hints never widen the window
    refHint_->setMinimumWidth(60);
    auto lbl = [&](const QString &s) {
        auto *l = new QLabel(s, w);
        l->setProperty("hint", true);
        return l;
    };
    r2->addWidget(bibleSelect_);
    r2->addWidget(imp);
    r2->addSpacing(8);
    r2->addWidget(lbl(t("Verse")));
    r2->addWidget(vpsSelect_);
    r2->addWidget(lbl(t("Split long verses")));
    r2->addWidget(bibleSplit_);
    r2->addWidget(lbl(t("Reference")));
    r2->addWidget(bibleRefPos_);
    r2->addWidget(numToggle_);
    r2->addWidget(refHint_, 1);
    v->addLayout(r2);
    // body
    auto *body = new QSplitter(Qt::Horizontal, w);
    body->setChildrenCollapsible(false);
    auto *scroll = new QScrollArea(body);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setMinimumWidth(200);
    bookBrowser_ = new QWidget(scroll);
    bookLayout_ = new QVBoxLayout(bookBrowser_);
    bookLayout_->setContentsMargins(2, 2, 6, 2);
    scroll->setWidget(bookBrowser_);
    body->addWidget(scroll);
    auto *right = new QWidget(body);
    auto *rv = new QVBoxLayout(right);
    rv->setContentsMargins(0, 0, 0, 0);
    auto *rh = new QHBoxLayout;
    chapTitle_ = new QLabel(right);
    chapTitle_->setStyleSheet("font-weight:700;");
    rh->addWidget(chapTitle_, 1);
    rh->addWidget(lbl(t(QString::fromUtf8("Click a slide to show it · Shift-click for a range"))));
    rv->addLayout(rh);
    bibleStack_ = new QStackedWidget(right);
    verses_ = new SlideGrid(bibleStack_);
    verses_->setThumbWidth(int(pj::num(S(), "bibleZoom", 220)));
    connect(verses_, &SlideGrid::cardClicked, this, [this](int, int i, Qt::KeyboardModifiers m) { bibleCardClicked(i, m); });
    searchResults_ = new QListWidget(bibleStack_);
    searchResults_->setWordWrap(true);
    searchResults_->setStyleSheet("QListWidget::item { border-bottom:1px solid #23272e; padding:0px; }");
    bibleStack_->addWidget(verses_);
    bibleStack_->addWidget(searchResults_);
    searchResults_->viewport()->installEventFilter(this);   // refit the rows when it resizes
    rv->addWidget(bibleStack_, 1);
    body->addWidget(right);
    body->setStretchFactor(1, 1);
    body->setSizes({250, 700});
    v->addWidget(body, 1);
    // footer
    auto *f = new QHBoxLayout;
    auto *prev = Style::button(t(QString::fromUtf8("‹ Verse")), QString(), w);
    auto *next = Style::button(t(QString::fromUtf8("Verse ›")), QString(), w);
    auto *zoom = new QSlider(Qt::Horizontal, w);
    zoom->setRange(140, 420);
    zoom->setValue(verses_->thumbWidth());
    zoom->setFixedWidth(130);
    f->addWidget(prev);
    f->addWidget(next);
    f->addStretch(1);
    f->addWidget(lbl(t("Size")));
    f->addWidget(zoom);
    v->addLayout(f);

    // ----- wiring -----
    bibleQueryTimer_.setSingleShot(true);
    bibleQueryTimer_.setInterval(140);
    connect(&bibleQueryTimer_, &QTimer::timeout, this, [this] { handleBibleQuery(false); });
    connect(bibleSearch_, &QLineEdit::textEdited, this, [this] { bibleQueryTimer_.start(); });
    connect(bibleSearch_, &QLineEdit::returnPressed, this, [this] {
        bibleQueryTimer_.stop();
        if (kbIndex_ >= 0 && kbIndex_ < searchResults_->count() && bibleStack_->currentIndex() == 1) {
            emit searchResults_->itemDoubleClicked(searchResults_->item(kbIndex_));
            return;
        }
        handleBibleQuery(true);
        if (lastParsed_.ok) bibleSearch_->selectAll();
    });
    bibleWordsTimer_.setSingleShot(true);
    bibleWordsTimer_.setInterval(160);
    connect(&bibleWordsTimer_, &QTimer::timeout, this, [this] {
        const QString q = bibleWords_->text().trimmed();
        if (q.size() < 2) { bibleStack_->setCurrentIndex(0); return; }
        keywordSearch(q, -1);
    });
    connect(bibleWords_, &QLineEdit::textEdited, this, [this] { bibleWordsTimer_.start(); });
    connect(searchResults_, &QListWidget::itemClicked, this, [this](QListWidgetItem *it) {
        const int b = it->data(Qt::UserRole).toInt(), c = it->data(Qt::UserRole + 1).toInt(), vv = it->data(Qt::UserRole + 2).toInt();
        if (c == 0) { showChapter(b, 1); renderBooks(b); return; }
        showChapter(b, c, {vv, vv});
        bv_.anchor = vv;
    });
    connect(searchResults_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *it) {
        const int b = it->data(Qt::UserRole).toInt(), c = it->data(Qt::UserRole + 1).toInt(), vv = it->data(Qt::UserRole + 2).toInt();
        if (c == 0) return;
        showChapter(b, c, {vv, vv});
        bv_.anchor = vv;
        for (int i = 0; i < int(bvSlides_.size()); ++i)
            if (vv >= bvSlides_[i].v1 && vv <= bvSlides_[i].v2) { bibleCardClicked(i, Qt::NoModifier); break; }
    });
    connect(bibleSelect_, &QComboBox::activated, this, [this] {
        S()["defaultBible"] = ss(bibleSelect_->currentData().toString());
        saveSoon();
        loadBible(bibleSelect_->currentData().toString());
        if (!bibleSearch_->text().isEmpty()) handleBibleQuery(false);
    });
    connect(imp, &QPushButton::clicked, this, [this] {
        const QString f = QFileDialog::getOpenFileName(this, t("Import a Bible"), QString(), "Bible (*.json);;All files (*)");
        if (f.isEmpty()) return;
        BibleInfo info;
        QString err;
        if (!bibleLib_.importFile(f, info, &err)) { Style::toast(this, t("Could not import") + ": " + err); return; }
        fillBibleSelect();
        bibleSelect_->setCurrentIndex(std::max(0, bibleSelect_->findData(info.id)));
        loadBible(info.id);
        Style::toast(this, t("Imported") + " " + info.name);
    });
    connect(vpsSelect_, &QComboBox::activated, this, [this] {
        S()["versesPerSlide"] = vpsSelect_->currentData().toInt();
        saveSoon();
        showChapter(bv_.book, bv_.chapter, bv_.sel, bv_.only);
        if (cur_.kind == "bible") {
            const bool wasLive = liveKey_ == cur_.key;
            rebuildCur();
            if (wasLive) { liveKey_.clear(); liveIdx_ = -1; }
        }
    });
    connect(bibleSplit_, &QComboBox::activated, this, [this] {
        S()["bibleSplit"] = bibleSplit_->currentData().toInt();
        pushSettings();
        showChapter(bv_.book, bv_.chapter, bv_.sel, bv_.only);
        if (cur_.kind == "bible") rebuildCur();
    });
    connect(bibleRefPos_, &QComboBox::activated, this, [this] {
        S()["bibleRef"] = ss(bibleRefPos_->currentData().toString());
        pushSettings();
        showChapter(bv_.book, bv_.chapter, bv_.sel, bv_.only);
        if (cur_.kind == "bible") {
            rebuildCur();
            if (liveKey_ == cur_.key) goLive(liveIdx_);
        }
    });
    connect(numToggle_, &QCheckBox::toggled, this, [this](bool on) {
        S()["verseNumbers"] = on;
        saveSoon();
        showChapter(bv_.book, bv_.chapter, bv_.sel, bv_.only);
        if (cur_.kind == "bible") rebuildCur();
    });
    connect(close, &QPushButton::clicked, this, [this] { showBible(false); });
    connect(addPl, &QPushButton::clicked, this, [this] {
        openPassage(bv_.book, bv_.chapter, bv_.sel.first, bv_.sel.second, false, bv_.sel.first && bv_.oneSlide);
        addCurToPlaylist();
    });
    connect(btnBibleToPres_, &QPushButton::clicked, this, &ControlWindow::addScriptureToPres);
    connect(pick, &QPushButton::clicked, this, [this] { pickPresTarget(); });
    connect(prev, &QPushButton::clicked, this, [this] { bibleStep(-1); });
    connect(next, &QPushButton::clicked, this, [this] { bibleStep(1); });
    connect(zoom, &QSlider::valueChanged, this, [this](int z) {
        verses_->setThumbWidth(z);
        S()["bibleZoom"] = z;
        saveSoon();
    });
    return w;
}

void ControlWindow::fillBibleSelect() {
    if (!bibleSelect_) return;
    QSignalBlocker b(bibleSelect_);
    bibleSelect_->clear();
    for (const BibleInfo &bi : bibleLib_.list()) bibleSelect_->addItem(bi.id + QString::fromUtf8(" — ") + bi.name, bi.id);
    if (bible_) bibleSelect_->setCurrentIndex(std::max(0, bibleSelect_->findData(bible_->id)));
}

void ControlWindow::loadBible(const QString &id) {
    QString err;
    auto b = bibleLib_.load(id, &err);
    if (!b) {
        if (!bible_) b = bibleLib_.load("KJV", &err);
        if (!b) { Style::toast(this, t("Could not load the Bible") + ": " + err); return; }
    }
    bible_ = b;
    if (bibleSelect_) {
        QSignalBlocker bl(bibleSelect_);
        bibleSelect_->setCurrentIndex(std::max(0, bibleSelect_->findData(bible_->id)));
    }
    bv_.book = std::clamp(bv_.book, 0, std::max(0, int(bible_->books.size()) - 1));
    renderBooks();
    showChapter(bv_.book, bv_.chapter);
    if (cur_.kind == "bible") {
        // the open passage follows the translation
        Json *it = curItem();
        if (it && cur_.itemId.isEmpty()) (*it)["bibleId"] = ss(bible_->id);
        rebuildCur();
    }
}

std::vector<Slide> ControlWindow::bibleSlides(int book, int chapter, int start, int end, bool oneSlide) {
    if (!bible_) return {};
    return Slides::forBible(*bible_, book, chapter, start, end, oneSlide);
}

void ControlWindow::openPassage(int book, int chapter, int start, int end, bool browse, bool oneSlide) {
    if (!bible_ || book < 0 || book >= int(bible_->books.size())) return;
    const int len = bible_->verseCount(book, chapter);
    const int s = start ? start : 1, e = end ? end : (start ? start : len);
    const bool whole = !start || browse;
    const QString bname = bible_->books[book].name;
    Json item = {{"type", "bible"}, {"bibleId", ss(bible_->id)}, {"book", book}, {"chapter", chapter}, {"start", whole ? 1 : s},
                 {"end", whole ? len : e}, {"oneSlide", oneSlide}};
    QString title = whole ? QString("%1 %2").arg(bname).arg(chapter) : QString("%1 %2:%3%4").arg(bname).arg(chapter).arg(s).arg(e > s ? "-" + QString::number(e) : QString());
    item["title"] = ss(title);
    openAdhoc(item, QString("bible:%1:%2:%3:%4:%5:%6").arg(bible_->id).arg(book).arg(chapter).arg(pj::integer(item, "start")).arg(pj::integer(item, "end")).arg(oneSlide ? 1 : 0),
              title, bible_->name);
    if (bv_.book != book || bv_.chapter != chapter) showChapter(book, chapter);
}

void ControlWindow::renderBooks(int selected) {
    if (!bookLayout_ || !bible_) return;
    while (QLayoutItem *i = bookLayout_->takeAt(0)) {
        if (i->widget()) { i->widget()->hide(); i->widget()->deleteLater(); }
        if (i->layout()) {
            while (QLayoutItem *j = i->layout()->takeAt(0)) {
                if (j->widget()) { j->widget()->hide(); j->widget()->deleteLater(); }
                delete j;
            }
        }
        delete i;
    }
    auto mkBtn = [&](const QString &text, bool active) {
        auto *b = new QPushButton(text, bookBrowser_);
        b->setCheckable(true);
        b->setChecked(active);
        b->setStyleSheet("QPushButton { padding:3px 2px; font-size:8.5pt; }");
        return b;
    };
    if (selected >= 0 && selected < int(bible_->books.size())) {
        auto *row = new QHBoxLayout;
        auto *back = Style::button(QString::fromUtf8("◀ ") + t("Books"), QString(), bookBrowser_);
        connect(back, &QPushButton::clicked, this, [this] { renderBooks(); });
        auto *name = new QLabel("<b>" + bible_->books[selected].name.toHtmlEscaped() + "</b>", bookBrowser_);
        row->addWidget(back);
        row->addWidget(name, 1);
        bookLayout_->addLayout(row);
        auto *g = new QGridLayout;
        g->setSpacing(3);
        const int n = bible_->chapterCount(selected);
        for (int c = 1; c <= n; ++c) {
            auto *b = mkBtn(QString::number(c), bv_.book == selected && bv_.chapter == c);
            connect(b, &QPushButton::clicked, this, [this, selected, c] {
                showChapter(selected, c);
                openPassage(selected, c, 0, 0, true);
                renderBooks(selected);
            });
            g->addWidget(b, (c - 1) / 6, (c - 1) % 6);
        }
        bookLayout_->addLayout(g);
        bookLayout_->addStretch(1);
        return;
    }
    auto shortName = [](QString n) {
        if (isCJK(n)) {
            n.remove(QRegularExpression(QString::fromUtf8("による福音書|人への|への|の手紙|手紙")));
            return n.left(5);
        }
        n.replace("Song of Solomon", "Song");
        return n.left(n.size() && n[0].isDigit() ? 6 : 5);
    };
    for (int part = 0; part < 2; ++part) {
        auto *lbl = new QLabel(t(part == 0 ? "Old Testament" : "New Testament").toUpper(), bookBrowser_);
        lbl->setProperty("sublabel", true);
        bookLayout_->addWidget(lbl);
        auto *g = new QGridLayout;
        g->setSpacing(3);
        int k = 0;
        for (int i = part == 0 ? 0 : 39; i < (part == 0 ? std::min(39, int(bible_->books.size())) : int(bible_->books.size())); ++i, ++k) {
            auto *b = mkBtn(shortName(bible_->books[i].name), bv_.book == i);
            b->setToolTip(bible_->books[i].name);
            connect(b, &QPushButton::clicked, this, [this, i] { renderBooks(i); });
            g->addWidget(b, k / 4, k % 4);
        }
        bookLayout_->addLayout(g);
    }
    bookLayout_->addStretch(1);
}

void ControlWindow::showChapter(int book, int chapter, std::pair<int, int> sel, std::pair<int, int> only) {
    if (!bible_ || book < 0 || book >= int(bible_->books.size())) return;
    chapter = std::clamp(chapter, 1, std::max(1, bible_->chapterCount(book)));
    bv_.book = book;
    bv_.chapter = chapter;
    bv_.sel = sel;
    bv_.anchor = sel.first;
    bv_.only = only;   // a typed reference shows just those verses
    const QString bname = bible_->books[book].name;
    chapTitle_->setText(only.first ? QString("%1 %2:%3%4  ·  %5").arg(bname).arg(chapter).arg(only.first).arg(only.second > only.first ? "-" + QString::number(only.second) : QString()).arg(bible_->id)
                                   : QString("%1 %2  ·  %3").arg(bname).arg(chapter).arg(bible_->id));
    const int len = bible_->verseCount(book, chapter);
    bvSlides_ = only.first ? bibleSlides(book, chapter, only.first, only.second, false) : bibleSlides(book, chapter, 1, len, false);
    bibleStack_->setCurrentIndex(0);
    GridSection sec;
    const Json tkind = {{"type", "bible"}};
    for (int i = 0; i < int(bvSlides_.size()); ++i) {
        const Slide &sl = bvSlides_[i];
        GridCard c;
        c.payload = sl.renderPayload(i);
        c.payload["theme"] = themeForSlide(tkind, i);
        c.caption = sl.reference.section(QString::fromUtf8("  ·  "), 0, 0);
        c.v1 = sl.v1;
        c.v2 = sl.v2;
        sec.cards.push_back(std::move(c));
    }
    std::vector<GridSection> secs;
    secs.push_back(std::move(sec));
    verses_->setSections(std::move(secs));
    paintVerseSel();
    paintVerseLive();
    if (sel.first)
        for (int i = 0; i < int(bvSlides_.size()); ++i)
            if (sel.first >= bvSlides_[i].v1 && sel.first <= bvSlides_[i].v2) { verses_->scrollToCard(0, i, true); break; }
}

void ControlWindow::bibleCardClicked(int i, Qt::KeyboardModifiers mods) {
    if (i < 0 || i >= int(bvSlides_.size())) return;
    const int v1 = bvSlides_[i].v1, v2 = bvSlides_[i].v2, book = bv_.book, chapter = bv_.chapter;
    if ((mods & Qt::ShiftModifier) && bv_.anchor) {
        const int a = std::min(bv_.anchor, v1), z = std::max(bv_.anchor, v2);
        bv_.sel = {a, z};
        bv_.oneSlide = true;
        paintVerseSel();
        openPassage(book, chapter, a, z, false, true);
        goLive(0);
    } else {
        bv_.sel = {v1, v2};
        bv_.anchor = v1;
        bv_.oneSlide = false;
        paintVerseSel();
        if (bv_.only.first) openPassage(book, chapter, bv_.only.first, bv_.only.second);
        else openPassage(book, chapter, 0, 0, true);
        int k = 0;
        for (int j = 0; j < int(slides_.size()); ++j) if (v1 >= slides_[j].v1 && v1 <= slides_[j].v2) { k = j; break; }
        goLive(k);
    }
}

void ControlWindow::paintVerseSel() {
    if (!verses_) return;
    if (!bv_.sel.first) verses_->setSelection(-1, -1, -1);
    else verses_->setSelection(0, bv_.sel.first, bv_.sel.second);
}

void ControlWindow::paintVerseLive() {
    if (!verses_) return;
    verses_->setLive(-1, -1);
    if (liveKey_.isEmpty() || !cur_.on || cur_.kind != "bible" || liveKey_ != cur_.key) return;
    if (cur_.book != bv_.book || cur_.chapter != bv_.chapter) return;
    if (liveIdx_ < 0 || liveIdx_ >= int(slides_.size())) return;
    const Slide &sl = slides_[liveIdx_];
    for (int i = 0; i < int(bvSlides_.size()); ++i)
        if (bvSlides_[i].v2 >= sl.v1 && bvSlides_[i].v1 <= sl.v2) {
            verses_->setLive(0, i);
            verses_->scrollToCard(0, i);
            break;
        }
}

void ControlWindow::handleBibleQuery(bool enter) {
    if (!bible_) return;
    const QString q = bibleSearch_->text().trimmed();
    lastParsed_ = Parsed();
    kbIndex_ = -1;
    auto hint = [this](const QString &html, const char *state) {
        refHint_->setText(html);
        refHint_->setProperty("good", QString(state) == "good");
        refHint_->setProperty("bad", QString(state) == "bad");
        refHint_->style()->unpolish(refHint_);
        refHint_->style()->polish(refHint_);
    };
    if (q.isEmpty()) {
        hint(I18n::html("refHint"), "");
        bibleStack_->setCurrentIndex(0);
        return;
    }
    const QString qn = q.normalized(QString::NormalizationForm_KC);
    static const QRegularExpression looks1(QString::fromUtf8("\\d\\s*$|\\d\\s*[:.,-]|\\s\\d|\\d\\s*(장|章)"));
    static const QRegularExpression looks2("^[1-3]?\\s*\\p{L}+\\s*\\d", QRegularExpression::CaseInsensitiveOption);
    const bool looksRef = looks1.match(qn).hasMatch() || looks2.match(qn).hasMatch();
    BibleRef::Ref ref;
    if (looksRef && BibleRef::parse(q, ref) && ref.book >= 0 && ref.book < int(bible_->books.size())) {
        const QString bname = bible_->books[ref.book].name;
        const int nch = bible_->chapterCount(ref.book);
        if (ref.chapter > nch) { hint(t(QString("%1 has %2 chapters.").arg(bname).arg(nch)), "bad"); return; }
        const int len = bible_->verseCount(ref.book, ref.chapter);
        const int s = ref.start ? ref.start : 1;
        const int e = ref.endChapter ? len : (ref.end ? ref.end : (ref.start ? ref.start : len));
        if (s > len) { hint(t(QString("%1 %2 has %3 verses.").arg(bname).arg(ref.chapter).arg(len)), "bad"); return; }
        lastParsed_ = {true, ref.book, ref.chapter, ref.start ? s : 0, ref.start ? std::min(e, len) : 0};
        const QString label = ref.start ? QString("%1 %2:%3%4").arg(bname).arg(ref.chapter).arg(s).arg(lastParsed_.end > s ? "-" + QString::number(lastParsed_.end) : QString())
                                        : QString("%1 %2").arg(bname).arg(ref.chapter);
        hint(I18n::html("refOk", {{"label", label.toHtmlEscaped()}, {"id", bible_->id.toHtmlEscaped()}}), "good");
        bibleStack_->setCurrentIndex(0);
        std::pair<int, int> rng = lastParsed_.start ? std::pair{lastParsed_.start, lastParsed_.end} : std::pair{0, 0};
        showChapter(ref.book, ref.chapter, rng, rng);
        if (enter) {
            // Enter only opens and highlights the passage; it goes live when a verse slide is clicked
            openPassage(ref.book, ref.chapter, lastParsed_.start, lastParsed_.end);
            verses_->scrollToCard(0, 0, true);
        }
        return;
    }
    const int bi = BibleRef::findBook(q);
    const bool isBook = bi >= 0 && q.size() >= 2 && bi < int(bible_->books.size());
    const bool cjk = isCJK(q);
    if (q.size() < (cjk ? 2 : 3)) {
        hint(isBook ? t("Book") + ": " + bible_->books[bi].name + QString::fromUtf8(" — ") + t("add a chapter number") : t(QString::fromUtf8("Keep typing…")), "");
        return;
    }
    keywordSearch(q, isBook ? bi : -1);
}

void ControlWindow::keywordSearch(const QString &q, int bookHint) {
    if (!bible_) return;
    SearchResult r = searchBible(*bible_, q, 300);
    searchResults_->clear();
    kbIndex_ = -1;
    if (bookHint >= 0) {
        auto *li = new QListWidgetItem(QString::fromUtf8("▶ ") + t("Open") + " " + bible_->books[bookHint].name);
        li->setData(Qt::UserRole, bookHint);
        li->setData(Qt::UserRole + 1, 0);
        li->setForeground(QColor("#fdc906"));
        searchResults_->addItem(li);
    }
    auto *count = new QListWidgetItem(t(QString("%1 verse%2 found").arg(QLocale().toString(r.total)).arg(r.total == 1 ? "" : "s")) +
                                      (r.total > 300 ? " " + t("(showing 300)") : QString()));
    count->setFlags(Qt::NoItemFlags);
    count->setForeground(QColor("#8d939c"));
    searchResults_->addItem(count);
    QStringList terms;
    for (const QString &w : r.terms) terms << (isCJK(w) ? QString() : QString("\\b")) + QRegularExpression::escape(w);
    QRegularExpression re(terms.isEmpty() ? QString("$^") : "(" + terms.join('|') + ")", QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    for (const SearchHit &h : r.hits) {
        const QString *txt = bible_->verse(h.book, h.chapter, h.verse);
        if (!txt) continue;
        auto *li = new QListWidgetItem;
        li->setData(Qt::UserRole, h.book);
        li->setData(Qt::UserRole + 1, h.chapter);
        li->setData(Qt::UserRole + 2, h.verse);
        QString html = txt->toHtmlEscaped();
        html.replace(re, "<span style='background:#fdc906;color:#011f53'>\\1</span>");
        auto *lab = new QLabel(QString("<b>%1 %2:%3</b>&nbsp; %4").arg(bible_->books[h.book].name.toHtmlEscaped()).arg(h.chapter).arg(h.verse).arg(html));
        lab->setWordWrap(true);
        lab->setAlignment(Qt::AlignLeft | Qt::AlignTop);
        lab->setAttribute(Qt::WA_TransparentForMouseEvents);
        lab->setContentsMargins(8, 7, 8, 7);
        searchResults_->addItem(li);
        searchResults_->setItemWidget(li, lab);
    }
    bibleStack_->setCurrentIndex(1);
    fitSearchRows();
    refHint_->setText(t("Click a result to open it, double-click to go live. Quotes = exact phrase."));
}

// Word-wrapped result rows get their height from the list's real width (again whenever it resizes)
void ControlWindow::fitSearchRows() {
    if (!searchResults_) return;
    const int w = std::max(120, searchResults_->viewport()->width() - 16);
    for (int i = 0; i < searchResults_->count(); ++i) {
        QListWidgetItem *li = searchResults_->item(i);
        if (auto *lab = qobject_cast<QLabel *>(searchResults_->itemWidget(li))) li->setSizeHint(QSize(0, lab->heightForWidth(w) + 4));
    }
}

void ControlWindow::bibleStep(int d) {
    if (cur_.kind == "bible" && liveKey_ == cur_.key) return nav(d > 0 ? "next" : "prev");
    if (bvSlides_.empty()) return;
    int at = -1;
    for (int i = 0; i < int(bvSlides_.size()); ++i)
        if (bv_.sel.first && bvSlides_[i].v2 >= bv_.sel.first && bvSlides_[i].v1 <= bv_.sel.second) { at = i; break; }
    bibleCardClicked(std::clamp(at < 0 ? 0 : at + d, 0, int(bvSlides_.size()) - 1), Qt::NoModifier);
}

void ControlWindow::showBible(bool on) {
    biblePanel_->setVisible(on);
    btnBible_->setProperty("on", on);
    btnBible_->style()->unpolish(btnBible_);
    btnBible_->style()->polish(btnBible_);
    if (on) {
        paintBibleAdd();
        bibleSearch_->setFocus();
        bibleSearch_->selectAll();
    } else {
        scriptureAt_ = -1;
    }
}

// ----- scripture into a presentation -----
void ControlWindow::rememberPresTarget(const Json &it) {
    const QString type = pj::str(it, "type");
    Json t2;
    if (type == "pres") t2 = {{"type", "pres"}, {"presId", pj::at(it, "presId")}};
    else if (type == "text" && pj::truthy(pj::at(it, "id"))) t2 = {{"type", "text"}, {"itemId", pj::at(it, "id")}};
    else return;
    if (presTarget_ != t2) scriptureAt_ = -1;
    presTarget_ = t2;
}

void ControlWindow::paintBibleAdd() {
    if (cur_.on) rememberPresTarget(*curItem());
    QString title;
    if (pj::str(presTarget_, "type") == "pres") {
        if (Json *p = findPres(pj::str(presTarget_, "presId"))) title = pj::str(*p, "title");
    } else if (pj::str(presTarget_, "type") == "text") {
        for (const auto &pl : pj::at(st(), "playlists"))
            for (const auto &it : pj::at(pl, "items"))
                if (pj::str(it, "id") == pj::str(presTarget_, "itemId")) title = pj::str(it, "title");
    }
    btnBibleToPres_->setToolTip(title.isEmpty() ? t("Choose a presentation") : t("Add the selected verses to") + " " + title);
    bibleTargetName_->setText(title.isEmpty() ? QString() : QString::fromUtf8("→ ") + title);
}

void ControlWindow::pickPresTarget(const std::function<void()> &then) {
    QMenu m(this);
    std::vector<const Json *> list;
    for (const auto &p : pj::at(st(), "presentations")) list.push_back(&p);
    std::sort(list.begin(), list.end(), [](const Json *a, const Json *b) { return QString::localeAwareCompare(pj::str(*a, "title"), pj::str(*b, "title")) < 0; });
    for (const Json *p : list) {
        const QString id = pj::str(*p, "id");
        QAction *a = m.addAction(QString(QString::fromUtf8("▭  ") + pj::str(*p, "title") + QString::fromUtf8("  ·  ") + libName(pj::str(*p, "libId"))).replace('&', "&&"), this, [this, id, then] {
            presTarget_ = {{"type", "pres"}, {"presId", ss(id)}};
            scriptureAt_ = -1;
            paintBibleAdd();
            if (then) then();
        });
        a->setCheckable(true);
        a->setChecked(pj::str(presTarget_, "presId") == id);
    }
    m.addSeparator();
    m.addAction(QString::fromUtf8("＋  ") + t(QString::fromUtf8("New presentation…")), this, [this] { editPres(QString(), false); });
    m.exec(QCursor::pos());
}

void ControlWindow::addScriptureToPres() {
    Json *obj = nullptr;
    const char *field = "text";
    QString title;
    if (pj::str(presTarget_, "type") == "pres") {
        obj = findPres(pj::str(presTarget_, "presId"));
        if (obj) title = pj::str(*obj, "title");
    } else if (pj::str(presTarget_, "type") == "text") {
        for (auto &pl : pj::arr(st(), "playlists"))
            for (auto &it : pj::arr(pl, "items"))
                if (pj::str(it, "id") == pj::str(presTarget_, "itemId")) obj = &it;
        if (obj) title = pj::str(*obj, "title");
    }
    if (!obj) return pickPresTarget([this] { addScriptureToPres(); });
    if (!bv_.sel.first) { toast("Click a verse first (Shift-click for a range)."); return; }
    std::vector<Slide> verses = bibleSlides(bv_.book, bv_.chapter, bv_.sel.first, bv_.sel.second, false);
    std::vector<Slide> slides = Slides::parse(pj::str(*obj, field));
    for (Slide &s : slides) if (!s.ownRef) s.reference.clear();
    const int at = scriptureAt_ >= 0 && scriptureAt_ <= int(slides.size()) ? scriptureAt_ : int(slides.size());
    std::vector<Slide> add;
    for (const Slide &v : verses) {
        Slide s;
        s.label = v.reference.section(QString::fromUtf8("  ·  "), 0, 0);
        s.text = v.text;
        s.reference = v.reference;
        s.ownRef = true;
        add.push_back(s);
    }
    slides.insert(slides.begin() + at, add.begin(), add.end());
    scriptureAt_ = at + int(add.size());
    (*obj)[field] = ss(Slides::toText(slides));
    saveSoon();
    if (cur_.on) {
        Json *it = curItem();
        if ((pj::str(*it, "type") == "pres" && pj::str(*it, "presId") == pj::str(presTarget_, "presId")) ||
            (pj::str(*it, "type") == "text" && pj::str(*it, "id") == pj::str(presTarget_, "itemId")))
            rebuildCur();
    }
    renderItems();
    if (!add.empty()) Style::toast(this, add[0].label + (add.size() > 1 ? QString::fromUtf8(" …") : QString()) + QString::fromUtf8(" → ") + title);
}
