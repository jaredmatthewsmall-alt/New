#include "ThemeBrowser.h"

#include "ControlWindow.h"
#include "Style.h"
#include "core/I18n.h"
#include "core/Themes.h"
#include "render/SlideRenderer.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>

using I18n::t;

ThemeBrowser::ThemeBrowser(ControlWindow *w) : QFrame(w, Qt::Tool | Qt::FramelessWindowHint), w_(w) {
    setAttribute(Qt::WA_DeleteOnClose);
    setObjectName("themePop");
    setStyleSheet("#themePop { background:#1b1e23; border:1px solid #fdc906; border-radius:10px; }");
    setFixedSize(780, 560);
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(12, 10, 12, 10);
    auto *head = new QHBoxLayout;
    back_ = Style::iconButton(QString::fromUtf8("‹"), t("Back"), this);
    title_ = new QLabel(t("Themes"), this);
    title_->setStyleSheet("font-weight:700; font-size:12pt;");
    add_ = Style::iconButton(QString::fromUtf8("＋"), t("New theme"), this);
    auto *close = Style::iconButton(QString::fromUtf8("✕"), t("Close (Esc)"), this);
    connect(back_, &QPushButton::clicked, this, [this] {
        if (!theme_.isEmpty()) theme_.clear();
        else folder_.clear();
        render();
    });
    connect(add_, &QPushButton::clicked, this, &ThemeBrowser::addTheme);
    auto *imp = Style::iconButton(QString::fromUtf8("⤓"), t("Import themes from another Pillar (.pillarpack)"), this);
    connect(imp, &QPushButton::clicked, this, [this] { w_->importPack(); });
    connect(close, &QPushButton::clicked, this, &QWidget::close);
    head->addWidget(back_);
    head->addWidget(title_, 1);
    head->addWidget(imp);
    head->addWidget(add_);
    head->addWidget(close);
    v->addLayout(head);
    auto *tr = new QHBoxLayout;
    target_ = new QLabel(this);
    target_->setWordWrap(true);
    useDefault_ = Style::button(t("Use default"), QString(), this);
    connect(useDefault_, &QPushButton::clicked, this, [this] { w_->clearItemTheme(slide_); render(); });
    tr->addWidget(target_, 1);
    tr->addWidget(useDefault_);
    v->addLayout(tr);
    auto *defs = new QHBoxLayout;
    auto *dl = new QLabel(t("Default theme for"), this);
    dl->setProperty("hint", true);
    defs->addWidget(dl);
    const char *kinds[3] = {"song", "bible", "pres"};
    const char *labels[3] = {"♪ Songs", "📖 Bible", "▭ Presentations"};
    for (int i = 0; i < 3; ++i) {
        defs->addWidget(new QLabel(QString::fromUtf8(labels[i]).section(' ', 0, 0) + " " + t(QString::fromUtf8(labels[i]).section(' ', 1)), this));
        defs_[i] = new QComboBox(this);
        defs_[i]->setMinimumWidth(130);
        connect(defs_[i], &QComboBox::activated, this, [this, i, kind = QString(kinds[i])] {
            w_->setDefaultLayout(kind, defs_[i]->currentData().toString());
            render();
        });
        defs->addWidget(defs_[i], 1);
    }
    v->addLayout(defs);
    grid_ = new QListWidget(this);
    grid_->setViewMode(QListView::IconMode);
    grid_->setResizeMode(QListView::Adjust);
    grid_->setMovement(QListView::Static);
    grid_->setIconSize(QSize(224, 126));
    grid_->setGridSize(QSize(238, 160));
    grid_->setSpacing(4);
    grid_->setWordWrap(true);
    grid_->setContextMenuPolicy(Qt::CustomContextMenu);
    grid_->setStyleSheet("QListWidget { background:#14161a; border-radius:6px; }");
    connect(grid_, &QListWidget::itemClicked, this, [this](QListWidgetItem *it) {
        const QString kind = it->data(Qt::UserRole + 1).toString(), id = it->data(Qt::UserRole).toString();
        if (kind == "folder") folder_ = id;
        else if (kind == "theme") theme_ = id;
        else { w_->useLayout(id, slide_); }
        render();
    });
    connect(grid_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *it) {
        if (it->data(Qt::UserRole + 1).toString() != "layout") return;
        const QString ref = it->data(Qt::UserRole).toString();
        this->close();
        Json *th = nullptr;
        Json *l = w_->findLayout(ref, &th);
        if (!l) return;
        if (!pj::at(*l, "theme").is_object()) (*l)["theme"] = pj::at(w_->S(), "theme");
        w_->openThemeEditor("theme:" + ref, t("Theme") + QString::fromUtf8(" — ") + pj::str(*th, "name") + QString::fromUtf8(" ▸ ") + pj::str(*l, "name"),
                            Themes::sampleFor(ss(pj::str(*l, "kind"))));
    });
    connect(grid_, &QWidget::customContextMenuRequested, this, [this](const QPoint &p) {
        QListWidgetItem *it = grid_->itemAt(p);
        if (!it) return;
        const QString kind = it->data(Qt::UserRole + 1).toString();
        if (kind == "layout") layoutMenu(it->data(Qt::UserRole).toString(), grid_->viewport()->mapToGlobal(p));
        if (kind == "theme") themeMenu(it->data(Qt::UserRole).toString(), grid_->viewport()->mapToGlobal(p));
    });
    v->addWidget(grid_, 1);
    auto *hint = new QLabel(t("Click a layout to use it on the open item. Right-click for more: one slide only, set as a default, edit, rename, duplicate or delete."), this);
    hint->setProperty("hint", true);
    hint->setWordWrap(true);
    v->addWidget(hint);
}

void ThemeBrowser::keyPressEvent(QKeyEvent *e) {
    if (e->key() == Qt::Key_Escape) close();
    else QFrame::keyPressEvent(e);
}

QIcon ThemeBrowser::thumb(const Json &theme, const QString &kind) {
    Json payload = Themes::sampleFor(ss(kind.isEmpty() ? "lyrics" : kind));
    payload["idx"] = 0;
    payload["theme"] = theme.is_object() ? theme : pj::at(w_->S(), "theme");
    Json s = w_->previewSettings();
    s["transition"] = 0;
    QImage img = SlideRenderer::renderImage(QSize(448, 252), payload, s);
    img.setDevicePixelRatio(2);
    return QIcon(QPixmap::fromImage(img));
}

void ThemeBrowser::render() {
    Json &st = w_->st();
    Json *it = w_->curItem();
    Json *src = it ? w_->themeSource(*it) : nullptr;
    if (it && src) {
        QString where = slide_ >= 0 ? t(QString("slide %1 of").arg(slide_ + 1)) + " " : QString();
        QString cur;
        bool hasCustom = false;
        if (slide_ >= 0) cur = pj::str(pj::at(*src, "slideThemes"), ss(QString::number(slide_)).c_str());
        else cur = pj::str(*src, "themeRef");
        hasCustom = slide_ < 0 && pj::at(*src, "theme").is_object();
        target_->setText(t("Applies to") + " " + where + "<b>" + w_->itemTitle(*it).toHtmlEscaped() + "</b> · " + t("now") + ": " +
                         (!cur.isEmpty() ? w_->layoutName(cur) : hasCustom ? t("custom style") : t("default")).toHtmlEscaped());
        useDefault_->setVisible(!cur.isEmpty() || hasCustom);
    } else {
        target_->setText(t("Open a song, presentation or Bible passage to apply a theme to it."));
        useDefault_->hide();
    }
    // defaults
    const char *kinds[3] = {"song", "bible", "pres"};
    for (int i = 0; i < 3; ++i) {
        QComboBox *c = defs_[i];
        QSignalBlocker b(c);
        c->clear();
        c->addItem(t("Default theme"), QString());
        const QString sel = pj::str(pj::at(w_->S(), "themeFor"), kinds[i]);
        for (const auto &th : pj::at(st, "themes"))
            for (const auto &l : pj::at(th, "slides")) {
                const QString ref = pj::str(th, "id") + "/" + pj::str(l, "id");
                c->addItem(pj::str(th, "name") + QString::fromUtf8(" ▸ ") + pj::str(l, "name"), ref);
                if (ref == sel) c->setCurrentIndex(c->count() - 1);
            }
    }
    // grid
    grid_->clear();
    Json *theme = nullptr;
    for (auto &th : pj::arr(st, "themes")) if (pj::str(th, "id") == theme_) theme = &th;
    if (!theme_.isEmpty() && !theme) theme_.clear();
    back_->setVisible(theme || !folder_.isEmpty());
    title_->setText(theme ? pj::str(*theme, "name") : !folder_.isEmpty() ? folder_ : t("Themes"));
    add_->setToolTip(t(theme ? "New layout in this theme" : "New theme"));
    if (theme) {
        QString applied;
        if (src) applied = slide_ >= 0 ? pj::str(pj::at(*src, "slideThemes"), ss(QString::number(slide_)).c_str()) : pj::str(*src, "themeRef");
        for (const auto &l : pj::at(*theme, "slides")) {
            const QString ref = pj::str(*theme, "id") + "/" + pj::str(l, "id");
            QString badges;
            if (pj::str(pj::at(w_->S(), "themeFor"), "song") == ref) badges += QString::fromUtf8(" ♪");
            if (pj::str(pj::at(w_->S(), "themeFor"), "bible") == ref) badges += QString::fromUtf8(" 📖");
            if (pj::str(pj::at(w_->S(), "themeFor"), "pres") == ref) badges += QString::fromUtf8(" ▭");
            auto *li = new QListWidgetItem(thumb(pj::at(l, "theme"), pj::str(l, "kind")), pj::str(l, "name") + badges);
            li->setData(Qt::UserRole, ref);
            li->setData(Qt::UserRole + 1, "layout");
            if (applied == ref) li->setBackground(QColor("#0b3275"));
            grid_->addItem(li);
        }
    } else {
        QStringList folders;
        for (const auto &th : pj::at(st, "themes")) {
            const QString f = pj::str(th, "folder");
            if (f != folder_) {
                if (folder_.isEmpty() && !f.isEmpty() && !folders.contains(f)) folders << f;
                continue;
            }
            const Json &first = pj::at(th, "slides").empty() ? Json() : th["slides"][0];
            auto *li = new QListWidgetItem(thumb(pj::at(first, "theme"), pj::str(first, "kind")), pj::str(th, "name"));
            li->setData(Qt::UserRole, pj::str(th, "id"));
            li->setData(Qt::UserRole + 1, "theme");
            grid_->addItem(li);
        }
        for (const QString &f : folders) {
            int n = 0;
            for (const auto &th : pj::at(st, "themes")) if (pj::str(th, "folder") == f) ++n;
            QImage img(448, 252, QImage::Format_ARGB32_Premultiplied);
            img.fill(QColor("#23272e"));
            QPainter p(&img);
            p.setPen(QColor("#fdc906"));
            QFont fnt;
            fnt.setPixelSize(90);
            p.setFont(fnt);
            p.drawText(img.rect(), Qt::AlignCenter, QString::fromUtf8("🗀"));
            p.end();
            img.setDevicePixelRatio(2);
            auto *li = new QListWidgetItem(QIcon(QPixmap::fromImage(img)), f + QString(" (%1) ›").arg(n));
            li->setData(Qt::UserRole, f);
            li->setData(Qt::UserRole + 1, "folder");
            grid_->addItem(li);
        }
    }
}

void ThemeBrowser::layoutMenu(const QString &ref, const QPoint &pos) {
    const QString tid = ref.section('/', 0, 0), lid = ref.section('/', 1);
    int slide = slide_;
    QMenu m(this);
    m.addAction(QString::fromUtf8("▶  ") + t("Use on the open item"), this, [this, ref] { w_->useLayout(ref); render(); });
    if (slide >= 0 && w_->hasCur()) m.addAction(QString::fromUtf8("▦  ") + t(QString("Use on slide %1 only").arg(slide + 1)), this, [this, ref, slide] { w_->useLayout(ref, slide); render(); });
    m.addSeparator();
    const char *kinds[3] = {"song", "bible", "pres"};
    const char *labels[3] = {"Default for songs", "Default for Bible", "Default for presentations"};
    for (int i = 0; i < 3; ++i) {
        const bool on = pj::str(pj::at(w_->S(), "themeFor"), kinds[i]) == ref;
        QAction *a = m.addAction(t(labels[i]), this, [this, ref, on, k = QString(kinds[i])] { w_->setDefaultLayout(k, on ? QString() : ref); render(); });
        a->setCheckable(true);
        a->setChecked(on);
    }
    m.addSeparator();
    m.addAction(QString::fromUtf8("✎  ") + t("Edit layout…"), this, [this, ref] {
        for (int i = 0; i < grid_->count(); ++i)
            if (grid_->item(i)->data(Qt::UserRole).toString() == ref) emit grid_->itemDoubleClicked(grid_->item(i));
    });
    m.addAction("Aa  " + t("Rename"), this, [this, tid, lid] {
        Json *l = w_->findLayout(tid + "/" + lid);
        if (!l) return;
        bool ok = false;
        QString n = QInputDialog::getText(this, t("Rename"), t("Name"), QLineEdit::Normal, pj::str(*l, "name"), &ok);
        if (ok && !n.trimmed().isEmpty()) { (*l)["name"] = ss(n.trimmed()); w_->saveSoon(); render(); }
    });
    m.addAction(QString::fromUtf8("⧉  ") + t("Duplicate"), this, [this, tid, lid] {
        for (auto &th : pj::arr(w_->st(), "themes")) {
            if (pj::str(th, "id") != tid) continue;
            Json &sl = pj::arr(th, "slides");
            for (size_t i = 0; i < sl.size(); ++i)
                if (pj::str(sl[i], "id") == lid) {
                    Json c = sl[i];
                    c["id"] = uid();
                    c["name"] = ss(pj::str(sl[i], "name") + " 2");
                    sl.insert(sl.begin() + i + 1, c);
                    break;
                }
        }
        w_->saveSoon();
        render();
    });
    m.addAction(QString::fromUtf8("⤒  ") + t("Export theme…"), this, [this, tid] {
        Pack::Selection s;
        s.themes << tid;
        w_->exportPack(s);
    });
    m.addAction(QString::fromUtf8("✕  ") + t("Delete"), this, [this, tid, lid] {
        Json *l = w_->findLayout(tid + "/" + lid);
        if (!l || !w_->ask(QString::fromUtf8("Delete the layout “%1”?").arg(pj::str(*l, "name")))) return;
        for (auto &th : pj::arr(w_->st(), "themes")) {
            if (pj::str(th, "id") != tid) continue;
            Json &sl = pj::arr(th, "slides");
            for (auto i = sl.begin(); i != sl.end(); ++i) if (pj::str(*i, "id") == lid) { sl.erase(i); break; }
        }
        w_->saveSoon();
        render();
    });
    m.exec(pos);
}

void ThemeBrowser::themeMenu(const QString &id, const QPoint &pos) {
    Json *th = nullptr;
    for (auto &x : pj::arr(w_->st(), "themes")) if (pj::str(x, "id") == id) th = &x;
    if (!th) return;
    QMenu m(this);
    m.addAction(QString::fromUtf8("›  ") + t("Open"), this, [this, id] { theme_ = id; render(); });
    m.addAction("Aa  " + t("Rename"), this, [this, id] {
        for (auto &x : pj::arr(w_->st(), "themes")) {
            if (pj::str(x, "id") != id) continue;
            bool ok = false;
            QString n = QInputDialog::getText(this, t("Rename"), t("Name"), QLineEdit::Normal, pj::str(x, "name"), &ok);
            if (ok && !n.trimmed().isEmpty()) x["name"] = ss(n.trimmed());
        }
        w_->saveSoon();
        render();
    });
    const bool inFolder = !pj::str(*th, "folder").isEmpty();
    m.addAction(QString::fromUtf8("🗀  ") + t(inFolder ? "Move out of folder" : QString::fromUtf8("Move to “Lyric Styles”")), this, [this, id, inFolder] {
        for (auto &x : pj::arr(w_->st(), "themes")) if (pj::str(x, "id") == id) x["folder"] = inFolder ? "" : "Lyric Styles";
        w_->saveSoon();
        render();
    });
    m.addAction(QString::fromUtf8("⧉  ") + t("Duplicate"), this, [this, id] {
        Json &list = pj::arr(w_->st(), "themes");
        for (size_t i = 0; i < list.size(); ++i) {
            if (pj::str(list[i], "id") != id) continue;
            Json c = list[i];
            c["id"] = uid();
            c["name"] = ss(pj::str(list[i], "name") + " 2");
            for (auto &l : pj::arr(c, "slides")) l["id"] = uid();
            list.insert(list.begin() + i + 1, c);
            break;
        }
        w_->saveSoon();
        render();
    });
    m.addAction(QString::fromUtf8("⤒  ") + t("Export theme…"), this, [this, id] {
        Pack::Selection s;
        s.themes << id;
        w_->exportPack(s);
    });
    m.addAction(QString::fromUtf8("✕  ") + t("Delete"), this, [this, id] {
        Json &list = pj::arr(w_->st(), "themes");
        for (auto i = list.begin(); i != list.end(); ++i) {
            if (pj::str(*i, "id") != id) continue;
            if (!w_->ask(QString::fromUtf8("Delete the theme “%1” and all its layouts?").arg(pj::str(*i, "name")))) return;
            list.erase(i);
            break;
        }
        w_->refreshAfterTheme();
        render();
    });
    m.exec(pos);
}

void ThemeBrowser::addTheme() {
    Json &list = pj::arr(w_->st(), "themes");
    const Json base = pj::at(w_->S(), "theme");
    if (!theme_.isEmpty()) {
        for (auto &th : list) {
            if (pj::str(th, "id") != theme_) continue;
            Json &sl = pj::arr(th, "slides");
            Json l = {{"id", uid()}, {"name", ss(t("New layout"))}, {"kind", "text"}, {"theme", sl.empty() ? base : pj::at(sl[0], "theme")}};
            sl.push_back(l);
            w_->saveSoon();
            const QString ref = theme_ + "/" + pj::str(l, "id");
            render();
            for (int i = 0; i < grid_->count(); ++i)
                if (grid_->item(i)->data(Qt::UserRole).toString() == ref) emit grid_->itemDoubleClicked(grid_->item(i));
            return;
        }
    }
    bool ok = false;
    QString name = QInputDialog::getText(this, t("New theme"), t("Name"), QLineEdit::Normal, t("New theme"), &ok);
    if (!ok) return;
    Json th = {{"id", uid()}, {"name", ss(name.trimmed().isEmpty() ? t("New theme") : name.trimmed())}, {"folder", ss(folder_)},
               {"slides", Json::array({{{"id", uid()}, {"name", ss(t("Title"))}, {"kind", "title"}, {"theme", base}},
                                       {{"id", uid()}, {"name", ss(t("Lyrics"))}, {"kind", "lyrics"}, {"theme", base}},
                                       {{"id", uid()}, {"name", ss(t("Scripture"))}, {"kind", "scripture"}, {"theme", base}}})}};
    list.push_back(th);
    w_->saveSoon();
    theme_ = pj::str(th, "id");
    render();
}

// ----- ControlWindow entry point -----
void ControlWindow::toggleThemeBrowser(int slide) {
    if (themeBrowser_ && themeBrowser_->isVisible() && slide == -2) {
        themeBrowser_->close();
        return;
    }
    if (!themeBrowser_) themeBrowser_ = new ThemeBrowser(this);
    themeBrowser_->setTarget(slide >= 0 ? slide : -1);
    themeBrowser_->render();
    QPoint at = btnTheme_->mapToGlobal(QPoint(btnTheme_->width() / 2 - 390, btnTheme_->height() + 6));
    at.setX(std::max(mapToGlobal(QPoint(12, 0)).x(), at.x()));
    themeBrowser_->move(at);
    themeBrowser_->show();
    themeBrowser_->raise();
    themeBrowser_->activateWindow();
}

// =====================================================================================
// default theme for each kind of item (songs, presentations & sermons, Bible verses)
// =====================================================================================
namespace {
const char *sampleKind(const QString &kind) { return kind == "bible" ? "scripture" : kind == "song" ? "lyrics" : "text"; }
}  // namespace

QToolButton *ControlWindow::defaultThemeButton(const QString &kind, QWidget *parent) {
    auto *b = new QToolButton(parent);
    b->setObjectName("defTheme_" + kind);
    b->setProperty("kind", kind);
    b->setPopupMode(QToolButton::InstantPopup);
    b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    b->setIconSize(QSize(96, 54));
    b->setAutoRaise(false);
    b->setStyleSheet("QToolButton::menu-indicator { image: none; width: 0; }");   // the text ends in ▾ already
    b->setToolTip(t(kind == "song"    ? "The theme every song starts with"
                    : kind == "bible" ? "The theme Bible verses use"
                                      : "The theme every presentation and sermon starts with"));
    auto *menu = new QMenu(b);
    b->setMenu(menu);
    connect(menu, &QMenu::aboutToShow, b, [this, b, menu, kind] {
        menu->clear();
        const QString sel = pj::str(pj::at(S(), "themeFor"), ss(kind).c_str());
        Json s = previewSettings();
        s["transition"] = 0;
        auto icon = [&](const Json &theme) {
            Json payload = Themes::sampleFor(sampleKind(kind));
            payload["theme"] = theme.is_object() ? theme : pj::at(S(), "theme");
            QImage img = SlideRenderer::renderImage(QSize(192, 108), payload, s);
            img.setDevicePixelRatio(2);
            return QIcon(QPixmap::fromImage(img));
        };
        auto pick = [this, kind](const QString &ref) { setDefaultLayout(kind, ref); };
        QAction *def = menu->addAction(icon(Json()), t("Default theme"), b, [pick] { pick(QString()); });
        def->setCheckable(true);
        def->setChecked(sel.isEmpty() || !findLayout(sel));
        for (const auto &th : pj::at(st(), "themes")) {
            const Json &ls = pj::at(th, "slides");
            if (ls.empty()) continue;
            QMenu *sub = ls.size() > 1 ? menu->addMenu(pj::str(th, "name")) : menu;
            for (const auto &l : ls) {
                const QString ref = pj::str(th, "id") + "/" + pj::str(l, "id");
                const QString name = ls.size() > 1 ? pj::str(l, "name") : pj::str(th, "name") + QString::fromUtf8(" ▸ ") + pj::str(l, "name");
                QAction *a = sub->addAction(icon(pj::at(l, "theme")), name, b, [pick, ref] { pick(ref); });
                a->setCheckable(true);
                a->setChecked(ref == sel);
                if (ref == sel && sub != menu) sub->setTitle(QString::fromUtf8("● ") + sub->title());
            }
        }
        menu->addSeparator();
        menu->addAction(QString::fromUtf8("✎  ") + t(QString::fromUtf8("Edit this theme…")), b, [this, sel] {
            if (findLayout(sel)) openThemeEditor("theme:" + sel, layoutName(sel));
            else openThemeEditor("default");
            paintDefaultThemeButtons();
        });
        menu->addAction(QString::fromUtf8("▦  ") + t(QString::fromUtf8("All themes…")), b, [this] { toggleThemeBrowser(-1); });
    });
    defThemeBtns_.push_back(b);
    paintDefaultThemeButtons();
    return b;
}

void ControlWindow::paintDefaultThemeButtons() {
    Json s = previewSettings();
    s["transition"] = 0;
    for (auto it = defThemeBtns_.begin(); it != defThemeBtns_.end();) {
        QToolButton *b = *it;
        if (!b) { it = defThemeBtns_.erase(it); continue; }
        ++it;
        const QString kind = b->property("kind").toString();
        const QString ref = pj::str(pj::at(S(), "themeFor"), ss(kind).c_str());
        Json *l = findLayout(ref);
        Json payload = Themes::sampleFor(sampleKind(kind));
        payload["theme"] = l && pj::at(*l, "theme").is_object() ? pj::at(*l, "theme") : pj::at(S(), "theme");
        QImage img = SlideRenderer::renderImage(QSize(192, 108), payload, s);
        img.setDevicePixelRatio(2);
        b->setIcon(QIcon(QPixmap::fromImage(img)));
        b->setText((l ? layoutName(ref) : t("Default theme")) + QString::fromUtf8("  ▾"));
    }
}
