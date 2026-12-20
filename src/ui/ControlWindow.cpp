#include "ControlWindow.h"

#include "audio/AudioRouting.h"
#include "remote/QlcClient.h"
#include "remote/CompanionClient.h"
#include "remote/OnlineBibleClient.h"

#include "Dialogs.h"
#include "Shortcuts.h"
#include "ThemeBrowser.h"
#include "Style.h"
#include "core/I18n.h"
#include "core/StageTimer.h"
#include "core/Store.h"
#include "core/Themes.h"
#include "output/ScreenManager.h"
#include "remote/RemoteServer.h"
#include "render/MediaLayer.h"
#include "render/SlideRenderer.h"
#include "render/ThumbCache.h"
#include "core/FontLibrary.h"
#include "core/ProPresenter.h"
#include "render/SlideView.h"

#include <QAbstractSpinBox>
#include <QApplication>
#include <QCloseEvent>
#include <QCheckBox>
#include <QColorDialog>
#include <QHash>
#include <QInputDialog>
#include <QRegularExpression>
#include <QComboBox>
#include <QDateTime>
#include <QDrag>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QSlider>
#include <QDesktopServices>
#include <QUrl>
#include <QDir>
#include <QSplitter>
#include <QStackedWidget>
#include <QSvgRenderer>
#include <QTextEdit>
#include <QToolButton>
#include <QVBoxLayout>

using I18n::t;

// =====================================================================================
// PList
// =====================================================================================
PList::PList(QWidget *parent) : QListWidget(parent) {
    setDragEnabled(true);
    setAcceptDrops(true);
    viewport()->setAcceptDrops(true);
    setDropIndicatorShown(true);
    setDragDropMode(QAbstractItemView::DragDrop);
    setDefaultDropAction(Qt::MoveAction);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setUniformItemSizes(true);
}

QStringList PList::mimeTypes() const { return {"application/x-pillar-row", "application/x-pillar-libitem", kMediaMime, "text/uri-list"}; }

QMimeData *PList::mimeData(const QList<QListWidgetItem *> &items) const {
    if (items.isEmpty()) return nullptr;
    if (dragData) return dragData(items.first());
    if (!onMove) return nullptr;
    auto *m = new QMimeData;
    m->setData("application/x-pillar-row", QByteArray::number(row(items.first())));
    return m;
}

void PList::startDrag(Qt::DropActions supported) {
    QListWidgetItem *it = currentItem();
    if (!it) return;
    QMimeData *m = mimeData({it});
    if (!m) return;
    dragRow_ = row(it);
    auto *d = new QDrag(this);
    d->setMimeData(m);
    d->exec(supported, Qt::MoveAction);
    dragRow_ = -1;
}

void PList::dragEnterEvent(QDragEnterEvent *e) {
    if ((e->mimeData()->hasFormat("application/x-pillar-row") && e->source() == this && onMove) || (canDrop && canDrop(e->mimeData(), -1)) ||
        (canDrop && e->mimeData()->hasFormat("application/x-pillar-libitem")) || (canDrop && e->mimeData()->hasUrls()))
        e->acceptProposedAction();
    else e->ignore();
}

void PList::dragMoveEvent(QDragMoveEvent *e) {
    QListWidgetItem *it = itemAt(e->position().toPoint());
    const int r = it ? row(it) : -1;
    if (e->mimeData()->hasFormat("application/x-pillar-row") && e->source() == this && onMove) {
        QListWidget::dragMoveEvent(e);
        e->acceptProposedAction();
        return;
    }
    if (canDrop && canDrop(e->mimeData(), r)) {
        e->acceptProposedAction();
        setCurrentRow(r);
    } else e->ignore();
}

void PList::dropEvent(QDropEvent *e) {
    QListWidgetItem *it = itemAt(e->position().toPoint());
    int r = it ? row(it) : -1;
    bool after = it && e->position().y() > visualItemRect(it).center().y();
    if (e->mimeData()->hasFormat("application/x-pillar-row") && e->source() == this && onMove) {
        int from = e->mimeData()->data("application/x-pillar-row").toInt();
        int to = r < 0 ? count() : r + (after ? 1 : 0);
        e->setDropAction(Qt::CopyAction);   // we move the data ourselves
        e->accept();
        QTimer::singleShot(0, this, [this, from, to] { onMove(from, to); });
        return;
    }
    if (onDrop && canDrop && canDrop(e->mimeData(), r)) {
        e->setDropAction(Qt::CopyAction);
        e->accept();
        // copy the data: the drag object goes away once we return
        auto *copy = new QMimeData;
        for (const QString &f : e->mimeData()->formats()) copy->setData(f, e->mimeData()->data(f));
        copy->setUrls(e->mimeData()->urls());
        QTimer::singleShot(0, this, [this, copy, r, after] { onDrop(copy, r, after); delete copy; });
        return;
    }
    e->ignore();
}

void PList::keyPressEvent(QKeyEvent *e) {
    if (e->key() == Qt::Key_Delete && onDelete) { onDelete(); return; }
    if (e->key() == Qt::Key_F2 && currentItem() && (currentItem()->flags() & Qt::ItemIsEditable)) { editItem(currentItem()); return; }
    e->ignore();   // arrows etc. drive the slides, as in the original
}

// =====================================================================================
// helpers
// =====================================================================================
namespace {

QIcon glyphIcon(const QString &glyph, const QColor &c = QColor("#e8eaee"), int px = 22) {
    QPixmap pm(px * 2, px * 2);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::TextAntialiasing);
    QFont f;
    f.setFamilies({"Segoe UI Symbol", "Segoe UI Emoji", "Noto Sans Symbols2", "Noto Color Emoji", "DejaVu Sans"});
    f.setPixelSize(int(px * 1.45));
    f.setBold(true);
    p.setFont(f);
    p.setPen(c);
    p.drawText(pm.rect(), Qt::AlignCenter, glyph);
    pm.setDevicePixelRatio(2);
    return QIcon(pm);
}

QToolButton *toolButton(const QString &glyph, const QString &label, const QString &tip, QWidget *parent) {
    auto *b = new QToolButton(parent);
    b->setIcon(glyphIcon(glyph));
    b->setIconSize(QSize(22, 22));
    b->setText(label);
    b->setToolTip(tip);
    b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    b->setCursor(Qt::PointingHandCursor);
    b->setMinimumWidth(58);
    return b;
}

void setOn(QWidget *w, bool on) {
    if (!w) return;
    if (w->property("on").toBool() == on) return;
    w->setProperty("on", on);
    w->style()->unpolish(w);
    w->style()->polish(w);
}

const QHash<QString, QString> &typeIcon() {
    static const QHash<QString, QString> m = {{"bible", QString::fromUtf8("📖")}, {"song", QString::fromUtf8("♪")}, {"text", "T"},
                                              {"media", QString::fromUtf8("🖼")}, {"pres", QString::fromUtf8("▭")}};
    return m;
}

bool isTyping(QWidget *w) {
    if (!w) return false;
    if (qobject_cast<QLineEdit *>(w) || qobject_cast<QPlainTextEdit *>(w) || qobject_cast<QTextEdit *>(w) || qobject_cast<QAbstractSpinBox *>(w))
        return true;
    if (auto *c = qobject_cast<QComboBox *>(w)) return c->isEditable();
    return false;
}

}  // namespace

// =====================================================================================
// construction
// =====================================================================================
ControlWindow::ControlWindow(MediaEngine *engine, ScreenManager *screens, RemoteServer *remote)
    : QMainWindow(nullptr), engine_(engine), screens_(screens), remote_(remote) {
    setWindowTitle("Pillar");
    setWindowIcon(QIcon(":/pillar/icon.png"));
    setAcceptDrops(true);
    I18n::setLang(pj::str(S(), "lang", "en"));

    // which playlist is open: the last one, else today's, else the first
    Json &pls = pj::arr(st(), "playlists");
    if (pls.empty()) pls.push_back({{"id", uid()}, {"name", ss(todayString())}, {"items", Json::array()}});
    QString want = pj::str(st(), "currentPlaylist");
    for (const auto &p : pls) if (pj::str(p, "id") == want) plId_ = want;
    if (plId_.isEmpty()) for (const auto &p : pls) if (pj::str(p, "name") == todayString()) plId_ = pj::str(p, "id");
    if (plId_.isEmpty()) plId_ = pj::str(pls[0], "id");
    const Json &media = pj::arr(st(), "media");
    if (!media.empty()) folderId_ = pj::str(media[0], "id");

    screens_->setControlWindow(this);
    audioRouter_ = new AudioRouter(engine_, this);
    qlc_ = new QlcClient(this);
    companion_ = new CompanionClient(this);
    connect(companion_, &CompanionClient::failed, this, [this](const QString &why) {
        const qint64 now = nowMs();   // one toast for a burst of failures (a macro with several Companion actions)
        if (now - companionToastAt_ < 3000) return;
        companionToastAt_ = now;
        toast(why);
    });
    // Online translations: the KJV gives them their books, chapters and verse numbers
    online_ = new OnlineBibleClient(this);
    online_->setModel(bibleLib_.load("KJV"));
    bibleLib_.onlineList = [this] { return online_->list(); };
    bibleLib_.onlineLoad = [this](const QString &id) { return online_->bible(id); };
    connect(online_, &OnlineBibleClient::loaded, this, &ControlWindow::onlineLoaded);
    connect(online_, &OnlineBibleClient::failed, this, [this](const QString &, const QString &why) {
        if (refHint_ && bibleLoading_) refHint_->setText(why.toHtmlEscaped());
        bibleLoading_ = false;
        const qint64 now = nowMs();
        if (now - onlineToastAt_ < 3000) return;
        onlineToastAt_ = now;
        Style::toast(this, why);
    });
    buildUi();
    buildMenus();

    // Fonts installed while Pillar runs, put in Pillar's fonts folder, or installed only for this user:
    // once found, draw the slides again (a slide that names one was drawn in a stand-in font)
    connect(&FontLibrary::instance(), &FontLibrary::fontsAdded, this, [this](const QStringList &fams, bool firstScan) {
        ThumbCache::instance().clear();
        rebuildCur();
        if (!liveKey_.isEmpty() && cur_.on && liveKey_ == cur_.key) {
            noSlideMacro_ = true;
            goLive(liveIdx_);
            noSlideMacro_ = false;
        }
        if (!firstScan) Style::toast(this, t("New fonts: %1").arg(fams.join(", ")));
    });
    FontLibrary::instance().start();

    connect(screens_, &ScreenManager::groupChanged, this, [this](const QString &kind, bool on) {
        // remembered, so the screens that were showing come back on when Pillar starts again
        const char *key = kind == "stage" ? "stageOn" : "audienceOn";
        if (!restoringScreens_ && pj::boolean(S(), key) != on) {
            S()[key] = on;
            saveSoon();
        }
        if (kind == "stage") {
            const bool was = stageOpen_;
            stageOpen_ = on;
            renderStageScreens();
            if (on && !was) QTimer::singleShot(300, this, &ControlWindow::sendStage);
        } else {
            outputOpen_ = on;
            setOn(btnOutput_, on);
            btnOutput_->setText(on ? t("Live") : t("Show"));
        }
        paintScreenToggles();
    });
    connect(screens_, &ScreenManager::nav, this, &ControlWindow::nav);
    connect(screens_, &ScreenManager::displaysChanged, this, [this] { pushSettings(); });

    rebuildTimer_.setSingleShot(true);
    rebuildTimer_.setInterval(250);
    connect(&rebuildTimer_, &QTimer::timeout, this, [this] { if (cur_.on) rebuildCur(); else renderSlides(); });
    jumpTimer_.setSingleShot(true);
    jumpTimer_.setInterval(800);
    connect(&jumpTimer_, &QTimer::timeout, this, [this] {
        int n = jump_.toInt();
        jump_.clear();
        if (n >= 1 && n <= int(slides_.size())) goLive(n - 1);
    });
    clockTimer_.setInterval(1000);
    connect(&clockTimer_, &QTimer::timeout, this, &ControlWindow::updateClock);
    clockTimer_.start();
    updateClock();

    // settings into every view
    screens_->setSettings(S());
    engine_->setBackground(pj::at(S(), "background"));
    preview_->setSettings(previewSettings());
    grid_->setSettings(previewSettings());
    verses_->setSettings(previewSettings());

    fillBibleSelect();
    QString bid = pj::str(S(), "defaultBible", "KJV");
    bool have = false;
    for (auto &b : bibleLib_.list()) if (b.id == bid) have = true;
    loadBible(have ? bid : "KJV");
    renderLibraries();
    renderPlaylists();
    renderItems();
    renderSlides();
    renderFolders();
    setDrawer("media");
    renderClearGroups();
    renderStageScreens();
    renderTimers();
    renderMacros();
    screens_->apply();
    // the audience and stage screens that were on when Pillar closed (only to a display, never covering the controls)
    if (!qEnvironmentVariableIsSet("PILLAR_SELFTEST_DIR")) {
        restoringScreens_ = true;
        auto onDisplays = [this](const char *g) {   // every screen of the group has a display of its own
            QString ctl;
            for (const DisplayInfo &d : screens_->displays()) if (d.control) ctl = d.key;
            const auto tg = screens_->targets();
            const Json cfg = screensCfg();
            if (pj::at(cfg, g).empty()) return false;
            for (const auto &sc : pj::at(cfg, g)) {
                const QString k = tg.value(pj::str(sc, "id"));
                if (k.isEmpty() || k == "window" || k == ctl) return false;
            }
            return true;
        };
        if (pj::boolean(S(), "audienceOn") && onDisplays("audience")) setGroup("audience", true);
        if (pj::boolean(S(), "stageOn") && onDisplays("stage")) setGroup("stage", true);
        restoringScreens_ = false;
    }
    sendStage();
    wireRemote();
    // updates: one found before (and skipped) shows its button at once; then a look at GitHub a few
    // seconds after starting, and twice a day while Pillar stays open
    if (!qEnvironmentVariableIsSet("PILLAR_SELFTEST_DIR")) restorePendingUpdate();
    if (!qEnvironmentVariableIsSet("PILLAR_SELFTEST_DIR") && pj::boolean(pj::at(S(), "updates"), "auto", true)) {
        QTimer::singleShot(3000, this, [this] { checkForUpdates(false); });
        updateTimer_.setInterval(12 * 3600 * 1000);
        connect(&updateTimer_, &QTimer::timeout, this, [this] {
            if (pj::boolean(pj::at(S(), "updates"), "auto", true)) checkForUpdates(false);
        });
        updateTimer_.start();
    }
    setPreviewScreen(pj::str(S(), "previewScreen") == "stage" ? "stage" : "audience");
    qApp->installEventFilter(this);

    // window size from last time
    const Json &geo = pj::at(S(), "window");
    if (geo.is_object() && pj::num(geo, "w") > 400) {
        resize(int(pj::num(geo, "w")), int(pj::num(geo, "h")));
        move(int(pj::num(geo, "x")), int(pj::num(geo, "y")));
        if (pj::boolean(geo, "max")) setWindowState(Qt::WindowMaximized);
    } else {
        QRect a = QGuiApplication::primaryScreen()->availableGeometry();
        resize(std::min(1500, a.width() - 40), std::min(920, a.height() - 40));
    }
}

ControlWindow::~ControlWindow() { qApp->removeEventFilter(this); }

void ControlWindow::updateClock() {
    if (!clockLabel_) return;
    const QDateTime now = QDateTime::currentDateTime();
    QLocale loc(I18n::lang() == "ko" ? QLocale::Korean : I18n::lang() == "ja" ? QLocale::Japanese : QLocale::English);
    clockLabel_->setText(loc.toString(now, "ddd") + "  " + StageTimer::clock(now, false, I18n::lang()));
}

Json &ControlWindow::S() { return store().settings(); }
Json &ControlWindow::st() { return store().data; }

Json ControlWindow::previewSettings() const {
    Json s = screens_->settingsFor(QString());
    s["transition"] = pj::at(store().settings(), "transition");
    return s;
}

void ControlWindow::saveSoon() { store().saveSoon(); }

void ControlWindow::pushSettings() {
    screens_->setSettings(S());
    engine_->setBackground(pj::at(S(), "background"));
    audioRouter_->setSettings(pj::at(S(), "audio"));
    qlc_->setSettings(pj::at(S(), "qlc"));
    companion_->setSettings(pj::at(S(), "companion"));
    Json ps = previewSettings();
    preview_->setSettings(ps);
    grid_->setSettings(ps);
    verses_->setSettings(ps);
    saveSoon();
    rebuildTimer_.start();
}

void ControlWindow::toast(const QString &english) { Style::toast(this, t(english)); }
bool ControlWindow::ask(const QString &english) { return Dialogs::ask(this, english); }

void ControlWindow::closeEvent(QCloseEvent *e) {
    Json geo = {{"x", normalGeometry().x()}, {"y", normalGeometry().y()}, {"w", normalGeometry().width()}, {"h", normalGeometry().height()},
                {"max", isMaximized()}};
    S()["window"] = geo;
    if (mainSplit_) {
        Json L = pj::obj(S(), "layout");
        auto sz = mainSplit_->sizes();
        if (sz.size() == 3) { L["lw"] = sz[0]; L["rw"] = sz[2]; }
        S()["layout"] = L;
    }
    store().saveNow();
    e->accept();
    qApp->quit();
}

// =====================================================================================
// layout of the window
// =====================================================================================
void ControlWindow::buildUi() {
    auto *central = new QWidget(this);
    auto *v = new QVBoxLayout(central);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    v->addWidget(buildHeader());
    mainSplit_ = new QSplitter(Qt::Horizontal, central);
    mainSplit_->setHandleWidth(4);
    mainSplit_->setChildrenCollapsible(false);
    mainSplit_->addWidget(buildLeft());
    mainSplit_->addWidget(buildCenter());
    mainSplit_->addWidget(buildRight());
    mainSplit_->setStretchFactor(0, 0);
    mainSplit_->setStretchFactor(1, 1);
    mainSplit_->setStretchFactor(2, 0);
    const Json &L = pj::at(S(), "layout");
    int lw = std::clamp(int(pj::num(L, "lw", 260)), 180, 560), rw = std::clamp(int(pj::num(L, "rw", 400)), 300, 760);
    mainSplit_->setSizes({lw, 800, rw});
    v->addWidget(mainSplit_, 1);
    setCentralWidget(central);
}

QWidget *ControlWindow::buildHeader() {
    auto *h = new QFrame(this);
    h->setObjectName("header");
    auto *l = new QHBoxLayout(h);
    l->setContentsMargins(12, 4, 12, 4);
    l->setSpacing(4);
    // brand
    auto *mark = new QLabel(h);
    QSvgRenderer svg(QString(":/pillar/mark.svg"));
    QPixmap pm(64, 64);
    pm.fill(Qt::transparent);
    { QPainter p(&pm); svg.render(&p); }
    pm.setDevicePixelRatio(2);
    mark->setPixmap(pm);
    auto *word = new QLabel("PILLAR", h);
    word->setStyleSheet("color:#fff; font-weight:800; font-size:13pt; letter-spacing:4px; margin-left:6px; margin-right:18px;");
    l->addWidget(mark);
    l->addWidget(word);
    auto sep = [&] {
        auto *s = new QFrame(h);
        s->setFixedSize(1, 36);
        s->setStyleSheet("background:rgba(255,255,255,0.18);");
        l->addWidget(s);
    };
    auto *bSearch = toolButton(QString::fromUtf8("🔍"), t("Search"), t("Search songs and presentations (Ctrl+K)"), h);
    connect(bSearch, &QToolButton::clicked, this, &ControlWindow::openLibSearch);
    auto *bText = toolButton("Aa", t("Text"), t("Text style for the open item"), h);
    connect(bText, &QToolButton::clicked, this, [this] { openThemeEditor(cur_.on ? "item" : "default", QString(), Json(), true); });
    l->addWidget(bSearch);
    l->addWidget(bText);
    sep();
    btnTheme_ = toolButton(QString::fromUtf8("◧"), t("Theme"), t("Default theme for all slides"), h);
    connect(btnTheme_, &QToolButton::clicked, this, [this] { toggleThemeBrowser(); });
    l->addWidget(btnTheme_);
    sep();
    btnOutput_ = toolButton(QString::fromUtf8("▶"), t("Show"), t("Projector output on/off (F5)"), h);
    btnOutput_->setObjectName("showButton");
    connect(btnOutput_, &QToolButton::clicked, this, [this] { setGroup("audience", !outputOpen_); });
    auto *bEdit = toolButton(QString::fromUtf8("✎"), t("Edit"), t("Advanced Edit: words, font, size and media of each slide (Ctrl+E)"), h);
    connect(bEdit, &QToolButton::clicked, this, [this] {
        if (cur_.on && !slides_.empty() && curItem() && themeSource(*curItem())) openAdvancedEdit();
        else openThemeEditor(cur_.on ? "item" : "default");
    });
    l->addWidget(btnOutput_);
    l->addWidget(bEdit);
    sep();
    auto *bReflow = toolButton(QString::fromUtf8("¶"), t("Reflow"), t("Reflow: edit all the words of the open song or presentation"), h);
    connect(bReflow, &QToolButton::clicked, this, &ControlWindow::editCurrent);
    l->addWidget(bReflow);
    sep();
    btnBible_ = toolButton(QString::fromUtf8("📖"), t("Bible"), t("Bible (Ctrl+F)"), h);
    connect(btnBible_, &QToolButton::clicked, this, [this] { showBible(biblePanel_->isHidden()); });
    l->addWidget(btnBible_);
    sep();
    btnRemote_ = toolButton(QString::fromUtf8("📱"), t("Remote"), t("Pillar Remote: control Pillar from a phone"), h);
    connect(btnRemote_, &QToolButton::clicked, this, &ControlWindow::openRemote);
    l->addWidget(btnRemote_);
    sep();
    auto *bMore = toolButton(QString::fromUtf8("⋯"), t("More"), t("More"), h);
    connect(bMore, &QToolButton::clicked, this, [this, bMore] {
        QMenu m(this);
        m.addAction(t("Media bin"), this, [this] { setDrawer("media"); });
        m.addAction(t("Song library"), this, [this] { setDrawer("songs"); songSearch_->setFocus(); });
        m.addSeparator();
        QAction *a = m.addAction(t("Stage display"), this, [this] { setGroup("stage", !stageOpen_); });
        a->setCheckable(true);
        a->setChecked(stageOpen_);
        m.addAction(t("Screen configuration…"), this, &ControlWindow::openScreens);
        m.addAction(t("NDI, Spout and Blackmagic outputs…"), this, &ControlWindow::openVideoOutputs);
        m.addAction(t("Audio and Dante…"), this, &ControlWindow::openAudio);
        m.addAction(t("Lighting (QLC+)…"), this, &ControlWindow::openLighting);
        m.addAction(t("Companion and Stream Deck…"), this, &ControlWindow::openCompanion);
        m.addAction(t("Stage layouts…"), this, &ControlWindow::openStageLayouts);
        m.addAction(t("Settings…"), this, &ControlWindow::openSettings);
        m.addAction(t("Reset panel sizes"), this, [this] {
            S()["layout"] = Json::object();
            mainSplit_->setSizes({260, 800, 400});
            saveSoon();
        });
        m.addSeparator();
        static const char *const langs[][2] = {{"en", "English"}, {"ko", "한국어"}, {"ja", "日本語"}};
        for (const auto &lg : langs) {
            const QString code = QString::fromLatin1(lg[0]);
            QAction *la = m.addAction(QString::fromUtf8(lg[1]), this, [this, code] { setLanguage(code); });
            la->setCheckable(true);
            la->setChecked(I18n::lang() == code);
        }
        m.exec(bMore->mapToGlobal(QPoint(0, bMore->height())));
    });
    l->addWidget(bMore);
    l->addStretch(1);
    updateBtn_ = new QPushButton(h);
    updateBtn_->setObjectName("updateButton");
    updateBtn_->setCursor(Qt::PointingHandCursor);
    updateBtn_->setStyleSheet("QPushButton{background:#f5b800; color:#14181f; font-weight:700; border:none; border-radius:13px; padding:4px 14px;}"
                              "QPushButton:hover{background:#ffd24a;}");
    updateBtn_->hide();
    connect(updateBtn_, &QPushButton::clicked, this, &ControlWindow::openUpdate);
    l->addWidget(updateBtn_);
    l->addSpacing(14);
    clockLabel_ = new QLabel(h);
    clockLabel_->setStyleSheet("color:#c3c7ce; font-weight:600;");
    l->addWidget(clockLabel_);
    return h;
}

QWidget *ControlWindow::buildCenter() {
    auto *w = new QWidget(this);
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    // title bar
    auto *bar = new QWidget(w);
    bar->setStyleSheet("background:#1b1e23;");
    auto *bl = new QHBoxLayout(bar);
    bl->setContentsMargins(12, 6, 8, 6);
    itemTitle_ = new QLabel(t("Open a playlist item, a Bible passage or a song"), bar);
    itemTitle_->setStyleSheet("font-weight:700; font-size:11pt;");
    btnAddPlaylist_ = Style::button(QString::fromUtf8("＋ ") + t("Add to playlist"), QString(), bar);
    connect(btnAddPlaylist_, &QPushButton::clicked, this, &ControlWindow::addCurToPlaylist);
    bl->addWidget(itemTitle_, 1);
    bl->addWidget(btnAddPlaylist_);
    v->addWidget(bar);

    centerSplit_ = new QSplitter(Qt::Vertical, w);
    centerSplit_->setChildrenCollapsible(false);
    centerSplit_->setHandleWidth(4);
    biblePanel_ = buildBiblePanel();
    biblePanel_->hide();
    centerSplit_->addWidget(biblePanel_);

    auto *slidesBox = new QWidget(centerSplit_);
    auto *sv = new QVBoxLayout(slidesBox);
    sv->setContentsMargins(0, 0, 0, 0);
    sv->setSpacing(0);
    grid_ = new SlideGrid(slidesBox);
    grid_->setThumbWidth(int(pj::num(S(), "thumbSize", 230)));
    connect(grid_, &SlideGrid::cardClicked, this, [this](int s, int i, Qt::KeyboardModifiers) {
        if (contShowing() && s != itemIdx_) openItem(s);
        goLive(i);
    });
    connect(grid_, &SlideGrid::cardContextMenu, this, &ControlWindow::slideMenu);
    connect(grid_, &SlideGrid::headerClicked, this, [this](int s) { openItem(s); });
    connect(grid_, &SlideGrid::topSectionChanged, this, &ControlWindow::topSectionChanged);
    connect(grid_, &SlideGrid::mediaDropped, this, &ControlWindow::mediaDropped);
    connect(grid_, &SlideGrid::filesDropped, this, [this](const QStringList &p) { for (auto &f : p) openFile(f); });
    connect(grid_, &SlideGrid::deletePressed, this, [this] {
        if (!cur_.on || !slideSource().obj) return;
        int i = liveKey_ == cur_.key ? liveIdx_ : -1;
        if (i >= 0) slideCtxAction("del", i);
    });
    sv->addWidget(grid_, 1);
    auto *zoom = new QWidget(slidesBox);
    zoom->setStyleSheet("background:#1b1e23;");
    auto *zl = new QHBoxLayout(zoom);
    zl->setContentsMargins(10, 3, 10, 3);
    slideHint_ = new QLabel(zoom);
    slideHint_->setProperty("hint", true);
    btnContinuous_ = Style::button(QString::fromUtf8("☰ ") + t("Continuous"), t("Show every song and item in the playlist in one scrolling list"), zoom);
    btnContinuous_->setCheckable(true);
    btnContinuous_->setChecked(continuousOn());
    connect(btnContinuous_, &QPushButton::toggled, this, [this](bool on) {
        S()["continuous"] = on;
        saveSoon();
        renderSlides();
    });
    auto *sizeLbl = new QLabel(t("Size"), zoom);
    sizeLbl->setProperty("hint", true);
    slideZoom_ = new QSlider(Qt::Horizontal, zoom);
    slideZoom_->setRange(150, 420);
    slideZoom_->setValue(grid_->thumbWidth());
    slideZoom_->setFixedWidth(140);
    connect(slideZoom_, &QSlider::valueChanged, this, [this](int v) {
        grid_->setThumbWidth(v);
        S()["thumbSize"] = v;
        saveSoon();
    });
    zl->addWidget(slideHint_);
    zl->addStretch(1);
    zl->addWidget(btnContinuous_);
    zl->addSpacing(10);
    zl->addWidget(sizeLbl);
    zl->addWidget(slideZoom_);
    sv->addWidget(zoom);
    centerSplit_->addWidget(slidesBox);
    centerSplit_->addWidget(buildDrawer());
    centerSplit_->setStretchFactor(0, 0);
    centerSplit_->setStretchFactor(1, 1);
    centerSplit_->setStretchFactor(2, 0);
    centerSplit_->setSizes({320, 500, 230});
    v->addWidget(centerSplit_, 1);
    return w;
}

void ControlWindow::buildMenus() {
    menuBar()->clear();
    QMenu *file = menuBar()->addMenu(t("&File"));
    file->addAction(t("New Playlist"), QKeySequence("Ctrl+N"), this, &ControlWindow::newPlaylist);
    file->addAction(t("Open Playlist…"), QKeySequence("Ctrl+O"), this, &ControlWindow::openPlaylistDialog);
    file->addAction(t("Save Playlist As…"), QKeySequence("Ctrl+S"), this, &ControlWindow::savePlaylistFile);
    file->addSeparator();
    file->addAction(t("New Song"), this, [this] { newSong(); });
    file->addAction(t("New Presentation"), this, [this] { editPres(QString(), view_ == "playlist"); });
    file->addAction(t("Import songs (ChordPro or text)…"), this, &ControlWindow::importSongs);
    file->addAction(t("Import from ProPresenter…"), this, &ControlWindow::importProPresenter);
    file->addSeparator();
    file->addAction(t("Export songs, presentations and themes…"), this, [this] {
        Pack::Selection pre;   // the open song or presentation, ticked to start with
        if (cur_.on && curItem()) {
            if (cur_.kind == "song") pre.songs << pj::str(*curItem(), "songId");
            if (pj::str(*curItem(), "type") == "pres") pre.presentations << pj::str(*curItem(), "presId");
        }
        exportPack(pre);
    });
    file->addAction(t("Import a Pillar file (.pillarpack)…"), this, [this] { importPack(); });
#ifdef Q_OS_WIN
    file->addSeparator();
    file->addAction(t("Create desktop and Start menu shortcuts"), this, [this] { pillarCreateShortcuts(this); });
#endif
    file->addSeparator();
    file->addAction(t("Screen Configuration…"), this, &ControlWindow::openScreens);
    file->addAction(t("NDI, Spout and Blackmagic outputs…"), this, &ControlWindow::openVideoOutputs);
    file->addAction(t("Audio and Dante…"), this, &ControlWindow::openAudio);
    file->addAction(t("Lighting (QLC+)…"), this, &ControlWindow::openLighting);
    file->addAction(t("Companion and Stream Deck…"), this, &ControlWindow::openCompanion);
    file->addAction(t("Settings…"), QKeySequence("Ctrl+,"), this, &ControlWindow::openSettings);
    langMenu_ = file->addMenu(t("Language"));
    for (auto [code, name] : {std::pair{"en", "English"}, std::pair{"ko", "한국어 (Korean)"}, std::pair{"ja", "日本語 (Japanese)"}}) {
        QAction *a = langMenu_->addAction(QString::fromUtf8(name), this, [this, c = QString(code)] { setLanguage(c); });
        a->setCheckable(true);
        a->setChecked(I18n::lang() == code);
    }
    file->addSeparator();
    file->addAction(t("Exit"), this, &QWidget::close);
    QMenu *view = menuBar()->addMenu(t("&View"));
    view->addAction(t("Audience screens on/off") + "\tF5", this, [this] { setGroup("audience", !outputOpen_); });
    view->addAction(t("Stage screens on/off"), this, [this] { setGroup("stage", !stageOpen_); });
    view->addSeparator();
    view->addAction(t("Bible") + "\tCtrl+F", this, [this] { showBible(biblePanel_->isHidden()); });
    view->addAction(t("Advanced Edit…"), QKeySequence("Ctrl+E"), this, [this] { openAdvancedEdit(); });
    view->addAction(Style::amp(t(QString::fromUtf8("Shape & Text…"))), this, [this] { openThemeEditor(); });
    view->addAction(t("Stage layouts…"), this, &ControlWindow::openStageLayouts);
    view->addSeparator();
    view->addAction(t("Full screen"), QKeySequence("F11"), this, [this] { isFullScreen() ? showNormal() : showFullScreen(); });
    QMenu *help = menuBar()->addMenu(t("&Help"));
    help->addAction(t(QString::fromUtf8("Check for updates…")), this, [this] { checkForUpdates(true); });
    help->addSeparator();
    help->addAction(t("About Pillar"), this, [this] {
        QMessageBox box(this);
        box.setWindowTitle("Pillar");
        box.setIconPixmap(QPixmap(":/pillar/icon.png").scaled(64, 64, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        box.setText("<b>Pillar " + QCoreApplication::applicationVersion() + "</b>");
        box.setInformativeText(t("Worship presentation for churches: songs, Bible passages, media, stage display and phone remote.") + "\n\n" +
                               t("Pillar is free software under the MIT licence. It uses Qt (LGPL-3.0) and FFmpeg (LGPL-2.1)."));
        QPushButton *lic = box.addButton(t("Licences"), QMessageBox::ActionRole);
        box.addButton(QMessageBox::Ok);
        box.exec();
        if (box.clickedButton() == lic) {
            // Installed copies keep them in "licenses" next to Pillar.exe
            const QString dir = QDir(QCoreApplication::applicationDirPath()).filePath("licenses");
            if (QDir(dir).exists()) QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
            else QDesktopServices::openUrl(QUrl("https://github.com/jaredmatthewsmall-alt/pillar/tree/main/packaging/licenses"));
        }
    });
}

void ControlWindow::setLanguage(const QString &l) {
    S()["lang"] = ss(l);
    saveSoon();
    I18n::setLang(l);
    screens_->setSettings(S());
    retranslate();
    toast(l == "ko" ? QString::fromUtf8("언어: 한국어") : l == "ja" ? QString::fromUtf8("言語: 日本語") : QString("Language: English"));
}

void ControlWindow::retranslate() {
    // Rebuild the whole window in the new language, keeping what's open
    QList<int> sizes = mainSplit_->sizes(), csizes = centerSplit_->sizes();
    const bool bibleOpen = !biblePanel_->isHidden();
    QWidget *old = centralWidget();
    old->hide();
    old->deleteLater();
    preview_ = nullptr;
    buildUi();
    buildMenus();
    mainSplit_->setSizes(sizes);
    Json ps = previewSettings();
    preview_->setSettings(ps);
    grid_->setSettings(ps);
    verses_->setSettings(ps);
    fillBibleSelect();
    if (bible_) bibleSelect_->setCurrentIndex(std::max(0, bibleSelect_->findData(bible_->id)));
    paintVerseBtn();
    showChapter(bv_.book, bv_.chapter, bv_.sel, bv_.only);
    renderLibraries();
    renderPlaylists();
    renderItems();
    renderSlides();
    renderFolders();
    setDrawer(drawer_);
    renderClearGroups();
    renderStageScreens();
    renderTimers();
    renderMacros();
    showBible(bibleOpen);
    centerSplit_->setSizes(csizes);
    setOn(btnOutput_, outputOpen_);
    btnOutput_->setText(outputOpen_ ? t("Live") : t("Show"));
    Json p = lastPayload_.is_object() ? lastPayload_ : Json{{"text", ""}};
    p["black"] = black_;
    p["hideText"] = hidden_;
    preview_->showPayload(p);
    setPreviewScreen(pj::str(S(), "previewScreen") == "stage" ? "stage" : "audience");
    updateClock();
    applyRemote();
}

// =====================================================================================
// keyboard
// =====================================================================================
bool ControlWindow::eventFilter(QObject *o, QEvent *e) {
    if (e->type() == QEvent::Resize && searchResults_ && o == searchResults_->viewport()) {
        fitSearchRows();
        return false;
    }
    if (e->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(e)->key() == Qt::Key_Escape) {
        if (o == libSearch_) {
            libSearch_->clear();
            view_ = "playlist";
            renderLibraries();
            renderPlaylists();
            renderItems();
            return true;
        }
        if (o == bibleSearch_) {
            if (bibleSearch_->text().isEmpty()) showBible(false);
            else { bibleSearch_->clear(); handleBibleQuery(false); }
            return true;
        }
        if (o == bibleWords_) {
            bibleWords_->clear();
            bibleStack_->setCurrentIndex(0);
            return true;
        }
    }
    if (e->type() == QEvent::KeyPress && o == stageMsgEdit_) {
        auto *k = static_cast<QKeyEvent *>(e);
        if ((k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) && !(k->modifiers() & Qt::ShiftModifier)) {
            showMessage(stageMsgEdit_->toPlainText().trimmed(), stageFlash_->isChecked());
            return true;
        }
    }
    if (e->type() == QEvent::KeyPress) {
        auto *w = qobject_cast<QWidget *>(o);
        if (w && w->window() == this && QApplication::activeModalWidget() == nullptr && QApplication::activePopupWidget() == nullptr) {
            if (handleKey(static_cast<QKeyEvent *>(e))) return true;
        }
    }
    return QMainWindow::eventFilter(o, e);
}

bool ControlWindow::handleKey(QKeyEvent *e) {
    QWidget *focus = QApplication::focusWidget();
    const bool typing = isTyping(focus);
    const int k = e->key();
    const bool ctrl = e->modifiers() & Qt::ControlModifier;
    if ((ctrl && k == Qt::Key_F) || (k == Qt::Key_Slash && !typing)) { showBible(true); return true; }
    if (ctrl && k == Qt::Key_K) { openLibSearch(); return true; }
    if (k == Qt::Key_F5) { setGroup("audience", !outputOpen_); return true; }
    if (typing || ctrl || (e->modifiers() & Qt::AltModifier)) return false;
    if (k == Qt::Key_F2 && cur_.on && slideSource().obj) { editSlide(liveKey_ == cur_.key ? liveIdx_ : 0, false); return true; }
    switch (k) {
    case Qt::Key_Right: case Qt::Key_Down: case Qt::Key_PageDown: case Qt::Key_Space: nav("next"); return true;
    case Qt::Key_Left: case Qt::Key_Up: case Qt::Key_PageUp: nav("prev"); return true;
    case Qt::Key_B: toggleBlack(); return true;
    case Qt::Key_C: toggleHide(); return true;
    case Qt::Key_M: setMedia(Json()); return true;
    case Qt::Key_L: case Qt::Key_F12: toggleLogo(); return true;
    case Qt::Key_Escape:
        if (themeBrowser_ && themeBrowser_->isVisible()) { themeBrowser_->close(); return true; }
        clearAll();
        return true;
    default: break;
    }
    if (k >= Qt::Key_0 && k <= Qt::Key_9 && cur_.on) {   // type a slide number to jump to it
        jump_ += QChar('0' + (k - Qt::Key_0));
        Style::toast(this, t("Go to slide") + " " + jump_ + QString::fromUtf8("…"));
        jumpTimer_.start();
        return true;
    }
    return false;
}

// =====================================================================================
// lookups
// =====================================================================================
Json *ControlWindow::playlist() {
    Json &pls = pj::arr(st(), "playlists");
    if (pls.empty()) pls.push_back({{"id", uid()}, {"name", ss(todayString())}, {"items", Json::array()}});
    for (auto &p : pls) if (pj::str(p, "id") == plId_) return &p;
    plId_ = pj::str(pls[0], "id");
    return &pls[0];
}

Json *ControlWindow::folder() {
    Json &m = pj::arr(st(), "media");
    for (auto &f : m) if (pj::str(f, "id") == folderId_) return &f;
    if (m.empty()) return nullptr;
    folderId_ = pj::str(m[0], "id");
    return &m[0];
}

Json *ControlWindow::findPres(const QString &id) { return store().presentation(ss(id)); }
Json *ControlWindow::findSong(const QString &id) { return store().song(ss(id)); }
Json *ControlWindow::findMediaFile(const QString &id, Json **fld) { return store().mediaFile(ss(id), fld); }

QString ControlWindow::libName(const QString &id) const {
    if (id == "songs") return t("Songs");
    for (const auto &l : pj::at(store().data, "libraries")) if (pj::str(l, "id") == id) return pj::str(l, "name");
    return QString();
}

std::vector<Slide> ControlWindow::slidesFor(const Json &it) {
    // An online passage that's open is fetched if it isn't here (it appears when it comes: onlineLoaded)
    if (pj::str(it, "type") == "bible" && cur_.on) {
        const QString id = pj::truthy(pj::at(it, "bibleId")) ? pj::str(it, "bibleId") : (bible_ ? bible_->id : QString());
        const Json *cur = curItem();
        if (online_->isOnline(id) && cur && (&it == cur || it == *cur))
            online_->ensure(id, pj::integer(it, "book"), pj::integer(it, "chapter", 1), pj::integer(it, "start"), pj::integer(it, "end"));
    }
    std::vector<Slide> out = Slides::forItem(it, [this](const QString &id) {
        if (bible_ && (id.isEmpty() || bible_->id == id)) return bible_;
        auto b = bibleLib_.load(id);
        return b ? b : bible_;
    });
    // A picture or video on a presentation slide can have its own size, colour and sound settings
    // (Advanced Edit), so the same file can look different on different slides
    if (const Json *src = themeSource(it)) {
        const Json &acts = pj::at(*src, "slideActions");
        if (acts.is_object())
            for (int i = 0; i < int(out.size()); ++i) {
                const Json &a = pj::at(acts, std::to_string(i).c_str());
                if (out[i].hasMedia() && pj::at(a, "mediaProps").is_object()) out[i].media["props"] = pj::at(a, "mediaProps");
                if (pj::at(a, "boxes").is_array() && !pj::at(a, "boxes").empty()) out[i].boxes = pj::at(a, "boxes");   // text boxes added on the slide
                if (pj::boolean(pj::at(a, "theme"), "canvas")) out[i].canvas = true;   // its own objects (Edit)
            }
    }
    return out;
}

QString ControlWindow::itemTitle(const Json &it) {
    const QString type = pj::str(it, "type");
    if (type == "song") {
        if (Json *s = findSong(pj::str(it, "songId"))) return pj::str(*s, "title");
        QString tt = pj::str(it, "title");
        return tt.isEmpty() ? t("Missing song") : tt;
    }
    if (type == "pres") {
        if (Json *p = findPres(pj::str(it, "presId"))) return pj::str(*p, "title");
        QString tt = pj::str(it, "title");
        return tt.isEmpty() ? t("Missing presentation") : tt;
    }
    return pj::str(it, "title");
}

Json *ControlWindow::curItem() {
    if (!cur_.on) return nullptr;
    if (!cur_.itemId.isEmpty()) {
        for (auto &pl : pj::arr(st(), "playlists")) {
            if (pj::str(pl, "id") != cur_.plId) continue;
            for (auto &it : pj::arr(pl, "items"))
                if (pj::str(it, "id") == cur_.itemId) return &it;
        }
    }
    return &cur_.adhoc;
}

// =====================================================================================
// live output
// =====================================================================================
void ControlWindow::sendLive(Json payload) {
    if (!payload.is_object()) payload = Json{{"text", ""}};
    lastPayload_ = payload;
    Json p = payload;
    p["black"] = black_;
    p["hideText"] = hidden_;
    screens_->setLive(p);
    preview_->showPayload(p);
    QString lbl = pj::str(payload, "label");
    liveLabel_->setText(lbl.isEmpty() && media_.is_object() ? pj::str(media_, "name") : lbl);
    setOn(btnBlack_, black_);
    setOn(btnClearText_, hidden_);
    markLive();
}

void ControlWindow::setMedia(const Json &m) {
    if (m.is_object()) {
        media_ = m;
        media_["stamp"] = nowMs();
    } else media_ = Json();
    engine_->setMedia(media_, int(pj::num(S(), "transition", 400)));
    setOn(btnClearMedia_, m.is_object());
    const bool logo = m.is_object() && pj::boolean(m, "logo");
    if (!logo && pj::str(S(), "logoKind") != "slide") logoOn_ = false;
    setOn(btnLogo_, logo || logoOn_);
    if (pj::str(lastPayload_, "label").isEmpty()) liveLabel_->setText(m.is_object() ? pj::str(m, "name") : QString());
    mediaBar_->setVisible(media_.is_object() && !logo);
    paintMediaBar();
    markLive();
}

void ControlWindow::triggerMedia(const Json &file, const Json &fld) {
    QString clear = pj::str(file, "clear");
    if (clear.isEmpty() && pj::truthy(pj::at(file, "id")))
        if (Json *f = findMediaFile(pj::str(file, "id"))) clear = pj::str(*f, "clear");
    runClear(clear, "media");
    const QString mode = pj::str(fld, "mode", "foreground");
    const bool fg = mode == "foreground";
    Json m = {{"id", pj::at(file, "id")}, {"path", pj::at(file, "path")}, {"type", pj::at(file, "type")}, {"name", pj::at(file, "name")},
              {"loop", fg ? pj::boolean(fld, "loop") : true}, {"mode", ss(mode)},
              {"props", pj::at(file, "props").is_object() ? pj::at(file, "props") : Json(nullptr)}};
    setMedia(m);
    if (fg) {
        liveKey_.clear();
        liveIdx_ = -1;
        hidden_ = false;
        sendLive({{"text", ""}, {"label", pj::at(file, "name")}});
    }
}

void ControlWindow::goLive(int i) {
    if (!cur_.on || i < 0 || i >= int(slides_.size())) return;
    Json *it = curItem();
    Slide &sl = slides_[i];
    liveKey_ = cur_.key;
    liveIdx_ = i;
    if (logoOn_) { logoOn_ = false; setOn(btnLogo_, false); }
    Json act = slideAction(*it, i);
    runClear(pj::str(act, "clear"), "slide");
    // the slide's macro (lights, Companion, timers, …) runs each time the slide is shown
    if (!noSlideMacro_ && !pj::str(act, "macro").isEmpty())
        if (const Json *m = pj::findById(pj::at(st(), "macros"), ss(pj::str(act, "macro")))) {
            const Json copy = *m;
            QTimer::singleShot(0, this, [this, copy] { runMacro(copy); });
        }
    // A picture or video that's already on screen keeps going (as in ProPresenter): coming back to its
    // slide doesn't start it again, unless it has finished or was cleared
    auto playing = [this](const Json &m) { return media_.is_object() && engine_->stillShowing(pj::str(m, "path")); };
    const Json &bg = pj::at(act, "media");
    if (bg.is_object() && !sl.hasMedia() && !playing(bg)) {
        Json m = bg;
        m["mode"] = "background";
        m["loop"] = true;
        setMedia(m);
    }
    if (sl.hasMedia() && !sl.text.isEmpty()) {   // presentation slide with words over a picture/video
        if (!playing(sl.media)) {
            Json m = sl.media;
            m["mode"] = "background";
            setMedia(m);
        }
    } else if (sl.hasMedia()) {
        const QString mode = pj::str(sl.media, "mode", "foreground");
        if (!playing(sl.media)) {
            Json fld = {{"mode", ss(mode)}, {"loop", pj::boolean(sl.media, "loop")}};
            triggerMedia(sl.media, fld);
        } else if (mode == "foreground") {
            hidden_ = false;
            sendLive({{"text", ""}, {"label", pj::at(sl.media, "name")}});
        }
        if ((sl.boxes.is_array() && !sl.boxes.empty()) || sl.canvas) {   // text boxes or the slide's own objects over the picture
            hidden_ = false;
            Json p = sl.renderPayload(i);
            p["type"] = ss(cur_.kind);
            p["theme"] = themeForSlide(*it, i);
            p["overMedia"] = true;
            p["position"] = ss(QString("%1 / %2").arg(i + 1).arg(slides_.size()));
            p["label"] = pj::at(sl.media, "name");
            sendLive(p);
        }
        liveKey_ = cur_.key;
        liveIdx_ = i;
        markLive();
        return;
    }
    hidden_ = false;
    if (media_.is_object() && pj::boolean(media_, "logo")) setMedia(Json());
    Json p = sl.renderPayload(i);
    p["type"] = ss(cur_.kind);
    p["theme"] = themeForSlide(*it, i);
    // a picture or video showing behind: it takes the place of the theme's background
    if (media_.is_object() && !pj::boolean(media_, "logo")) p["overMedia"] = true;
    p["notes"] = ss(sl.notes);
    p["position"] = ss(QString("%1 / %2").arg(i + 1).arg(slides_.size()));
    p["label"] = ss(!sl.liveLabel.isEmpty() ? sl.liveLabel : cur_.title + (sl.label.isEmpty() ? QString() : QString::fromUtf8(" — ") + sl.label));
    p["nextText"] = ss(i + 1 < int(slides_.size()) ? slides_[i + 1].text : QString());
    sendLive(p);
    if (cur_.kind == "bible") paintVerseLive();
}

void ControlWindow::markLive() {
    if (!grid_) return;
    const bool here = cur_.on && !liveKey_.isEmpty() && liveKey_ == cur_.key;
    const int sec = contShowing() ? itemIdx_ : 0;
    grid_->setLive(here ? sec : -1, here ? liveIdx_ : -1);
    grid_->setLiveSectionKey(liveKey_);
    if (here) grid_->scrollToCard(sec, liveIdx_);
    // playlist rows
    if (view_ == "playlist" && items_) {
        for (int r = 0; r < items_->count(); ++r) {
            QListWidgetItem *li = items_->item(r);
            const bool live = !liveKey_.isEmpty() && liveKey_ == "pl:" + li->data(Qt::UserRole).toString();
            li->setForeground(live ? QColor("#ff8a80") : QColor("#e8eaee"));
        }
    }
    // media bin
    if (mediaGrid_) {
        const QString id = media_.is_object() ? pj::str(media_, "id") : QString();
        for (int r = 0; r < mediaGrid_->count(); ++r) {
            QListWidgetItem *li = mediaGrid_->item(r);
            li->setBackground(!id.isEmpty() && li->data(Qt::UserRole).toString() == id ? QColor("#7a1f1a") : QColor(Qt::transparent));
        }
    }
    paintVerseLive();
}

void ControlWindow::nav(const QString &dir) {
    if (dir == "black") return toggleBlack();
    if (dir == "clear") return toggleHide();
    const int d = dir == "next" ? 1 : -1;
    if (!cur_.on) return;
    Json *it = curItem();
    const bool onThis = !liveKey_.isEmpty() && liveKey_ == cur_.key;
    int i = onThis ? liveIdx_ + d : (d > 0 ? 0 : int(slides_.size()) - 1);
    while (i >= 0 && i < int(slides_.size()) && pj::boolean(slideAction(*it, i), "disabled")) i += d;   // skip disabled slides
    if (i >= 0 && i < int(slides_.size())) return goLive(i);
    const Json &items = pj::at(*playlist(), "items");
    if (d > 0 && itemIdx_ >= 0 && itemIdx_ < int(items.size()) - 1) { openItem(itemIdx_ + 1); return goLive(0); }
    if (d < 0 && itemIdx_ > 0) { openItem(itemIdx_ - 1); return goLive(int(slides_.size()) - 1); }
    // Bible opened from the panel: carry on into the next/previous chapter
    if (cur_.kind == "bible" && itemIdx_ < 0 && bible_) {
        const int c = cur_.chapter + d;
        if (c >= 1 && c <= bible_->chapterCount(cur_.book)) {
            openPassage(cur_.book, c, 0, 0, true);
            goLive(d > 0 ? 0 : int(slides_.size()) - 1);
        }
    }
}

void ControlWindow::toggleBlack() {
    black_ = !black_;
    sendLive(lastPayload_.is_object() ? lastPayload_ : Json{{"text", ""}});
}

void ControlWindow::toggleHide() {
    hidden_ = !hidden_;
    sendLive(lastPayload_.is_object() ? lastPayload_ : Json{{"text", ""}});
}

void ControlWindow::clearAll() {
    black_ = hidden_ = false;
    liveKey_.clear();
    liveIdx_ = -1;
    setMedia(Json());
    sendLive({{"text", ""}, {"label", ""}});
}

void ControlWindow::toggleLogo() {
    if (logoOn_) {   // back to what was showing before
        logoOn_ = false;
        setOn(btnLogo_, false);
        if (media_.is_object() && pj::boolean(media_, "logo")) setMedia(Json());
        hidden_ = false;
        return sendLive(beforeLogo_.is_object() ? beforeLogo_ : Json{{"text", ""}});
    }
    if (pj::str(S(), "logoKind") == "slide") {
        QStringList ref = pj::str(S(), "logoSlide").split(':');
        if (ref.size() < 2) { toast("Choose a logo slide in Settings first."); return; }
        Json it = ref[0] == "song" ? Json{{"type", "song"}, {"songId", ss(ref[1])}} : Json{{"type", "pres"}, {"presId", ss(ref[1])}};
        int idx = ref.value(2).toInt();
        auto sl = slidesFor(it);
        if (idx < 0 || idx >= int(sl.size())) { toast("Choose a logo slide in Settings first."); return; }
        beforeLogo_ = lastPayload_;
        logoOn_ = true;
        if (sl[idx].hasMedia()) {
            Json m = sl[idx].media;
            m["logo"] = true;
            m["name"] = "Logo";
            setMedia(m);
        } else if (media_.is_object() && !pj::boolean(media_, "logo")) setMedia(Json());
        hidden_ = false;
        Json p = {{"text", ss(sl[idx].text)}, {"theme", themeForSlide(it, idx)}, {"label", ss(t("Logo"))}};
        if (!sl[idx].reference.isEmpty()) p["reference"] = ss(sl[idx].reference);
        sendLive(p);
        setOn(btnLogo_, true);
        return;
    }
    if (media_.is_object() && pj::boolean(media_, "logo")) {
        setMedia(Json());
        hidden_ = false;
        return sendLive(lastPayload_.is_object() ? lastPayload_ : Json{{"text", ""}});
    }
    const QString logo = pj::str(S(), "logo");
    if (logo.isEmpty()) { toast("Choose a logo in Settings first."); return; }
    beforeLogo_ = lastPayload_;
    logoOn_ = true;
    setMedia({{"id", "logo"}, {"path", ss(logo)}, {"type", isVideoPath(logo) ? "video" : "image"}, {"name", "Logo"}, {"loop", true}, {"logo", true}});
    hidden_ = true;
    sendLive(lastPayload_.is_object() ? lastPayload_ : Json{{"text", ""}});
}

// ----- clear actions -----
QString ControlWindow::clearName(const QString &v) const {
    if (v.isEmpty()) return t("Nothing");
    if (v == "all") return t("Everything");
    if (v.startsWith("group:")) {
        for (const auto &g : pj::at(store().settings(), "clearGroups")) if (pj::str(g, "id") == v.mid(6)) return pj::str(g, "name");
        return "?";
    }
    static const QHash<QString, QString> names = {{"slide", "Slide text"}, {"media", "Media"}, {"messages", "Messages"}, {"logo", "Logo"}};
    return t(names.value(v, v));
}

void ControlWindow::runClear(const QString &v, const QString &what) {
    if (v.isEmpty()) return;
    QStringList layers;
    if (v == "all") layers = {"slide", "media", "messages", "logo"};
    else if (v.startsWith("group:")) {
        for (const auto &g : pj::at(S(), "clearGroups"))
            if (pj::str(g, "id") == v.mid(6)) for (const auto &l : pj::at(g, "layers")) layers << pj::toQString(l);
    } else layers = {v};
    for (const QString &l : layers) {
        if (l == what) continue;
        if (l == "slide") { hidden_ = false; sendLive({{"text", ""}, {"label", ""}}); }
        if (l == "media" && media_.is_object() && !pj::boolean(media_, "logo")) setMedia(Json());
        if (l == "logo" && media_.is_object() && pj::boolean(media_, "logo")) setMedia(Json());
        if (l == "messages" && pj::boolean(stageMsg_, "on")) { stageMsg_["on"] = false; sendStage(); }
    }
}

void ControlWindow::clearMenu(const QPoint &pos, const QString &cur, const std::function<void(const QString &)> &set) {
    QMenu m(this);
    QAction *h = m.addAction(t("Clear when this is shown:"));
    h->setEnabled(false);
    auto add = [&](const QString &label, const QString &v) {
        QAction *a = m.addAction(label, this, [set, v] { set(v); });
        a->setCheckable(true);
        a->setChecked(cur == v);
    };
    add(t("Nothing"), "");
    for (auto [k, l] : {std::pair{"slide", "Slide text"}, std::pair{"media", "Media"}, std::pair{"messages", "Messages"}, std::pair{"logo", "Logo"}}) add(t(l), k);
    add(t("Everything"), "all");
    m.addSeparator();
    for (const auto &g : pj::at(S(), "clearGroups")) add(t("Clear group") + ": " + pj::str(g, "name"), "group:" + pj::str(g, "id"));
    m.addAction(t("Edit clear groups…"), this, &ControlWindow::openClearGroups);
    m.exec(pos);
}

// =====================================================================================
// slides in the middle
// =====================================================================================
bool ControlWindow::continuousOn() { return pj::at(S(), "continuous") != Json(false); }
bool ControlWindow::contShowing() { return continuousOn() && itemIdx_ >= 0 && grid_ && grid_->sections().size() > 1; }

GridSection ControlWindow::sectionFor(const Json &it, const std::vector<Slide> &slides, int k) {
    GridSection sec;
    sec.title = itemTitle(it);
    sec.icon = typeIcon().value(pj::str(it, "type"), QString::fromUtf8("•"));
    sec.key = "pl:" + pj::str(it, "id");
    sec.count = t(QString("%1 slide%2").arg(slides.size()).arg(slides.size() == 1 ? "" : "s"));
    (void)k;
    QColor gc;
    QString group;   // like ProPresenter, every slide shows the group it's in
    for (int i = 0; i < int(slides.size()); ++i) {
        const Slide &sl = slides[i];
        if (!sl.label.isEmpty()) { gc = Slides::groupColor(sl.label); group = sl.label; }
        GridCard c;
        Json act = slideAction(it, i);
        if (!sl.hasMedia() || !sl.text.isEmpty() || (sl.boxes.is_array() && !sl.boxes.empty()) || sl.canvas) {
            c.payload = sl.renderPayload(i);
            c.payload["theme"] = themeForSlide(it, i);
        }
        if (sl.hasMedia()) c.media = sl.media;
        else if (pj::at(act, "media").is_object()) c.media = pj::at(act, "media");
        c.caption = !group.isEmpty() ? group : sl.hasMedia() ? pj::str(sl.media, "name") : QString();
        c.tag = sl.tag;
        c.group = gc;
        c.note = !sl.notes.isEmpty();
        c.bgMark = pj::at(act, "media").is_object();
        c.clearMark = !pj::str(act, "clear").isEmpty();
        c.macroMark = !pj::str(act, "macro").isEmpty() && pj::findById(pj::at(st(), "macros"), ss(pj::str(act, "macro")));
        c.disabled = pj::boolean(act, "disabled");
        c.v1 = sl.v1;
        c.v2 = sl.v2;
        sec.cards.push_back(std::move(c));
    }
    return sec;
}

void ControlWindow::renderSlides() {
    if (!grid_) return;
    if (!biblePanel_->isHidden()) paintBibleAdd();
    if (!cur_.on) {
        itemTitle_->setText(t("Open a playlist item, a Bible passage or a song"));
        btnAddPlaylist_->hide();
        slideHint_->clear();
        grid_->setEmptyText("<div style='font-size:28pt;color:#fdc906;font-weight:800;letter-spacing:6px'>PILLAR</div><br>" + I18n::html("welcome"));
        grid_->setSections({});
        return;
    }
    itemTitle_->setText(typeIcon().value(cur_.kind) + "  " + cur_.title + (cur_.sub.isEmpty() ? QString() : QString::fromUtf8("  ·  ") + cur_.sub));
    btnAddPlaylist_->setVisible(itemIdx_ < 0);
    slideHint_->setText(t(QString("%1 slide%2").arg(slides_.size()).arg(slides_.size() == 1 ? "" : "s")));
    btnContinuous_->blockSignals(true);
    btnContinuous_->setChecked(continuousOn());
    btnContinuous_->blockSignals(false);
    const Json &items = pj::at(*playlist(), "items");
    if (continuousOn() && itemIdx_ >= 0 && !items.empty()) {
        const bool samePl = grid_->property("pl").toString() == plId_ && grid_->sections().size() > 1;
        std::vector<GridSection> secs;
        for (int k = 0; k < int(items.size()); ++k) {
            GridSection s = sectionFor(items[k], k == itemIdx_ ? slides_ : slidesFor(items[k]), k);
            s.header = true;
            secs.push_back(std::move(s));
        }
        grid_->setProperty("pl", plId_);
        grid_->setSections(std::move(secs), samePl);
        grid_->setEmptyText(QString());
        grid_->setCurrentSection(itemIdx_);
        if (!samePl) grid_->scrollToSection(itemIdx_);
        markLive();
        return;
    }
    grid_->setProperty("pl", QString());
    std::vector<GridSection> secs;
    secs.push_back(sectionFor(*curItem(), slides_, 0));
    grid_->setEmptyText(I18n::html("emptySlides"));
    grid_->setSections(std::move(secs));
    grid_->setCurrentSection(-1);
    markLive();
}

void ControlWindow::paintContCurrent() {
    grid_->setCurrentSection(itemIdx_);
    itemTitle_->setText(typeIcon().value(cur_.kind) + "  " + cur_.title + (cur_.sub.isEmpty() ? QString() : QString::fromUtf8("  ·  ") + cur_.sub));
    slideHint_->setText(t(QString("%1 slide%2").arg(slides_.size()).arg(slides_.size() == 1 ? "" : "s")));
    btnAddPlaylist_->setVisible(itemIdx_ < 0);
}

void ControlWindow::setCurFromPlaylist(int idx) {
    Json *pl = playlist();
    Json &it = pj::arr(*pl, "items")[idx];
    itemIdx_ = idx;
    const QString type = pj::str(it, "type");
    if (type == "bible" && pj::truthy(pj::at(it, "bibleId")) && bible_ && pj::str(it, "bibleId") != bible_->id)
        if (auto b = bibleLib_.load(pj::str(it, "bibleId"))) bible_ = b;
    cur_ = Cur();
    cur_.on = true;
    cur_.kind = type;
    cur_.key = "pl:" + pj::str(it, "id");
    cur_.title = itemTitle(it);
    cur_.plId = plId_;
    cur_.itemId = pj::str(it, "id");
    cur_.adhoc = it;
    if (type == "bible") {
        cur_.sub = bible_ ? bible_->id : QString();
        cur_.book = pj::integer(it, "book");
        cur_.chapter = pj::integer(it, "chapter", 1);
    } else if (type == "song") {
        if (Json *s = findSong(pj::str(it, "songId"))) cur_.sub = pj::str(*s, "author");
    }
    slides_ = slidesFor(it);
}

// Scrolling the continuous list makes the item you scroll to the open one
void ControlWindow::topSectionChanged(int k) {
    if (!contShowing() || grid_->autoScrolled() || k == itemIdx_) return;
    const Json &items = pj::at(*playlist(), "items");
    if (k < 0 || k >= int(items.size())) return;
    setCurFromPlaylist(k);
    renderItems();
    paintContCurrent();
    markLive();
}

void ControlWindow::openItem(int idx) {
    const Json &items = pj::at(*playlist(), "items");
    if (idx < 0 || idx >= int(items.size())) return;
    if (view_ != "playlist") {
        view_ = "playlist";
        renderLibraries();
        renderPlaylists();
    }
    setCurFromPlaylist(idx);
    rememberPresTarget(*curItem());
    renderItems();
    if (contShowing()) {
        paintContCurrent();
        grid_->scrollToSection(idx);
        markLive();
    } else renderSlides();
}

void ControlWindow::openAdhoc(const Json &item, const QString &key, const QString &title, const QString &sub) {
    rememberPresTarget(item);
    itemIdx_ = -1;
    cur_ = Cur();
    cur_.on = true;
    cur_.kind = pj::str(item, "type");
    cur_.key = key;
    cur_.title = title;
    cur_.sub = sub;
    cur_.adhoc = item;
    if (cur_.kind == "bible") {
        cur_.book = pj::integer(item, "book");
        cur_.chapter = pj::integer(item, "chapter", 1);
    }
    slides_ = slidesFor(item);
    renderItems();
    renderSlides();
}

void ControlWindow::rebuildCur() {
    if (!cur_.on) return renderSlides();
    Json *it = curItem();
    slides_ = slidesFor(*it);
    if (itemIdx_ >= 0 || !cur_.itemId.isEmpty()) cur_.title = itemTitle(*it);
    renderSlides();
}

void ControlWindow::addCurToPlaylist() {
    if (!cur_.on) { toast("Open something first."); return; }
    Json it = *curItem();
    it["id"] = uid();
    if (pj::str(it, "type") == "song") it["title"] = ss(itemTitle(it));
    Json *pl = playlist();
    pj::arr(*pl, "items").push_back(it);
    saveSoon();
    itemIdx_ = int(pj::at(*pl, "items").size()) - 1;
    cur_.key = "pl:" + pj::str(it, "id");
    cur_.plId = plId_;
    cur_.itemId = pj::str(it, "id");
    if (view_ != "playlist") { view_ = "playlist"; renderLibraries(); }
    renderItems();
    renderPlaylists();
    renderSlides();
    Style::toast(this, t("Added") + QString::fromUtf8(" “") + itemTitle(it) + QString::fromUtf8("” → ") + pj::str(*pl, "name"));
}

// =====================================================================================
// themes
// =====================================================================================
Json *ControlWindow::findLayout(const QString &ref, Json **theme) {
    if (ref.isEmpty()) return nullptr;
    const QString tid = ref.section('/', 0, 0), sid = ref.section('/', 1);
    for (auto &th : pj::arr(st(), "themes")) {
        if (pj::str(th, "id") != tid) continue;
        for (auto &l : pj::arr(th, "slides"))
            if (pj::str(l, "id") == sid) {
                if (theme) *theme = &th;
                return &l;
            }
    }
    return nullptr;
}

QString ControlWindow::layoutName(const QString &ref) {
    Json *th = nullptr;
    Json *l = findLayout(ref, &th);
    return l ? pj::str(*th, "name") + QString::fromUtf8(" ▸ ") + pj::str(*l, "name") : QString();
}

Json *ControlWindow::themeSource(const Json &it) {
    const QString type = pj::str(it, "type");
    if (type == "song") return findSong(pj::str(it, "songId"));
    if (type == "pres") return findPres(pj::str(it, "presId"));
    if (!it.is_object()) return nullptr;
    // text, Bible and media items keep their own choice
    const QString id = pj::str(it, "id");
    if (!id.isEmpty())
        for (auto &pl : pj::arr(st(), "playlists"))
            for (auto &x : pj::arr(pl, "items"))
                if (pj::str(x, "id") == id) return &x;
    if (&it == &cur_.adhoc) return &cur_.adhoc;
    if (cur_.on && cur_.itemId.isEmpty() && it == cur_.adhoc) return &cur_.adhoc;
    return nullptr;
}

Json ControlWindow::slideTheme(const Json &it, int i) {
    Json *src = themeSource(it);
    if (!src) {
        const QString def = pj::str(pj::at(S(), "themeFor"), pj::str(it, "type") == "song" ? "song" : pj::str(it, "type") == "bible" ? "bible" : "pres");
        if (Json *l = findLayout(def)) return pj::at(*l, "theme");
        return Json();
    }
    const std::string key = std::to_string(i);
    // a look made for this slide alone (Shape & Text ▸ This slide only) comes first
    const Json &own = pj::at(pj::at(pj::at(*src, "slideActions"), key.c_str()), "theme");
    if (own.is_object()) return own;
    const Json &per = pj::at(*src, "slideThemes");
    if (per.is_object() && per.contains(key))
        if (Json *l = findLayout(pj::toQString(per[key]))) return pj::at(*l, "theme");
    const QString type = pj::str(it, "type");
    bool inPlaylist = false;
    if (type == "bible" || type == "text") {
        const QString id = pj::str(it, "id");
        if (!id.isEmpty())
            for (const auto &pl : pj::at(st(), "playlists"))
                for (const auto &x : pj::at(pl, "items")) if (pj::str(x, "id") == id) inPlaylist = true;
    }
    if (pj::at(*src, "theme").is_object() && ((type != "bible" && type != "text") || inPlaylist)) return pj::at(*src, "theme");
    if (Json *l = findLayout(pj::str(*src, "themeRef"))) return pj::at(*l, "theme");
    const QString kind = type == "song" ? "song" : type == "bible" ? "bible" : "pres";
    if (Json *l = findLayout(pj::str(pj::at(S(), "themeFor"), ss(kind).c_str()))) return pj::at(*l, "theme");
    return Json();
}

Json ControlWindow::themeForSlide(const Json &it, int i) {
    Json th = slideTheme(it, i);
    const QString rp = pj::str(S(), "bibleRef");
    if (pj::str(it, "type") == "bible" && !rp.isEmpty() && rp != "theme") {
        Json base = Themes::normTheme(th.is_object() ? th : pj::at(S(), "theme"));
        th = pj::merge(base, {{"ref", rp == "none" ? Json{{"show", false}} : Json{{"show", true}, {"position", ss(rp)}}}});
    }
    // Advanced Edit's text changes (font, size, colour, …) for the whole song or presentation, then for
    // this slide: laid over whichever theme the slide uses, so changing the theme keeps them
    const Json *src = themeSource(it);
    // (a slide with its own look already has the song's or presentation's text changes in it)
    Json over = src && !pj::at(slideAction(it, i), "theme").is_object() ? pj::at(*src, "textStyle") : Json();
    const Json own = pj::at(slideAction(it, i), "textStyle");
    if (own.is_object()) over = pj::merge(over.is_object() ? over : Json::object(), own);
    if (over.is_object() && !over.empty()) {
        Json base = Themes::normTheme(th.is_object() ? th : pj::at(S(), "theme"));
        base["text"] = pj::merge(pj::at(base, "text"), over);
        th = base;
    }
    return th;
}

Json ControlWindow::slideAction(const Json &it, int i) {
    Json *src = themeSource(it);
    if (!src) return Json();
    const Json &acts = pj::at(*src, "slideActions");
    const std::string key = std::to_string(i);
    if (acts.is_object() && acts.contains(key)) return acts[key];
    return Json();
}

namespace {
// a template's objects for one slide: those for every slide, and those set for this slide
Json objectsForSlide(const Json &objs, int i) {
    Json out = Json::array();
    if (!objs.is_array()) return out;
    for (const auto &o : objs) {
        if (pj::str(o, "id") == "main") { out.push_back({{"id", "main"}}); continue; }
        const Json &sl = pj::at(o, "slides");
        bool on = !sl.is_array() || sl.empty();
        if (sl.is_array()) for (const auto &x : sl) if (pj::toNumber(x, -99) == i) on = true;
        if (!on) continue;
        Json c = Themes::normObject(o);
        c.erase("slides");
        if (!pj::truthy(pj::at(c, "id"))) c["id"] = uid();
        out.push_back(c);
    }
    return out;
}
}  // namespace

Json ControlWindow::slideCanvas(const Json &it, int i) {
    const Json act = slideAction(it, i);
    const Json &own = pj::at(act, "theme");
    if (pj::boolean(own, "canvas")) {
        Json th = Themes::normTheme(own);
        if (pj::at(act, "textStyle").is_object()) th["text"] = pj::merge(pj::at(th, "text"), pj::at(act, "textStyle"));
        th["objects"] = objectsForSlide(pj::at(th, "objects"), i);
        return th;
    }
    Json th = Themes::normTheme(themeForSlide(it, i));
    Json objs = objectsForSlide(pj::at(th, "objects"), i);
    bool hasMain = false;
    for (const auto &o : objs) if (pj::str(o, "id") == "main") hasMain = true;
    if (!hasMain) objs.push_back({{"id", "main"}});
    // text boxes added on the slide before it had a canvas: on top, as its own objects
    for (const auto &b : pj::at(act, "boxes")) {
        Json c = Themes::normObject(b);
        c["type"] = "text";
        c["own"] = true;
        c.erase("slides");
        if (!pj::truthy(pj::at(c, "id"))) c["id"] = uid();
        objs.push_back(c);
    }
    th["objects"] = objs;
    th["canvas"] = true;
    return th;
}

Json *ControlWindow::makeCanvas(int i) {
    Json *it = curItem();
    Json *src = it ? themeSource(*it) : nullptr;
    if (!src || i < 0) return nullptr;
    Json &acts = pj::obj(*src, "slideActions");
    const std::string key = std::to_string(i);
    if (!acts[key].is_object()) acts[key] = Json::object();
    Json &a = acts[key];
    if (!pj::boolean(pj::at(a, "theme"), "canvas")) {
        a["theme"] = slideCanvas(*it, i);   // with the song's and the slide's text changes in it
        a.erase("boxes");
        a.erase("textStyle");
    }
    return &a["theme"];
}

void ControlWindow::retemplateSlide(const Json &it, int i, const Json &templ) {
    Json *src = themeSource(it);
    if (!src || !pj::at(*src, "slideActions").is_object()) return;
    Json &acts = (*src)["slideActions"];
    const std::string key = std::to_string(i);
    if (!acts.contains(key) || !acts[key].is_object()) return;
    Json &a = acts[key];
    Json own = Json::array();
    const Json &cv = pj::at(a, "theme");
    if (!pj::boolean(cv, "canvas")) return;
    for (const auto &o : pj::at(cv, "objects")) if (pj::boolean(o, "own")) own.push_back(o);
    a.erase("theme");
    if (own.empty()) {   // nothing added on it: it simply follows its template again
        if (templ.is_object()) a["theme"] = templ;
        if (a.empty()) acts.erase(key);
        return;
    }
    Json th = Themes::normTheme(templ.is_object() ? templ : themeForSlide(it, i));
    Json objs = objectsForSlide(pj::at(th, "objects"), i);
    bool hasMain = false;
    for (const auto &o : objs) if (pj::str(o, "id") == "main") hasMain = true;
    if (!hasMain) objs.push_back({{"id", "main"}});
    for (const auto &o : own) objs.push_back(o);
    th["objects"] = objs;
    th["canvas"] = true;
    a["theme"] = th;
}

void ControlWindow::refreshAfterTheme() {
    saveSoon();
    rebuildCur();
    if (!liveKey_.isEmpty() && cur_.on && liveKey_ == cur_.key) {
        noSlideMacro_ = true;
        goLive(liveIdx_);
        noSlideMacro_ = false;
    }
}

void ControlWindow::useLayout(const QString &ref, int slide) {
    Json *it = curItem();
    Json *src = it ? themeSource(*it) : nullptr;
    if (!src) { toast("Open a song, presentation or Bible passage first."); return; }
    if (slide >= 0) {
        pj::obj(*src, "slideThemes")[std::to_string(slide)] = ss(ref);
        retemplateSlide(*it, slide);   // a slide with its own objects takes the new look and keeps them
        Style::toast(this, t("Slide") + QString(" %1: ").arg(slide + 1) + layoutName(ref));
    } else {
        src->erase("theme");
        src->erase("slideThemes");
        (*src)["themeRef"] = ss(ref);
        for (int i = 0; i < int(slides_.size()); ++i) retemplateSlide(*it, i);
        Style::toast(this, itemTitle(*it) + ": " + layoutName(ref));
    }
    refreshAfterTheme();
}

void ControlWindow::clearItemTheme(int slide) {
    Json *it = curItem();
    Json *src = it ? themeSource(*it) : nullptr;
    if (!src) return;
    if (slide >= 0) {
        if (pj::at(*src, "slideThemes").is_object()) (*src)["slideThemes"].erase(std::to_string(slide));
        retemplateSlide(*it, slide);
    } else {
        src->erase("theme");
        src->erase("themeRef");
        src->erase("slideThemes");
        for (int i = 0; i < int(slides_.size()); ++i) retemplateSlide(*it, i);
    }
    refreshAfterTheme();
    toast("Now using the default theme");
}

void ControlWindow::setDefaultLayout(const QString &kind, const QString &ref) {
    pj::obj(S(), "themeFor")[ss(kind)] = ss(ref);
    pushSettings();
    refreshAfterTheme();
    paintDefaultThemeButtons();
    if (kind == "bible" && bv_.book) showChapter(bv_.book, bv_.chapter, bv_.sel, bv_.only);   // the verse slides in the new look
    if (themeBrowser_ && themeBrowser_->isVisible()) themeBrowser_->render();
}

Json *ControlWindow::scopeTarget(const QString &scope) {
    if (scope.startsWith("song:")) return findSong(scope.mid(5));
    if (scope.startsWith("pres:")) return findPres(scope.mid(5));
    if (scope.startsWith("theme:")) return findLayout(scope.mid(6));
    if (scope.startsWith("slide:")) {   // one slide of the open song or presentation
        Json *it = curItem();
        Json *src = it ? themeSource(*it) : nullptr;
        if (!src) return nullptr;
        Json &acts = pj::obj(*src, "slideActions");
        const std::string key = std::to_string(scope.mid(6).toInt());
        if (!acts.contains(key) || !acts[key].is_object()) acts[key] = Json::object();
        return &acts[key];
    }
    if (scope.startsWith("item:"))
        for (auto &pl : pj::arr(st(), "playlists"))
            for (auto &it : pj::arr(pl, "items"))
                if (pj::str(it, "id") == scope.mid(5)) return &it;
    return nullptr;
}

// =====================================================================================
// slide context menu and editing
// =====================================================================================
ControlWindow::SlideSource ControlWindow::slideSource() {
    Json *it = curItem();
    if (!it) return {};
    const QString type = pj::str(*it, "type");
    if (type == "song") { Json *s = findSong(pj::str(*it, "songId")); return s ? SlideSource{"song", s, "lyrics"} : SlideSource{}; }
    if (type == "text") return {"text", it, "text"};
    if (type == "pres") { Json *p = findPres(pj::str(*it, "presId")); return p ? SlideSource{"pres", p, "text"} : SlideSource{}; }
    return {};
}

std::vector<Slide> ControlWindow::slideCopies() const {
    std::vector<Slide> out;
    for (const Slide &s : slides_) {
        Slide c;
        c.label = s.label;
        c.text = s.text;
        c.notes = s.notes;
        c.tag = s.tag;
        c.media = s.media;
        if (s.ownRef) { c.reference = s.reference; c.ownRef = true; }
        out.push_back(c);
    }
    return out;
}

void ControlWindow::shiftSlideActions(Json &owner, int at, int delta, int copyFrom) {
    if (!delta || !pj::at(owner, "slideActions").is_object()) return;
    Json &acts = owner["slideActions"];
    Json out = Json::object();
    for (auto it = acts.begin(); it != acts.end(); ++it) {
        bool ok = false;
        const int k = QString::fromStdString(it.key()).toInt(&ok);
        if (!ok) { out[it.key()] = it.value(); continue; }
        if (k < at) out[it.key()] = it.value();
        else if (delta > 0) out[std::to_string(k + delta)] = it.value();
        else if (k >= at - delta) out[std::to_string(k + delta)] = it.value();
        // else: the slide was removed, and its settings with it
    }
    if (delta > 0 && copyFrom >= 0 && out.contains(std::to_string(copyFrom)))
        out[std::to_string(at)] = out[std::to_string(copyFrom)];
    acts = out;
}

Json *ControlWindow::slideActsOwner() {
    Json *it = curItem();
    SlideSource src = slideSource();
    if (!it || !src.obj) return nullptr;
    if (src.kind == "song" && !pj::str(*src.obj, "arrangement").trimmed().isEmpty()) return nullptr;
    return themeSource(*it);
}

void ControlWindow::writeSlides(const std::vector<Slide> &slides) {
    SlideSource src = slideSource();
    if (!src.obj) return;
    if (src.kind == "song" && !pj::str(*src.obj, "arrangement").trimmed().isEmpty()) {
        toast("This song has an arrangement. Use Reflow (edit whole song) to change its words.");
        return;
    }
    (*src.obj)[src.field] = ss(Slides::toText(slides));
    slidesChanged();
}

void ControlWindow::slidesChanged() {
    saveSoon();
    const bool liveHere = !liveKey_.isEmpty() && cur_.on && liveKey_ == cur_.key;
    const int idx = liveHere ? liveIdx_ : -1;
    rebuildCur();
    renderItems();
    if (drawer_ == "songs") renderSongList();
    if (liveHere && idx >= 0 && idx < int(slides_.size())) goLive(idx);
}

bool ControlWindow::editSourceSlides(int i, const std::function<bool(std::vector<Slide> &, int, QString &)> &fn) {
    SlideSource src = slideSource();
    if (!src.obj || i < 0 || i >= int(slides_.size()) || slides_[i].src < 0) return false;
    std::vector<Slide> all = Slides::parse(pj::str(*src.obj, src.field));
    const int at = slides_[i].src;
    if (at >= int(all.size())) return false;
    QString arr = src.kind == "song" ? pj::str(*src.obj, "arrangement") : QString();
    const QString arrBefore = arr;
    if (!fn(all, at, arr)) return false;
    (*src.obj)[src.field] = ss(Slides::toText(all));
    if (arr != arrBefore) (*src.obj)["arrangement"] = ss(arr);
    slidesChanged();
    return true;
}

namespace {
// The groups of a song's slides: where each starts, and its name ("" for unnamed slides at the top)
struct GroupAt { int start, end; QString label; };
std::vector<GroupAt> groupsOf(const std::vector<Slide> &all) {
    std::vector<GroupAt> g;
    for (int k = 0; k < int(all.size()); ++k)
        if (k == 0 || !all[k].label.isEmpty()) {
            if (!g.empty()) g.back().end = k;
            g.push_back({k, int(all.size()), all[k].label});
        }
    return g;
}
// The group an arrangement token plays (as Slides::forSong finds it), or -1
int tokenGroup(const QString &tok, const std::vector<GroupAt> &g) {
    for (int k = 0; k < int(g.size()); ++k) if (!g[k].label.isEmpty() && Slides::arrKey(g[k].label) == Slides::arrKey(tok)) return k;
    for (int k = 0; k < int(g.size()); ++k) if (!g[k].label.isEmpty() && Slides::arrKey(g[k].label).startsWith(Slides::arrKey(tok))) return k;
    return -1;
}
}  // namespace

void ControlWindow::setSlideGroup(int i, const QString &nameIn) {
    const QString name = QString(nameIn).remove('[').remove(']').trimmed();
    bool refused = false;
    editSourceSlides(i, [&](std::vector<Slide> &all, int s, QString &arr) {
        const std::vector<GroupAt> before = groupsOf(all);
        int gi = 0;
        while (gi + 1 < int(before.size()) && before[gi + 1].start <= s) ++gi;
        const GroupAt cur = before[gi];
        if (cur.label == name && cur.start == s) return false;
        // only this slide changes group (as in ProPresenter): the slide after it stays in the old group
        all[s].label = name;
        if (s + 1 < cur.end && !cur.label.isEmpty() && all[s + 1].label.isEmpty()) all[s + 1].label = cur.label;
        if (s == cur.start && cur.label.isEmpty() && s + 1 < cur.end) all[s + 1].label.clear();
        // a group next to one of the same name joins it
        auto labelBefore = [&](int k) {
            for (int j = k - 1; j >= 0; --j) if (!all[j].label.isEmpty() || j == 0) return all[j].label;
            return QString();
        };
        for (int k : {s, s + 1, s + 2})
            if (k > 0 && k < int(all.size()) && !all[k].label.isEmpty() && all[k].label == labelBefore(k)) all[k].label.clear();
        if (arr.trimmed().isEmpty()) return true;
        // The arrangement: each group it played now plays the groups that hold its slides
        const std::vector<GroupAt> after = groupsOf(all);
        static const QRegularExpression ws(R"(\s+)");
        const QStringList toks = arr.contains(',') ? arr.split(',') : arr.split(ws);
        struct Played { int now, was; QString raw; };
        std::vector<Played> out;
        for (QString tok : toks) {
            tok = tok.trimmed();
            if (tok.isEmpty()) continue;
            const int was = tokenGroup(tok, before);
            if (was < 0) { out.push_back({-1, -1, tok}); continue; }
            for (int n = 0; n < int(after.size()); ++n) {
                if (after[n].end <= before[was].start || after[n].start >= before[was].end) continue;
                // two groups that became one: sung once where they were sung one after the other
                if (!out.empty() && out.back().now == n && out.back().was != was) continue;
                out.push_back({n, was, QString()});
            }
        }
        QStringList result;
        QHash<QString, int> used;
        for (const Played &p : out) {
            if (p.now < 0) { result << p.raw; continue; }
            const QString &l = after[p.now].label;
            const QString key = Slides::arrKey(l);
            if (l.isEmpty() || (used.contains(key) && used[key] != p.now)) { refused = true; return false; }   // can't be written as names
            used.insert(key, p.now);
            result << l;
        }
        arr = result.join(", ");
        return true;
    });
    if (refused) toast("This song has an arrangement. Change the group of the first or last slide of a group, or use Reflow (edit whole song).");
}

void ControlWindow::setGroupColor(const QString &label, const QColor &c) {
    Json &colors = pj::obj(S(), "groupColors");
    const std::string key = ss(label.trimmed().toLower());
    if (c.isValid()) colors[key] = ss(c.name());
    else colors.erase(key);
    saveSoon();
    renderSlides();
}

void ControlWindow::setSlideTag(int i, const QString &tagIn) {
    const QString tag = tagIn.simplified();
    editSourceSlides(i, [&](std::vector<Slide> &all, int s, QString &) {
        if (all[s].tag == tag) return false;
        all[s].tag = tag;
        return true;
    });
}

void ControlWindow::slideMenu(int section, int i, const QPoint &pos) {
    if (contShowing() && section != itemIdx_) openItem(section);
    if (i < 0 || i >= int(slides_.size())) return;
    grid_->setContextCard(contShowing() ? itemIdx_ : 0, i);
    const Slide &sl = slides_[i];
    SlideSource src = slideSource();
    Json *it = curItem();
    QMenu m(this);
    auto add = [&](const QString &a, const QString &icon, const QString &label, const QString &key = QString()) {
        QAction *act = m.addAction(icon + "  " + Style::amp(t(label)) + (key.isEmpty() ? QString() : "\t" + key));
        act->setData(a);
    };
    add("show", QString::fromUtf8("▶"), "Show", "Click");
    if (themeSource(*it)) {
        add("adv", QString::fromUtf8("✎"), "Advanced edit…", "Ctrl+E");
        add("addbox", QString::fromUtf8("T"), "Add text box…");
    }
    if (src.obj) {
        add("edit", QString::fromUtf8("✎"), "Edit slide…", "F2");
        if (sl.src >= 0) {
            // Group (Verse, Chorus, …), its colour, and a slide label (Repeat, …), as in ProPresenter
            QString group;
            for (int k = i; k >= 0 && group.isEmpty(); --k) group = slides_[k].label;
            auto sub = [&](const QString &icon, const QString &title) { return m.addMenu(icon + "  " + Style::amp(t(title))); };
            QMenu *gm = sub(QString::fromUtf8("▤"), "Group");
            QStringList groups = {"Verse 1", "Verse 2", "Verse 3", "Verse 4", "Pre-Chorus", "Chorus", "Chorus 2", "Bridge", "Tag",
                                  "Intro", "Outro", "Ending", "Interlude", "Instrumental"};
            QStringList mine;   // other groups in this song, and ones made before
            for (const Slide &x : slides_) if (!x.label.isEmpty() && !groups.contains(x.label)) mine << x.label;
            for (const auto &g : pj::at(S(), "customGroups")) if (g.is_string() && !groups.contains(qs(g))) mine << qs(g);
            mine.removeDuplicates();
            auto groupAction = [&](QMenu *menu, const QString &g) {
                QAction *a = menu->addAction(Style::amp(g));
                a->setData("grp:" + g);
                a->setCheckable(true);
                a->setChecked(g == group);
                if (g == group) {   // the colour square hides the check mark: the current group is bold
                    QFont f = a->font();
                    f.setBold(true);
                    a->setFont(f);
                }
                const QColor c = Slides::groupColor(g);
                if (c.isValid()) {
                    QPixmap px(12, 12);
                    px.fill(c);
                    a->setIcon(QIcon(px));
                }
            };
            for (const QString &g : groups) groupAction(gm, g);
            if (!mine.isEmpty()) {
                gm->addSeparator();
                for (const QString &g : mine) groupAction(gm, g);
            }
            gm->addSeparator();
            gm->addAction(Style::amp(t("New group…")))->setData("grpnew");
            if (!group.isEmpty()) gm->addAction(Style::amp(t("No group")))->setData("grpnone");
            if (!group.isEmpty()) {
                QMenu *cm = sub(QString::fromUtf8("●"), "Group colour");
                const std::vector<std::pair<const char *, const char *>> palette = {
                    {"Red", "#c0392b"}, {"Orange", "#d35400"}, {"Yellow", "#c9a100"}, {"Green", "#27884a"}, {"Teal", "#16808a"},
                    {"Blue", "#2a5cb4"}, {"Purple", "#7440b0"}, {"Pink", "#b8407a"}, {"Brown", "#7a5230"}, {"Grey", "#5f6670"}};
                const QColor now = Slides::groupColor(group);
                for (const auto &[nm, hex] : palette) {
                    QPixmap px(14, 14);
                    px.fill(QColor(hex));
                    QAction *a = cm->addAction(QIcon(px), t(nm));
                    a->setData(QString("col:") + hex);
                    a->setCheckable(true);
                    a->setChecked(now == QColor(hex));
                }
                cm->addSeparator();
                cm->addAction(Style::amp(t("Other colour…")))->setData("colpick");
                cm->addAction(Style::amp(t("Default colour")))->setData("coldefault");
            }
            QMenu *lm = sub(QString::fromUtf8("🏷"), "Slide label");
            QStringList tags;
            for (const char *x : {"Repeat", "Repeat ×2", "Key change", "Softly", "Build", "All in", "Instrumental", "Hold", "Last time"}) tags << t(x);
            for (const auto &g : pj::at(S(), "slideLabels")) if (g.is_string() && !tags.contains(qs(g))) tags << qs(g);
            for (const QString &x : tags) {
                QAction *a = lm->addAction(Style::amp(x));
                a->setData("tag:" + x);
                a->setCheckable(true);
                a->setChecked(x == sl.tag);
            }
            lm->addSeparator();
            lm->addAction(Style::amp(t("New label…")))->setData("tagnew");
            if (!sl.tag.isEmpty()) lm->addAction(Style::amp(t("Remove label")))->setData("tagnone");
        }
        add("insert", QString::fromUtf8("＋"), "Insert slide after");
        const QString type = pj::str(*it, "type");
        if (type == "pres" || type == "text") add("scripture", QString::fromUtf8("📖"), "Insert scripture after…");
        add("dup", QString::fromUtf8("⧉"), "Duplicate slide");
        add("del", QString::fromUtf8("✕"), "Delete slide", "Del");
        m.addSeparator();
        add("whole", QString::fromUtf8("♪"), cur_.kind == "song" ? "Edit whole song…" : "Edit text…");
    } else if (cur_.kind == "bible") {
        QAction *n = m.addAction(Style::amp(t("Scripture text can't be edited here. Use Shape & Text style to change how it looks.")));
        n->setEnabled(false);
        m.addSeparator();
    } else if (sl.hasMedia()) {
        add("mprops", QString::fromUtf8("⚙"), "Media properties…");
    }
    if (themeSource(*it)) {
        add("clear", QString::fromUtf8("⊘"), "Clear when shown…");
        {
            const QString curMacro = pj::str(slideAction(*it, i), "macro");
            QMenu *mm = m.addMenu(QString::fromUtf8("⚡  ") + Style::amp(t("Run macro when shown")));
            for (const auto &mac : pj::at(st(), "macros")) {
                QAction *x = mm->addAction(Style::amp(pj::str(mac, "name")));
                x->setData("macro:" + pj::str(mac, "id"));
                x->setCheckable(true);
                x->setChecked(pj::str(mac, "id") == curMacro);
            }
            if (!pj::at(st(), "macros").empty()) mm->addSeparator();
            mm->addAction(QString::fromUtf8("＋  ") + Style::amp(t("New macro…")))->setData("macronew");
            if (!curMacro.isEmpty()) mm->addAction(Style::amp(t("No macro")))->setData("macronone");
        }
        add("disable", QString::fromUtf8("⦸"), pj::boolean(slideAction(*it, i), "disabled") ? "Enable slide" : "Disable slide");
    }
    if (pj::at(slideAction(*it, i), "media").is_object()) add("rmbg", QString::fromUtf8("🎞"), "Remove background");
    if (!sl.hasMedia() || !sl.text.isEmpty()) {
        add("theme1", QString::fromUtf8("▦"), "Theme for this slide…");
        add("style", QString::fromUtf8("◧"), "Shape & Text style…");
    }
    QAction *chosen = m.exec(pos);
    grid_->setContextCard(-1, -1);
    if (chosen && chosen->data().isValid()) {
        const QString a = chosen->data().toString();
        auto remember = [this](const char *list, const QString &v) {
            Json &l = pj::arr(S(), list);
            for (auto k = l.begin(); k != l.end(); ++k) if (qs(*k) == v) { l.erase(k); break; }
            l.insert(l.begin(), ss(v));
            while (l.size() > 12) l.erase(l.end() - 1);
            saveSoon();
        };
        if (a.startsWith("grp:")) return setSlideGroup(i, a.mid(4));
        if (a == "grpnone") return setSlideGroup(i, QString());
        if (a == "grpnew") {
            bool ok = false;
            const QString g = QInputDialog::getText(this, t("New group"), t("Group name (for example Verse 5, Vamp, Spontaneous)"), QLineEdit::Normal, QString(), &ok)
                                  .remove('[').remove(']').simplified();
            if (!ok || g.isEmpty()) return;
            remember("customGroups", g);
            return setSlideGroup(i, g);
        }
        if (a.startsWith("col:") || a == "colpick" || a == "coldefault") {
            QString group;
            for (int k = std::min(i, int(slides_.size()) - 1); k >= 0 && group.isEmpty(); --k) group = slides_[k].label;
            if (group.isEmpty()) return;
            if (a == "coldefault") return setGroupColor(group, QColor());
            QColor c = a.startsWith("col:") ? QColor(a.mid(4)) : QColorDialog::getColor(Slides::groupColor(group), this, t("Group colour"));
            if (c.isValid()) setGroupColor(group, c);
            return;
        }
        if (a.startsWith("macro:")) return setSlideMacro(i, a.mid(6));
        if (a == "macronone") return setSlideMacro(i, QString());
        if (a == "macronew") {
            const QString before = QString::fromStdString(pj::at(st(), "macros").dump());
            editMacro(QString());
            const Json &M = pj::at(st(), "macros");
            if (QString::fromStdString(M.dump()) != before && !M.empty()) setSlideMacro(i, pj::str(M.back(), "id"));
            return;
        }
        if (a.startsWith("tag:")) return setSlideTag(i, a.mid(4));
        if (a == "tagnone") return setSlideTag(i, QString());
        if (a == "tagnew") {
            bool ok = false;
            const QString x = QInputDialog::getText(this, t("Slide label"), t("Label shown on the slide (for example Repeat, Key change, Women only)"), QLineEdit::Normal,
                                                    slides_[i].tag, &ok).simplified();
            if (!ok) return;
            if (!x.isEmpty()) remember("slideLabels", x);
            return setSlideTag(i, x);
        }
        if (a == "clear") {
            Json *s = themeSource(*curItem());
            if (!s) return;
            clearMenu(pos, pj::str(slideAction(*curItem(), i), "clear"), [this, i](const QString &v) {
                Json *s2 = themeSource(*curItem());
                if (!s2) return;
                Json &acts = pj::obj(*s2, "slideActions");
                const std::string key = std::to_string(i);
                if (!v.isEmpty()) {
                    Json cur = acts.contains(key) ? acts[key] : Json::object();
                    cur["clear"] = ss(v);
                    acts[key] = cur;
                } else if (acts.contains(key)) {
                    acts[key].erase("clear");
                    if (acts[key].empty()) acts.erase(key);
                }
                saveSoon();
                renderSlides();
            });
            return;
        }
        slideCtxAction(a, i);
    }
}

void ControlWindow::slideCtxAction(const QString &a, int i) {
    std::vector<Slide> slides = slideCopies();
    if (a == "show") return goLive(i);
    if (a == "edit") return editSlide(i, false);
    if (a == "adv") return openAdvancedEdit(i);
    if (a == "addbox") return openAdvancedEdit(i, true);
    if (a == "insert") return editSlide(i, true);
    if (a == "dup") {
        Slide c = slides[i];
        c.label.clear();
        slides.insert(slides.begin() + i + 1, c);
        if (Json *src = slideActsOwner()) shiftSlideActions(*src, i + 1, 1, i);
        return writeSlides(slides);
    }
    if (a == "del") {
        if (!ask("Delete this slide?")) return;
        slides.erase(slides.begin() + i);
        if (Json *src = slideActsOwner()) shiftSlideActions(*src, i, -1);
        return writeSlides(slides);
    }
    if (a == "whole") return editCurrent();
    if (a == "scripture") {
        Json *it = curItem();
        presTarget_ = pj::str(*it, "type") == "pres" ? Json{{"type", "pres"}, {"presId", pj::at(*it, "presId")}}
                                                     : Json{{"type", "text"}, {"plId", ss(cur_.plId)}, {"itemId", ss(cur_.itemId)}};
        scriptureAt_ = i + 1;
        showBible(true);
        paintBibleAdd();
        toast(QString::fromUtf8("Pick verses, then click ＋ Add to current presentation"));
        return;
    }
    if (a == "style") return openThemeEditor();
    if (a == "theme1") return toggleThemeBrowser(i);
    if (a == "rmbg") return removeSlideBackground(i);
    if (a == "disable") {
        Json *src = themeSource(*curItem());
        if (!src) return;
        Json &acts = pj::obj(*src, "slideActions");
        const std::string key = std::to_string(i);
        Json cur = acts.contains(key) ? acts[key] : Json::object();
        if (pj::boolean(cur, "disabled")) cur.erase("disabled");
        else cur["disabled"] = true;
        if (cur.empty()) acts.erase(key);
        else acts[key] = cur;
        saveSoon();
        return renderSlides();
    }
    if (a == "mprops") return openMediaInspector({{"fileId", pj::at(slides_[i].media, "id")}, {"item", *curItem()}});
}

void ControlWindow::editSlide(int i, bool insert) {
    if (!slideSource().obj) { toast("Only songs and text slides can be edited."); return; }
    if (i < 0 || i >= int(slides_.size())) i = 0;
    const Slide empty;
    const Slide &sl = insert || slides_.empty() ? empty : slides_[i];
    const int n = int(slides_.size()) + (insert ? 1 : 0);
    QString where = cur_.title + QString::fromUtf8(" · ") + t(QString("Slide %1 of %2").arg(insert ? i + 2 : i + 1).arg(n));
    // The editor shows the slide as it will look: this item's theme, the slide's picture or video, and the background
    Json item = curItem() ? *curItem() : Json();
    const int at = insert ? std::min(i + 1, int(slides_.size())) : i;
    Slide base = insert ? Slide() : sl;
    Json media = base.hasMedia() ? base.media : pj::at(slideAction(item, at), "media");
    const Json theme = themeForSlide(item, at), settings = previewSettings();
    auto preview = [this, base, media, theme, settings, at](const QString &label, const QString &text, QSize px) {
        Slide s = base;
        s.label = label;
        s.text = text;
        Json payload = s.renderPayload(at);
        payload["theme"] = theme;
        ThumbCache::instance().beginPaint();
        return ThumbCache::instance().get(payload, settings, media.is_object() ? media : Json(), px, true);
    };
    auto r = Dialogs::editSlide(this, t(insert ? "New slide" : "Edit slide"), where, sl.label, sl.text, sl.notes, preview);
    if (!r.ok) return;
    std::vector<Slide> slides = slideCopies();
    Slide v;
    v.label = r.label;
    v.text = r.text;
    v.notes = r.notes;
    if (!insert && i < int(slides.size())) {
        v.tag = slides[i].tag;
        v.media = slides[i].media;
        v.reference = slides[i].reference;
        v.ownRef = slides[i].ownRef;
    }
    if (insert) {
        slides.insert(slides.begin() + std::min(i + 1, int(slides.size())), v);
        if (Json *src = slideActsOwner())
            shiftSlideActions(*src, std::min(i + 1, int(slides.size()) - 1), 1);
    } else if (i < int(slides.size())) slides[i] = v;
    else slides.push_back(v);
    writeSlides(slides);
}

// Media dragged from the bin onto the slides
void ControlWindow::mediaDropped(int section, int index, bool insert, const QString &path) {
    if (section >= 0 && contShowing() && section != itemIdx_) openItem(section);
    Json *it = curItem();
    if (!it) return;
    const QString type = pj::str(*it, "type");
    const bool canInsert = type == "pres" || type == "text";
    if (index >= 0 && !insert) {   // background for one slide
        Json *src = themeSource(*it);
        if (!src) return;
        Json &acts = pj::obj(*src, "slideActions");
        const std::string key = std::to_string(index);
        Json cur = acts.contains(key) ? acts[key] : Json::object();
        Json m = Slides::mediaForPath(path, true);
        m["mode"] = "background";
        m["loop"] = true;
        cur["media"] = m;
        acts[key] = cur;
        saveSoon();
        renderSlides();
        if (liveKey_ == cur_.key && liveIdx_ == index) {
            noSlideMacro_ = true;
            goLive(index);
            noSlideMacro_ = false;
        }
        Style::toast(this, t(QString("Background set for slide %1").arg(index + 1)));
        return;
    }
    if (!canInsert || !slideSource().obj) return;
    int at = index >= 0 ? index + 1 : int(slides_.size());
    std::vector<Slide> slides = slideCopies();
    if (slides.size() == 1 && Slides::isBlank(slides[0])) { slides.clear(); at = 0; }   // a new presentation's empty slide
    Slide s;
    s.media = Slides::mediaForPath(path, false);
    const int pos = std::min(at, int(slides.size()));
    slides.insert(slides.begin() + pos, s);
    if (Json *src = slideActsOwner()) shiftSlideActions(*src, pos, 1);
    writeSlides(slides);
    Style::toast(this, t(QString("Added slide %1").arg(at + 1)));
}

void ControlWindow::setSlideMacro(int i, const QString &macroId) {
    Json *it = curItem();
    Json *src = it ? themeSource(*it) : nullptr;
    if (!src) return;
    Json &acts = pj::obj(*src, "slideActions");
    const std::string key = std::to_string(i);
    Json cur = acts.contains(key) ? acts[key] : Json::object();
    if (macroId.isEmpty()) cur.erase("macro");
    else cur["macro"] = ss(macroId);
    if (cur.empty()) acts.erase(key);
    else acts[key] = cur;
    saveSoon();
    renderSlides();
    if (!macroId.isEmpty())
        if (const Json *m = pj::findById(pj::at(st(), "macros"), ss(macroId)))
            Style::toast(this, t(QString::fromUtf8("Slide %1 runs “%2” when shown")).arg(i + 1).arg(pj::str(*m, "name")));
}

void ControlWindow::removeSlideBackground(int i) {
    Json *src = themeSource(*curItem());
    if (!src) return;
    Json &acts = pj::obj(*src, "slideActions");
    const std::string key = std::to_string(i);
    if (!acts.contains(key)) return;
    acts[key].erase("media");
    if (acts[key].empty()) acts.erase(key);
    saveSoon();
    renderSlides();
}

// =====================================================================================
// drag & drop of files onto the window
// =====================================================================================
void ControlWindow::dragEnterEvent(QDragEnterEvent *e) {
    if (e->mimeData()->hasUrls()) e->acceptProposedAction();
}

void ControlWindow::dropEvent(QDropEvent *e) {
    QStringList media, pro;
    for (const QUrl &u : e->mimeData()->urls()) {
        if (!u.isLocalFile()) continue;
        const QString p = u.toLocalFile();
        if (p.endsWith(".pillar", Qt::CaseInsensitive) || p.endsWith(".pulpit", Qt::CaseInsensitive)) openPlaylistFile(p);
        else if (Pack::isPack(p)) importPack(p);
        else if (ProPresenter::isProPresenterFile(p)) pro << p;
        else media << p;
    }
    if (!pro.isEmpty()) importProPresenterFiles(pro);
    if (!media.isEmpty()) addPathsToFolder(media, folder());
}

void ControlWindow::openFile(const QString &path) {
    if (path.endsWith(".pillar", Qt::CaseInsensitive) || path.endsWith(".pulpit", Qt::CaseInsensitive)) openPlaylistFile(path);
    else if (Pack::isPack(path)) importPack(path);
    else if (ProPresenter::isProPresenterFile(path)) importProPresenterFiles({path});
    else addPathsToFolder({path}, folder());
}
