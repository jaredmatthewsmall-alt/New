// Left panel (libraries, playlists, items, media folders), the media and songs drawer,
// song/presentation editing and playlist files.
#include "ControlWindow.h"

#include "Dialogs.h"
#include "Style.h"
#include "core/I18n.h"
#include "core/ProPresenter.h"
#include "core/StageTimer.h"
#include "core/Store.h"
#include "render/MediaLayer.h"
#include "render/SlideRenderer.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMimeData>
#include <QPainter>
#include <QPushButton>
#include <QSaveFile>
#include <QSet>
#include <QSlider>
#include <QSplitter>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTimer>
#include <QVBoxLayout>

using I18n::t;

namespace {

QWidget *panelHead(const QString &title, QLabel **labelOut, QWidget *parent, std::initializer_list<QPushButton *> buttons) {
    auto *w = new QWidget(parent);
    auto *l = new QHBoxLayout(w);
    l->setContentsMargins(10, 8, 6, 4);
    l->setSpacing(2);
    auto *lbl = new QLabel(title.toUpper(), w);
    lbl->setProperty("sublabel", true);
    if (labelOut) *labelOut = lbl;
    l->addWidget(lbl, 1);
    for (QPushButton *b : buttons) {
        b->setParent(w);
        l->addWidget(b);
    }
    return w;
}

const QString kMediaFilter = "Media (*.jpg *.jpeg *.png *.gif *.webp *.bmp *.mp4 *.webm *.mov *.m4v *.mkv *.avi);;All files (*)";

QString countTag(int n) { return QString::number(n); }

// The media bin: dragging a picture or video out of it carries its path (to drop it on slides)
class MediaBin : public QListWidget {
public:
    using QListWidget::QListWidget;

protected:
    QStringList mimeTypes() const override { return {kMediaMime}; }
    QMimeData *mimeData(const QList<QListWidgetItem *> &items) const override {
        if (items.isEmpty()) return nullptr;
        auto *m = new QMimeData;
        m->setData(kMediaMime, items.first()->data(Qt::UserRole + 1).toString().toUtf8());
        return m;
    }
};

}  // namespace

QWidget *ControlWindow::buildLeft() {
    auto *w = new QFrame(this);
    w->setObjectName("panel");
    w->setMinimumWidth(180);
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    leftSplit_ = new QSplitter(Qt::Vertical, w);
    leftSplit_->setChildrenCollapsible(false);
    leftSplit_->setHandleWidth(3);

    // ----- libraries -----
    auto *libBox = new QWidget(leftSplit_);
    auto *lv = new QVBoxLayout(libBox);
    lv->setContentsMargins(0, 0, 0, 0);
    lv->setSpacing(0);
    auto *btnLibAdd = Style::iconButton(QString::fromUtf8("＋"), t("New…"));
    connect(btnLibAdd, &QPushButton::clicked, this, [this, btnLibAdd] { popNewMenu(btnLibAdd, "library"); });
    lv->addWidget(panelHead(t("Library"), nullptr, libBox, {btnLibAdd}));
    libraries_ = new PList(libBox);
    libraries_->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    libraries_->setDragEnabled(false);
    connect(libraries_, &QListWidget::itemClicked, this, [this](QListWidgetItem *it) {
        view_ = "lib:" + it->data(Qt::UserRole).toString();
        renderLibraries();
        renderPlaylists();
        renderItems();
    });
    connect(libraries_, &QListWidget::itemChanged, this, [this](QListWidgetItem *it) {
        const QString id = it->data(Qt::UserRole).toString();
        for (auto &l : pj::arr(st(), "libraries"))
            if (pj::str(l, "id") == id && !it->text().trimmed().isEmpty()) l["name"] = ss(it->text().trimmed());
        saveSoon();
        QTimer::singleShot(0, this, [this] { renderLibraries(); renderItems(); });
    });
    libraries_->onDelete = [this] {
        if (auto *it = libraries_->currentItem()) if (it->data(Qt::UserRole).toString() != "songs") deleteLibrary(it->data(Qt::UserRole).toString());
    };
    libraries_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(libraries_, &QWidget::customContextMenuRequested, this, [this](const QPoint &p) {
        QListWidgetItem *it = libraries_->itemAt(p);
        if (!it || it->data(Qt::UserRole).toString() == "songs") return;
        QMenu m(this);
        m.addAction(t("Rename"), this, [this, it] { libraries_->editItem(it); });
        m.addAction(t("Delete library"), this, [this, id = it->data(Qt::UserRole).toString()] { deleteLibrary(id); });
        m.exec(libraries_->viewport()->mapToGlobal(p));
    });
    // drop a presentation on a library to move it there
    libraries_->canDrop = [this](const QMimeData *m, int row) {
        if (!m->hasFormat("application/x-pillar-libitem") || row < 0) return false;
        return QString::fromUtf8(m->data("application/x-pillar-libitem")).startsWith("pres:") && libraries_->item(row)->data(Qt::UserRole).toString() != "songs";
    };
    libraries_->onDrop = [this](const QMimeData *m, int row, bool) {
        const QString id = QString::fromUtf8(m->data("application/x-pillar-libitem")).mid(5);
        const QString lib = libraries_->item(row)->data(Qt::UserRole).toString();
        if (Json *p = findPres(id)) {
            (*p)["libId"] = ss(lib);
            saveSoon();
            renderLibraries();
            renderItems();
            Style::toast(this, t("Moved") + QString::fromUtf8(" “") + pj::str(*p, "title") + QString::fromUtf8("” → ") + libName(lib));
        }
    };
    lv->addWidget(libraries_, 1);

    // ----- playlists -----
    auto *plBox = new QWidget(leftSplit_);
    auto *pv = new QVBoxLayout(plBox);
    pv->setContentsMargins(0, 0, 0, 0);
    pv->setSpacing(0);
    auto *btnPlOpen = Style::iconButton(QString::fromUtf8("⤒"), t("Open a saved playlist"));
    auto *btnPlSave = Style::iconButton(QString::fromUtf8("⤓"), t("Save this playlist to a file"));
    auto *btnPlNew = Style::iconButton(QString::fromUtf8("＋"), t("New playlist"));
    connect(btnPlOpen, &QPushButton::clicked, this, &ControlWindow::openPlaylistDialog);
    connect(btnPlSave, &QPushButton::clicked, this, &ControlWindow::savePlaylistFile);
    connect(btnPlNew, &QPushButton::clicked, this, &ControlWindow::newPlaylist);
    pv->addWidget(panelHead(t("Playlists"), nullptr, plBox, {btnPlOpen, btnPlSave, btnPlNew}));
    playlists_ = new PList(plBox);
    playlists_->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    playlists_->setDragEnabled(false);
    connect(playlists_, &QListWidget::itemClicked, this, [this](QListWidgetItem *it) {
        const QString id = it->data(Qt::UserRole).toString();
        if (plId_ != id || view_ != "playlist") {
            if (plId_ != id) itemIdx_ = -1;
            plId_ = id;
            st()["currentPlaylist"] = ss(id);
            view_ = "playlist";
            saveSoon();
            renderLibraries();
            renderPlaylists();
            renderItems();
            if (continuousOn()) renderSlides();
        }
    });
    connect(playlists_, &QListWidget::itemChanged, this, [this](QListWidgetItem *it) {
        const QString id = it->data(Qt::UserRole).toString();
        for (auto &p : pj::arr(st(), "playlists"))
            if (pj::str(p, "id") == id && !it->text().trimmed().isEmpty()) p["name"] = ss(it->text().trimmed());
        saveSoon();
    });
    auto deletePlaylist = [this](const QString &id) {
        Json &pls = pj::arr(st(), "playlists");
        QString name;
        for (auto &p : pls) if (pj::str(p, "id") == id) name = pj::str(p, "name");
        if (!ask(QString::fromUtf8("Delete the playlist “%1”?").arg(name))) return;
        for (auto i = pls.begin(); i != pls.end(); ++i) if (pj::str(*i, "id") == id) { pls.erase(i); break; }
        if (pls.empty()) pls.push_back({{"id", uid()}, {"name", ss(todayString())}, {"items", Json::array()}});
        if (plId_ == id) { plId_ = pj::str(pls[0], "id"); itemIdx_ = -1; }
        saveSoon();
        renderPlaylists();
        renderItems();
    };
    playlists_->onDelete = [this, deletePlaylist] { if (auto *it = playlists_->currentItem()) deletePlaylist(it->data(Qt::UserRole).toString()); };
    playlists_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(playlists_, &QWidget::customContextMenuRequested, this, [this, deletePlaylist](const QPoint &p) {
        QListWidgetItem *it = playlists_->itemAt(p);
        if (!it) return;
        QMenu m(this);
        m.addAction(t("Rename"), this, [this, it] { playlists_->editItem(it); });
        m.addAction(t("Save to a file…"), this, [this, it] {
            plId_ = it->data(Qt::UserRole).toString();
            savePlaylistFile();
        });
        m.addAction(t("Delete playlist"), this, [deletePlaylist, id = it->data(Qt::UserRole).toString()] { deletePlaylist(id); });
        m.exec(playlists_->viewport()->mapToGlobal(p));
    });
    // drop library songs/presentations onto a playlist
    playlists_->canDrop = [](const QMimeData *m, int row) { return row >= 0 && m->hasFormat("application/x-pillar-libitem"); };
    playlists_->onDrop = [this](const QMimeData *m, int row, bool) {
        const QString v = QString::fromUtf8(m->data("application/x-pillar-libitem"));
        const QString plId = playlists_->item(row)->data(Qt::UserRole).toString();
        Json it = v.startsWith("song:") ? Json{{"id", uid()}, {"type", "song"}, {"songId", ss(v.mid(5))}}
                                        : Json{{"id", uid()}, {"type", "pres"}, {"presId", ss(v.mid(5))}};
        it["title"] = ss(itemTitle(it));
        for (auto &pl : pj::arr(st(), "playlists"))
            if (pj::str(pl, "id") == plId) {
                pj::arr(pl, "items").push_back(it);
                Style::toast(this, t("Added") + QString::fromUtf8(" “") + pj::str(it, "title") + QString::fromUtf8("” → ") + pj::str(pl, "name"));
            }
        saveSoon();
        renderPlaylists();
        if (plId == plId_) renderItems();
    };
    pv->addWidget(playlists_, 1);

    // ----- items -----
    auto *itBox = new QWidget(leftSplit_);
    auto *iv = new QVBoxLayout(itBox);
    iv->setContentsMargins(0, 0, 0, 0);
    iv->setSpacing(0);
    auto *btnItemAdd = Style::iconButton(QString::fromUtf8("＋"), t("New presentation, or add the open item"));
    connect(btnItemAdd, &QPushButton::clicked, this, [this, btnItemAdd] {
        if (view_ == "playlist") return popNewMenu(btnItemAdd, "playlist");
        if (view_ == "lib:songs") return newSong();
        editPres(QString(), false, view_.startsWith("lib:") ? view_.mid(4) : QString());
    });
    iv->addWidget(panelHead(t("Items"), &itemCount_, itBox, {btnItemAdd}));
    libSearch_ = new QLineEdit(itBox);
    libSearch_->setPlaceholderText(t("Search songs and presentations…"));
    libSearch_->setClearButtonEnabled(true);
    libSearch_->hide();
    connect(libSearch_, &QLineEdit::textChanged, this, [this] { renderItems(); });
    connect(libSearch_, &QLineEdit::returnPressed, this, [this] {
        if (items_->count()) emit items_->itemClicked(items_->item(0));
    });
    libSearch_->installEventFilter(this);
    iv->addWidget(libSearch_);
    items_ = new PList(itBox);
    connect(items_, &QListWidget::itemClicked, this, [this](QListWidgetItem *li) {
        const QString k = li->data(Qt::UserRole + 1).toString(), id = li->data(Qt::UserRole).toString();
        if (view_ == "playlist") return openItem(items_->row(li));
        if (k == "song") openSong(id);
        else openPres(id);
    });
    connect(items_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *li) {
        if (view_ == "playlist") { openItem(items_->row(li)); goLive(0); return; }
        const QString k = li->data(Qt::UserRole + 1).toString(), id = li->data(Qt::UserRole).toString();
        if (k == "song") openSong(id);
        else openPres(id);
        goLive(0);
    });
    items_->onMove = [this](int from, int to) {
        if (view_ != "playlist") return;
        Json &items = pj::arr(*playlist(), "items");
        if (from < 0 || from >= int(items.size())) return;
        const QString selId = itemIdx_ >= 0 && itemIdx_ < int(items.size()) ? pj::str(items[itemIdx_], "id") : QString();
        Json moved = items[from];
        items.erase(items.begin() + from);
        if (from < to) --to;
        to = std::clamp(to, 0, int(items.size()));
        items.insert(items.begin() + to, moved);
        itemIdx_ = -1;
        for (int i = 0; i < int(items.size()); ++i) if (pj::str(items[i], "id") == selId) itemIdx_ = i;
        saveSoon();
        renderItems();
        if (contShowing() || (continuousOn() && itemIdx_ >= 0)) renderSlides();
    };
    items_->dragData = [this](QListWidgetItem *li) -> QMimeData * {
        auto *m = new QMimeData;
        if (view_ == "playlist") m->setData("application/x-pillar-row", QByteArray::number(items_->row(li)));
        else m->setData("application/x-pillar-libitem", (li->data(Qt::UserRole + 1).toString() + ":" + li->data(Qt::UserRole).toString()).toUtf8());
        return m;
    };
    items_->canDrop = [this](const QMimeData *m, int) { return view_ == "playlist" && m->hasFormat("application/x-pillar-libitem"); };
    items_->onDrop = [this](const QMimeData *m, int row, bool after) {
        const QString v = QString::fromUtf8(m->data("application/x-pillar-libitem"));
        Json it = v.startsWith("song:") ? Json{{"id", uid()}, {"type", "song"}, {"songId", ss(v.mid(5))}}
                                        : Json{{"id", uid()}, {"type", "pres"}, {"presId", ss(v.mid(5))}};
        it["title"] = ss(itemTitle(it));
        Json &items = pj::arr(*playlist(), "items");
        int at = row < 0 ? int(items.size()) : row + (after ? 1 : 0);
        items.insert(items.begin() + std::clamp(at, 0, int(items.size())), it);
        if (itemIdx_ >= at) ++itemIdx_;
        saveSoon();
        renderItems();
        renderPlaylists();
    };
    auto removeItem = [this](int i) {
        Json &items = pj::arr(*playlist(), "items");
        if (i < 0 || i >= int(items.size())) return;
        items.erase(items.begin() + i);
        if (itemIdx_ == i) itemIdx_ = -1;
        else if (itemIdx_ > i) --itemIdx_;
        saveSoon();
        renderItems();
        renderPlaylists();
        if (continuousOn() && itemIdx_ >= 0) renderSlides();
    };
    items_->onDelete = [this, removeItem] { if (view_ == "playlist" && items_->currentItem()) removeItem(items_->currentRow()); };
    items_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(items_, &QWidget::customContextMenuRequested, this, [this, removeItem](const QPoint &p) {
        QListWidgetItem *li = items_->itemAt(p);
        if (!li) return;
        QMenu m(this);
        const int row = items_->row(li);
        const QString k = li->data(Qt::UserRole + 1).toString(), id = li->data(Qt::UserRole).toString();
        if (view_ == "playlist") {
            m.addAction(QString::fromUtf8("▶  ") + t("Show"), this, [this, row] { openItem(row); goLive(0); });
            m.addAction(QString::fromUtf8("✎  ") + t("Edit…"), this, [this, row] { openItem(row); editCurrent(); });
            if (const Json *pl = playlist()) {
                const Json &its = pj::at(*pl, "items");
                if (row >= 0 && size_t(row) < its.size() && pj::str(its[size_t(row)], "type") == "media") {
                    const Json it = its[size_t(row)];
                    m.addAction(QString::fromUtf8("✨  ") + t("Upscale with AI…"), this, [this, it] {
                        upscaleMedia(pj::str(it, "path"), pj::str(it, "mediaType") == "video", pj::str(it, "title"));
                    });
                }
            }
            m.addSeparator();
            m.addAction(QString::fromUtf8("✕  ") + t("Remove from playlist"), this, [removeItem, row] { removeItem(row); });
        } else {
            m.addAction(QString::fromUtf8("＋  ") + t("Add to playlist"), this, [this, k, id] {
                if (k == "song") openSong(id);
                else openPres(id);
                addCurToPlaylist();
            });
            m.addAction(QString::fromUtf8("✎  ") + t("Edit…"), this, [this, k, id] {
                if (k == "song") editSong(id);
                else editPres(id, false);
            });
            m.addAction(t("Rename…"), this, [this, k, id] { renameLibItem(k, id); });
            m.addAction(QString::fromUtf8("⤒  ") + t("Export…"), this, [this, k, id] {
                Pack::Selection s;
                (k == "song" ? s.songs : s.presentations) << id;
                exportPack(s);
            });
            if (k == "pres") m.addAction(QString::fromUtf8("✕  ") + t("Delete presentation"), this, [this, id] { deletePres(id); });
            else m.addAction(QString::fromUtf8("✕  ") + t("Delete song"), this, [this, id] {
                if (!ask("Delete this song from the library?")) return;
                Json &songs = pj::arr(st(), "songs");
                for (auto i = songs.begin(); i != songs.end(); ++i) if (pj::str(*i, "id") == id) { songs.erase(i); break; }
                saveSoon();
                if (cur_.on && pj::str(*curItem(), "songId") == id) { cur_ = Cur(); slides_.clear(); renderSlides(); }
                renderLibraries();
                renderItems();
                renderSongList();
            });
        }
        m.exec(items_->viewport()->mapToGlobal(p));
    });
    iv->addWidget(items_, 1);

    // ----- media folders -----
    auto *fBox = new QWidget(leftSplit_);
    auto *fv = new QVBoxLayout(fBox);
    fv->setContentsMargins(0, 0, 0, 0);
    fv->setSpacing(0);
    auto *btnFolderNew = Style::iconButton(QString::fromUtf8("＋"), t("New media folder"));
    connect(btnFolderNew, &QPushButton::clicked, this, &ControlWindow::newFolder);
    fv->addWidget(panelHead(t("Media"), nullptr, fBox, {btnFolderNew}));
    folders_ = new PList(fBox);
    folders_->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    folders_->setDragEnabled(false);
    connect(folders_, &QListWidget::itemClicked, this, [this](QListWidgetItem *it) {
        folderId_ = it->data(Qt::UserRole).toString();
        setDrawer("media");
    });
    connect(folders_, &QListWidget::itemChanged, this, [this](QListWidgetItem *it) {
        if (Json *f = store().mediaFolder(ss(it->data(Qt::UserRole).toString())))
            if (!it->text().trimmed().isEmpty()) (*f)["name"] = ss(it->text().trimmed());
        saveSoon();
    });
    auto deleteFolder = [this](const QString &id) {
        Json &m = pj::arr(st(), "media");
        for (auto i = m.begin(); i != m.end(); ++i) {
            if (pj::str(*i, "id") != id) continue;
            if (!ask(QString::fromUtf8("Delete the media folder “%1”? The files stay on your computer.").arg(pj::str(*i, "name")))) return;
            m.erase(i);
            break;
        }
        saveSoon();
        if (folderId_ == id) folderId_ = m.empty() ? QString() : pj::str(m[0], "id");
        renderFolders();
        renderMedia();
    };
    folders_->onDelete = [this, deleteFolder] { if (auto *it = folders_->currentItem()) deleteFolder(it->data(Qt::UserRole).toString()); };
    folders_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(folders_, &QWidget::customContextMenuRequested, this, [this, deleteFolder](const QPoint &p) {
        QListWidgetItem *it = folders_->itemAt(p);
        if (!it) return;
        QMenu m(this);
        m.addAction(t("Rename"), this, [this, it] { folders_->editItem(it); });
        m.addAction(t("Delete folder"), this, [deleteFolder, id = it->data(Qt::UserRole).toString()] { deleteFolder(id); });
        m.exec(folders_->viewport()->mapToGlobal(p));
    });
    folders_->canDrop = [](const QMimeData *m, int) { return m->hasUrls(); };
    folders_->onDrop = [this](const QMimeData *m, int row, bool) {
        QStringList paths;
        for (const QUrl &u : m->urls()) if (u.isLocalFile()) paths << u.toLocalFile();
        Json *f = row >= 0 ? store().mediaFolder(ss(folders_->item(row)->data(Qt::UserRole).toString())) : folder();
        addPathsToFolder(paths, f);
    };
    fv->addWidget(folders_, 1);

    leftSplit_->addWidget(libBox);
    leftSplit_->addWidget(plBox);
    leftSplit_->addWidget(itBox);
    leftSplit_->addWidget(fBox);
    leftSplit_->setStretchFactor(2, 1);
    leftSplit_->setSizes({110, 150, 400, 130});
    v->addWidget(leftSplit_);
    return w;
}

// ----- lists -----
void ControlWindow::renderLibraries() {
    if (!libraries_) return;
    QSignalBlocker b(libraries_);
    libraries_->clear();
    auto add = [&](const QString &id, const QString &icon, const QString &name, int n) {
        auto *it = new QListWidgetItem(icon + "  " + name + "   (" + countTag(n) + ")");
        it->setData(Qt::UserRole, id);
        if (id != "songs") {
            it->setText(name);
            it->setToolTip(QString("%1 · %2").arg(name).arg(n));
            it->setFlags(it->flags() | Qt::ItemIsEditable);
            it->setIcon(QIcon());
        }
        libraries_->addItem(it);
        if (view_ == "lib:" + id) libraries_->setCurrentItem(it);
    };
    add("songs", QString::fromUtf8("♪"), t("Songs"), int(pj::at(st(), "songs").size()));
    for (const auto &l : pj::at(st(), "libraries")) {
        int n = 0;
        for (const auto &p : pj::at(st(), "presentations")) if (pj::str(p, "libId") == pj::str(l, "id")) ++n;
        add(pj::str(l, "id"), QString::fromUtf8("▭"), pj::str(l, "name"), n);
    }
    if (!view_.startsWith("lib:")) libraries_->clearSelection();
}

void ControlWindow::renderPlaylists() {
    if (!playlists_) return;
    QSignalBlocker b(playlists_);
    playlists_->clear();
    for (const auto &p : pj::at(st(), "playlists")) {
        auto *it = new QListWidgetItem(pj::str(p, "name"));
        it->setData(Qt::UserRole, pj::str(p, "id"));
        it->setToolTip(QString("%1 · %2 %3").arg(pj::str(p, "name")).arg(pj::at(p, "items").size()).arg(t("items")));
        it->setFlags(it->flags() | Qt::ItemIsEditable);
        playlists_->addItem(it);
        if (pj::str(p, "id") == plId_ && view_ == "playlist") playlists_->setCurrentItem(it);
    }
    if (view_ != "playlist") playlists_->clearSelection();
}

void ControlWindow::renderItems() {
    if (!items_) return;
    QSignalBlocker b(items_);
    items_->clear();
    static const QHash<QString, QString> tag = {{"bible", "Bible"}, {"song", "Song"}, {"text", "Text"}, {"media", "Media"}, {"pres", "Presentation"}};
    static const QHash<QString, QString> icon = {{"bible", QString::fromUtf8("📖")}, {"song", QString::fromUtf8("♪")}, {"text", "T"},
                                                 {"media", QString::fromUtf8("🖼")}, {"pres", QString::fromUtf8("▭")}};
    if (view_ == "playlist") {
        libSearch_->hide();
        Json *pl = playlist();
        const Json &items = pj::at(*pl, "items");
        itemCount_->setText(t(QString("%1 item%2").arg(items.size()).arg(items.size() == 1 ? "" : "s")).toUpper());
        items_->setDragDropMode(QAbstractItemView::DragDrop);
        for (int i = 0; i < int(items.size()); ++i) {
            const Json &it = items[i];
            const QString type = pj::str(it, "type");
            auto *li = new QListWidgetItem(icon.value(type, QString::fromUtf8("•")) + "   " + itemTitle(it));
            li->setData(Qt::UserRole, pj::str(it, "id"));
            li->setData(Qt::UserRole + 1, type);
            li->setToolTip(t(tag.value(type)));
            items_->addItem(li);
            if (i == itemIdx_) items_->setCurrentItem(li);
        }
        if (items.empty()) {
            auto *li = new QListWidgetItem(t("This playlist is empty. Add songs, Bible passages or media."));
            li->setFlags(Qt::NoItemFlags);
            li->setForeground(QColor("#8d939c"));
            items_->addItem(li);
        }
        markLive();
        return;
    }
    // a library or the search
    const bool search = view_ == "search";
    libSearch_->setVisible(search);
    struct E { QString kind, id, title, tag; };
    std::vector<E> list;
    if (search) {
        const QString q = libSearch_->text().trimmed().toLower();
        auto hit = [&](std::initializer_list<QString> f) {
            if (q.isEmpty()) return true;
            for (const QString &x : f) if (x.toLower().contains(q)) return true;
            return false;
        };
        for (const auto &s : pj::at(st(), "songs"))
            if (hit({pj::str(s, "title"), pj::str(s, "author"), pj::str(s, "lyrics")})) list.push_back({"song", pj::str(s, "id"), pj::str(s, "title"), t("Song")});
        for (const auto &p : pj::at(st(), "presentations"))
            if (hit({pj::str(p, "title"), pj::str(p, "text")})) list.push_back({"pres", pj::str(p, "id"), pj::str(p, "title"), libName(pj::str(p, "libId"))});
        itemCount_->setText(t("Search").toUpper());
    } else {
        const QString lib = view_.mid(4);
        if (lib == "songs")
            for (const auto &s : pj::at(st(), "songs")) list.push_back({"song", pj::str(s, "id"), pj::str(s, "title"), pj::str(s, "author")});
        else
            for (const auto &p : pj::at(st(), "presentations"))
                if (pj::str(p, "libId") == lib) list.push_back({"pres", pj::str(p, "id"), pj::str(p, "title"), QString()});
        itemCount_->setText((libName(lib) + QString::fromUtf8(" · ") + QString::number(list.size())).toUpper());
    }
    std::sort(list.begin(), list.end(), [](const E &a, const E &b) { return QString::localeAwareCompare(a.title, b.title) < 0; });
    items_->setDragDropMode(QAbstractItemView::DragOnly);
    for (const E &e : list) {
        auto *li = new QListWidgetItem((e.kind == "song" ? QString::fromUtf8("♪") : QString::fromUtf8("▭")) + "   " + e.title);
        li->setData(Qt::UserRole, e.id);
        li->setData(Qt::UserRole + 1, e.kind);
        li->setToolTip(e.tag);
        items_->addItem(li);
        if (cur_.on && cur_.key == e.kind + ":" + e.id) items_->setCurrentItem(li);
    }
    if (list.empty()) {
        auto *li = new QListWidgetItem(t(search ? "Nothing found." : view_ == "lib:songs" ? "No songs yet." : QString::fromUtf8("No presentations yet. Click ＋ to make one.")));
        li->setFlags(Qt::NoItemFlags);
        li->setForeground(QColor("#8d939c"));
        items_->addItem(li);
    }
}

void ControlWindow::renderFolders() {
    if (!folders_) return;
    QSignalBlocker b(folders_);
    folders_->clear();
    for (const auto &f : pj::at(st(), "media")) {
        auto *it = new QListWidgetItem(pj::str(f, "name"));
        it->setData(Qt::UserRole, pj::str(f, "id"));
        it->setToolTip(QString("%1 · %2").arg(pj::str(f, "name")).arg(pj::at(f, "files").size()));
        it->setFlags(it->flags() | Qt::ItemIsEditable);
        folders_->addItem(it);
        if (pj::str(f, "id") == folderId_ && drawer_ == "media") folders_->setCurrentItem(it);
    }
}

void ControlWindow::popNewMenu(QWidget *anchor, const QString &where) {
    QMenu m(this);
    const bool toPl = where == "playlist";
    if (toPl && cur_.on && itemIdx_ < 0) {
        m.addAction(QString(QString::fromUtf8("＋  ") + t("Add") + QString::fromUtf8(" “") + cur_.title + QString::fromUtf8("” ") + t("to playlist")).replace('&', "&&"), this,
                    &ControlWindow::addCurToPlaylist);
        m.addSeparator();
    }
    m.addAction(QString::fromUtf8("▭  ") + t("New Presentation") + "\tCtrl+N", this, [this, toPl] { editPres(QString(), toPl); });
    m.addAction(QString::fromUtf8("♪  ") + t("New Song"), this, [this] { newSong(); });
    m.addAction(QString::fromUtf8("⤓  ") + t("Import songs (ChordPro or text)…"), this, &ControlWindow::importSongs);
    m.addAction(QString::fromUtf8("⤓  ") + t("Import from ProPresenter…"), this, &ControlWindow::importProPresenter);
    if (where == "library") {
        m.addSeparator();
        m.addAction(QString::fromUtf8("📚  ") + t("New Library"), this, &ControlWindow::newLibrary);
        m.addAction(QString::fromUtf8("▤  ") + t("New Playlist"), this, &ControlWindow::newPlaylist);
    }
    m.exec(anchor->mapToGlobal(QPoint(0, anchor->height())));
}

void ControlWindow::newPlaylist() {
    Json pl = {{"id", uid()}, {"name", ss(todayString())}, {"items", Json::array()}};
    pj::arr(st(), "playlists").push_back(pl);
    plId_ = pj::str(pl, "id");
    itemIdx_ = -1;
    view_ = "playlist";
    saveSoon();
    renderLibraries();
    renderPlaylists();
    renderItems();
    if (auto *it = playlists_->currentItem()) playlists_->editItem(it);
}

void ControlWindow::newFolder() {
    Json f = {{"id", uid()}, {"name", ss(t("New folder"))}, {"mode", "foreground"}, {"loop", false}, {"files", Json::array()}};
    pj::arr(st(), "media").push_back(f);
    folderId_ = pj::str(f, "id");
    saveSoon();
    setDrawer("media");
    if (auto *it = folders_->currentItem()) folders_->editItem(it);
}

void ControlWindow::newLibrary() {
    Json l = {{"id", uid()}, {"name", ss(t("New library"))}};
    pj::arr(st(), "libraries").push_back(l);
    view_ = "lib:" + pj::str(l, "id");
    saveSoon();
    renderLibraries();
    renderPlaylists();
    renderItems();
    if (auto *it = libraries_->currentItem()) libraries_->editItem(it);
}

void ControlWindow::deleteLibrary(const QString &id) {
    Json &libs = pj::arr(st(), "libraries");
    QString name;
    for (const auto &l : libs) if (pj::str(l, "id") == id) name = pj::str(l, "name");
    int n = 0;
    for (const auto &p : pj::at(st(), "presentations")) if (pj::str(p, "libId") == id) ++n;
    if (!ask(n ? QString::fromUtf8("Delete the library “%1” and its %2 presentation%3?").arg(name).arg(n).arg(n == 1 ? "" : "s")
               : QString::fromUtf8("Delete the library “%1”?").arg(name)))
        return;
    QSet<QString> gone;
    Json &pres = pj::arr(st(), "presentations");
    for (auto i = pres.begin(); i != pres.end();) {
        if (pj::str(*i, "libId") == id) { gone.insert(pj::str(*i, "id")); i = pres.erase(i); }
        else ++i;
    }
    for (auto i = libs.begin(); i != libs.end(); ++i) if (pj::str(*i, "id") == id) { libs.erase(i); break; }
    for (auto &pl : pj::arr(st(), "playlists")) {
        Json &items = pj::arr(pl, "items");
        for (auto i = items.begin(); i != items.end();) {
            if (pj::str(*i, "type") == "pres" && gone.contains(pj::str(*i, "presId"))) i = items.erase(i);
            else ++i;
        }
    }
    if (view_ == "lib:" + id) view_ = "playlist";
    saveSoon();
    renderLibraries();
    renderPlaylists();
    renderItems();
}

void ControlWindow::deletePres(const QString &id) {
    Json *p = findPres(id);
    if (!p || !ask(QString::fromUtf8("Delete the presentation “%1”? It will also be removed from playlists.").arg(pj::str(*p, "title")))) return;
    Json &pres = pj::arr(st(), "presentations");
    for (auto i = pres.begin(); i != pres.end(); ++i) if (pj::str(*i, "id") == id) { pres.erase(i); break; }
    for (auto &pl : pj::arr(st(), "playlists")) {
        Json &items = pj::arr(pl, "items");
        for (auto i = items.begin(); i != items.end();) {
            if (pj::str(*i, "type") == "pres" && pj::str(*i, "presId") == id) i = items.erase(i);
            else ++i;
        }
    }
    if (cur_.on && pj::str(*curItem(), "presId") == id) { cur_ = Cur(); slides_.clear(); itemIdx_ = -1; }
    saveSoon();
    renderLibraries();
    renderPlaylists();
    renderItems();
    renderSlides();
}

void ControlWindow::openLibSearch() {
    view_ = "search";
    renderLibraries();
    renderPlaylists();
    renderItems();
    libSearch_->setFocus();
    libSearch_->selectAll();
}

// ----- songs & presentations -----
void ControlWindow::openSong(const QString &id) {
    Json *s = findSong(id);
    if (!s) return;
    openAdhoc({{"type", "song"}, {"songId", ss(id)}, {"title", pj::at(*s, "title")}}, "song:" + id, pj::str(*s, "title"), pj::str(*s, "author"));
    renderSongList();
}

void ControlWindow::openPres(const QString &id) {
    Json *p = findPres(id);
    if (!p) return;
    openAdhoc({{"type", "pres"}, {"presId", ss(id)}, {"title", pj::at(*p, "title")}}, "pres:" + id, pj::str(*p, "title"), libName(pj::str(*p, "libId")));
}

void ControlWindow::newSong() {
    // A new song starts like a new presentation: one blank slide in the default theme, nothing to fill in
    // first (right-click the slide ▸ Edit slide… or F2 to type words; right-click the song ▸ Rename…)
    QSet<QString> titles;
    for (const auto &x : pj::at(st(), "songs")) titles.insert(pj::str(x, "title"));
    QString title = t("Untitled song");
    for (int n = 2; titles.contains(title); ++n) title = t("Untitled song") + QString(" %1").arg(n);
    const QString sid = qs(uid());
    pj::arr(st(), "songs").push_back({{"id", ss(sid)}, {"title", ss(title)}, {"author", ""}, {"lyrics", "[Verse 1]\n@blank"}});
    saveSoon();
    openSong(sid);
    renderSongList();
    renderLibraries();
    if (view_ != "playlist") renderItems();
    Style::toast(this, t("New song: right-click the slide and choose Edit slide… (F2) to type the words"));
}

void ControlWindow::renameLibItem(const QString &kind, const QString &id) {
    Json *o = kind == "song" ? findSong(id) : findPres(id);
    if (!o) return;
    bool ok = false;
    const QString name = QInputDialog::getText(this, t("Rename"), t(kind == "song" ? "Song title" : "Presentation name"), QLineEdit::Normal,
                                               pj::str(*o, "title"), &ok).trimmed();
    if (!ok || name.isEmpty()) return;
    (*o)["title"] = ss(name);
    for (auto &pl : pj::arr(st(), "playlists"))   // playlist entries show the same name
        for (auto &it : pj::arr(pl, "items"))
            if ((kind == "song" && pj::str(it, "songId") == id) || (kind == "pres" && pj::str(it, "presId") == id)) it["title"] = ss(name);
    saveSoon();
    if (cur_.on) {
        Json *it = curItem();
        if (it && ((kind == "song" && pj::str(*it, "songId") == id) || (kind == "pres" && pj::str(*it, "presId") == id))) {
            cur_.title = name;
            rebuildCur();
        }
    }
    renderLibraries();
    renderPlaylists();
    renderItems();
    renderSongList();
}

void ControlWindow::editSong(const QString &id) {
    Json *s = id.isEmpty() ? nullptr : findSong(id);
    Json song = s ? *s : Json{{"title", ""}, {"author", ""}, {"lyrics", ""}};
    auto r = Dialogs::editSong(this, song, !s);
    if (r.remove && s) {
        if (!ask("Delete this song from the library?")) return;
        Json &songs = pj::arr(st(), "songs");
        for (auto i = songs.begin(); i != songs.end(); ++i) if (pj::str(*i, "id") == id) { songs.erase(i); break; }
        saveSoon();
        if (cur_.on && pj::str(*curItem(), "songId") == id) { cur_ = Cur(); slides_.clear(); renderSlides(); }
        renderSongList();
        renderLibraries();
        renderItems();
        return;
    }
    if (!r.ok) return;
    QString sid = id;
    if (s) {
        for (auto it = r.data.begin(); it != r.data.end(); ++it) (*s)[it.key()] = it.value();
    } else {
        sid = qs(uid());
        Json n = r.data;
        n["id"] = ss(sid);
        pj::arr(st(), "songs").push_back(n);
    }
    saveSoon();
    if (cur_.on && pj::str(*curItem(), "songId") == sid) {
        rebuildCur();
        renderItems();
    } else openSong(sid);
    renderSongList();
    renderLibraries();
    if (view_ != "playlist") renderItems();
}

void ControlWindow::editPres(const QString &presId, bool toPlaylist, const QString &libIdHint) {
    Json *p = presId.isEmpty() ? nullptr : findPres(presId);
    Json &libs = pj::arr(st(), "libraries");
    if (libs.empty()) libs.push_back({{"id", uid()}, {"name", "Presentations"}});
    std::vector<std::pair<QString, QString>> libList;
    for (const auto &l : libs) libList.push_back({pj::str(l, "id"), pj::str(l, "name")});
    QString lib = p ? pj::str(*p, "libId") : !libIdHint.isEmpty() ? libIdHint
                                         : (view_.startsWith("lib:") && view_ != "lib:songs") ? view_.mid(4) : pj::str(libs[0], "id");
    if (!p) {
        // A new presentation starts empty, with one blank slide, ready for pictures, videos and scripture
        // (dragged onto it, or ＋ Add to current presentation in the Bible); right-click ▸ Rename names it
        QSet<QString> titles;
        for (const auto &x : pj::at(st(), "presentations")) titles.insert(pj::str(x, "title"));
        QString title = t("Untitled presentation");
        for (int n = 2; titles.contains(title); ++n) title = t("Untitled presentation") + QString(" %1").arg(n);
        bool libOk = false;
        for (const auto &l : libs) libOk |= pj::str(l, "id") == lib;
        if (!libOk) lib = pj::str(libs[0], "id");
        Json np = {{"id", uid()}, {"libId", ss(lib)}, {"title", ss(title)}, {"text", "@blank"}};
        pj::arr(st(), "presentations").push_back(np);
        saveSoon();
        renderLibraries();
        if (toPlaylist) {
            Json *pl = playlist();
            pj::arr(*pl, "items").push_back({{"id", uid()}, {"type", "pres"}, {"presId", np["id"]}, {"title", ss(title)}});
            saveSoon();
            view_ = "playlist";
            renderPlaylists();
            openItem(int(pj::at(*pl, "items").size()) - 1);
            renderSlides();
        } else {
            view_ = "lib:" + lib;
            renderLibraries();
            renderPlaylists();
            openPres(pj::str(np, "id"));
            renderItems();
        }
        // the Bible's ＋ Add to current presentation goes to it
        presTarget_ = {{"type", "pres"}, {"presId", np["id"]}};
        scriptureAt_ = -1;
        if (!biblePanel_->isHidden()) paintBibleAdd();
        Style::toast(this, t("New presentation: drag pictures or videos onto it, or add scripture from the Bible"));
        return;
    }
    auto r = Dialogs::editText(this, t(p ? "Presentation" : "New presentation"), p ? pj::str(*p, "title") : QString(), p ? pj::str(*p, "text") : QString(),
                               libList, lib, p != nullptr, t(!p && toPlaylist ? "Save and add to playlist" : "Save"));
    if (r.remove && p) return deletePres(presId);
    if (!r.ok) return;
    const QString title = r.title.isEmpty() ? t("Untitled presentation") : r.title;
    const QString libId = r.libId.isEmpty() ? pj::str(libs[0], "id") : r.libId;
    if (p) {
        (*p)["title"] = ss(title);
        (*p)["text"] = ss(r.text);
        (*p)["libId"] = ss(libId);
        saveSoon();
        if (cur_.on && pj::str(*curItem(), "presId") == presId) { cur_.title = title; rebuildCur(); }
        renderLibraries();
        renderItems();
        return;
    }
    Json np = {{"id", uid()}, {"libId", ss(libId)}, {"title", ss(title)}, {"text", ss(r.text)}};
    pj::arr(st(), "presentations").push_back(np);
    saveSoon();
    renderLibraries();
    if (toPlaylist) {
        Json *pl = playlist();
        pj::arr(*pl, "items").push_back({{"id", uid()}, {"type", "pres"}, {"presId", np["id"]}, {"title", ss(title)}});
        saveSoon();
        view_ = "playlist";
        renderPlaylists();
        openItem(int(pj::at(*pl, "items").size()) - 1);
        renderSlides();
    } else {
        view_ = "lib:" + libId;
        renderLibraries();
        renderPlaylists();
        openPres(pj::str(np, "id"));
        renderItems();
    }
}

void ControlWindow::editText(const QString &plItemId) {
    Json *item = nullptr;
    for (auto &pl : pj::arr(st(), "playlists"))
        for (auto &it : pj::arr(pl, "items"))
            if (pj::str(it, "id") == plItemId) item = &it;
    if (!item) {
        if (cur_.on && pj::str(cur_.adhoc, "type") == "text" && cur_.itemId.isEmpty()) item = &cur_.adhoc;
        else return editPres(QString(), view_ == "playlist");
    }
    auto r = Dialogs::editText(this, t("Text slides"), pj::str(*item, "title"), pj::str(*item, "text"), {}, QString(), false, t("Save"));
    if (!r.ok) return;
    (*item)["title"] = ss(r.title.isEmpty() ? "Text" : r.title);
    (*item)["text"] = ss(r.text);
    saveSoon();
    cur_.title = pj::str(*item, "title");
    rebuildCur();
    renderItems();
}

void ControlWindow::editCurrent() {
    Json *it = curItem();
    if (!it) { toast("Open a song or text item to edit it."); return; }
    const QString type = pj::str(*it, "type");
    if (type == "song") return editSong(pj::str(*it, "songId"));
    if (type == "text") return editText(pj::str(*it, "id"));
    if (type == "pres") return editPres(pj::str(*it, "presId"), false);
    toast("Only songs and presentations can be edited.");
}

void ControlWindow::importSongs() {
    const QStringList picked = QFileDialog::getOpenFileNames(this, t("Import songs"), QString(),
                                                             "Songs (ChordPro, text, ProPresenter) (*.cho *.chopro *.chordpro *.crd *.pro *.txt *.pro6 *.pro5 *.proBundle);;All files (*)");
    if (picked.isEmpty()) return;
    // ProPresenter's files (.pro is also a ChordPro name: told apart by what's inside)
    QStringList files, pro;
    for (const QString &f : picked) (ProPresenter::isProPresenterFile(f) ? pro : files) << f;
    if (!pro.isEmpty()) importProPresenterFiles(pro);
    if (files.isEmpty()) return;
    int n = 0;
    QString last;
    for (const QString &f : files) {
        QFile file(f);
        if (!file.open(QIODevice::ReadOnly)) continue;
        QString text = QString::fromUtf8(file.readAll());
        if (text.startsWith(QChar(0xFEFF))) text.remove(0, 1);
        Json song = Slides::parseChordPro(text, QFileInfo(f).fileName());
        if (pj::str(song, "lyrics").trimmed().isEmpty()) continue;
        last = qs(uid());
        song["id"] = ss(last);
        pj::arr(st(), "songs").push_back(song);
        ++n;
    }
    saveSoon();
    renderSongList();
    renderLibraries();
    if (view_ == "lib:songs") renderItems();
    if (!last.isEmpty()) openSong(last);
    Style::toast(this, t("Imported songs") + QString(": %1").arg(n));
}

// ----- ProPresenter -----
void ControlWindow::importProPresenter() {
    const QStringList files = QFileDialog::getOpenFileNames(
        this, t("Import from ProPresenter"), QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),
        "ProPresenter (*.pro *.pro6 *.pro5 *.proBundle);;All files (*)");
    if (!files.isEmpty()) importProPresenterFiles(files);
}

void ControlWindow::importProPresenterFiles(const QStringList &files) {
    // Songs (only words) go to Songs; presentations with pictures or videos go to the library that's
    // open, or a "ProPresenter" library. A bundle's media is unpacked into Pillar's data folder.
    QString libId = (view_.startsWith("lib:") && view_ != "lib:songs") ? view_.mid(4) : QString();
    if (!libId.isEmpty() && !pj::at(st(), "libraries").is_array()) libId.clear();
    bool libFound = false;
    for (const auto &l : pj::at(st(), "libraries")) libFound |= pj::str(l, "id") == libId;
    if (!libFound) libId.clear();
    auto presLibrary = [&]() {
        if (!libId.isEmpty()) return libId;
        for (const auto &l : pj::at(st(), "libraries"))
            if (pj::str(l, "name") == "ProPresenter") return libId = pj::str(l, "id");
        Json lib = {{"id", uid()}, {"name", "ProPresenter"}};
        pj::arr(st(), "libraries").push_back(lib);
        return libId = pj::str(lib, "id");
    };
    int songs = 0, pres = 0, missing = 0;
    QStringList failed;
    QString lastSong, lastPres;
    const QString mediaRoot = QDir(Store::dataDir()).filePath("ProPresenter media");
    for (const QString &f : files) {
        QString unpack = QDir(mediaRoot).filePath(QFileInfo(f).completeBaseName());
        for (int k = 2; QFileInfo::exists(unpack); ++k) unpack = QDir(mediaRoot).filePath(QFileInfo(f).completeBaseName() + QString(" %1").arg(k));
        QList<ProPresenter::Document> docs;
        QString err;
        if (!ProPresenter::readFile(f, unpack, &docs, &err)) {
            failed << QFileInfo(f).fileName();
            continue;
        }
        for (const ProPresenter::Document &d : docs) {
            missing += int(d.missingMedia.size());
            const QString id = qs(uid());
            if (d.song) {
                Json song = {{"id", ss(id)}, {"title", ss(d.title)}, {"author", ss(d.author)}, {"copyright", ss(d.copyright)},
                             {"ccli", ss(d.ccli)}, {"lyrics", ss(d.text.isEmpty() ? QString("@blank") : d.text)}};
                if (!d.arrangement.isEmpty()) song["arrangement"] = ss(d.arrangement);
                pj::arr(st(), "songs").push_back(song);
                lastSong = id;
                ++songs;
            } else {
                pj::arr(st(), "presentations").push_back({{"id", ss(id)}, {"libId", ss(presLibrary())}, {"title", ss(d.title)}, {"text", ss(d.text)}});
                lastPres = id;
                ++pres;
            }
        }
    }
    saveSoon();
    renderSongList();
    renderLibraries();
    if (!lastPres.isEmpty()) {
        view_ = "lib:" + libId;
        renderLibraries();
        renderPlaylists();
        openPres(lastPres);
        renderItems();
    } else if (!lastSong.isEmpty()) {
        if (view_ == "lib:songs") renderItems();
        openSong(lastSong);
    }
    QStringList msg;
    if (songs || pres)
        msg << t("Imported from ProPresenter") + QString(": ") + QString::fromUtf8("♪ %1  ·  ▭ %2").arg(songs).arg(pres);
    if (missing) msg << t("Pictures or videos not found on this computer") + QString(": %1").arg(missing);
    if (!failed.isEmpty()) msg << t("Not a ProPresenter document") + ": " + failed.join(", ");
    Style::toast(this, msg.join("\n"));
}

// ----- playlist files -----
void ControlWindow::savePlaylistFile() {
    Json *pl = playlist();
    QSet<QString> songIds, presIds;
    for (const auto &i : pj::at(*pl, "items")) {
        if (pj::str(i, "type") == "song") songIds.insert(pj::str(i, "songId"));
        if (pj::str(i, "type") == "pres") presIds.insert(pj::str(i, "presId"));
    }
    Json songs = Json::array(), presentations = Json::array(), libraries = Json::array();
    for (const auto &s : pj::at(st(), "songs")) if (songIds.contains(pj::str(s, "id"))) songs.push_back(s);
    QSet<QString> libIds;
    for (const auto &p : pj::at(st(), "presentations"))
        if (presIds.contains(pj::str(p, "id"))) { presentations.push_back(p); libIds.insert(pj::str(p, "libId")); }
    for (const auto &l : pj::at(st(), "libraries")) if (libIds.contains(pj::str(l, "id"))) libraries.push_back(l);
    Json d = {{"app", "Pillar"}, {"version", 3}, {"playlist", *pl}, {"songs", songs}, {"presentations", presentations}, {"libraries", libraries}};
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    QString name = pj::str(*pl, "name");
    name.replace(QRegularExpression("[\\\\/:*?\"<>|]"), "-");
    const QString f = QFileDialog::getSaveFileName(this, t("Save playlist"), dir + "/" + name + ".pillar", "Pillar playlist (*.pillar)");
    if (f.isEmpty()) return;
    QSaveFile out(f);
    if (!out.open(QIODevice::WriteOnly)) { toast("Could not save the playlist."); return; }
    out.write(QByteArray::fromStdString(d.dump(2)));
    if (out.commit()) toast("Playlist saved");
    else toast("Could not save the playlist.");
}

void ControlWindow::openPlaylistDialog() {
    const QString f = QFileDialog::getOpenFileName(this, t("Open playlist"), QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),
                                                   "Pillar playlist (*.pillar *.pulpit);;All files (*)");
    if (!f.isEmpty()) openPlaylistFile(f);
}

void ControlWindow::openPlaylistFile(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) { toast("Could not open the playlist."); return; }
    Json d = Json::parse(file.readAll().toStdString(), nullptr, false);
    if (d.is_discarded() || !d.is_object()) { toast("That file isn't a Pillar playlist."); return; }
    for (const auto &s : pj::at(d, "songs")) if (!findSong(pj::str(s, "id"))) pj::arr(st(), "songs").push_back(s);
    Json &libs = pj::arr(st(), "libraries");
    for (const auto &l : pj::at(d, "libraries")) {
        bool have = false;
        for (const auto &x : libs) if (pj::str(x, "id") == pj::str(l, "id")) have = true;
        if (!have) libs.push_back(l);
    }
    if (libs.empty()) libs.push_back({{"id", uid()}, {"name", "Presentations"}});
    for (const auto &p : pj::at(d, "presentations")) {
        if (findPres(pj::str(p, "id"))) continue;
        Json np = p;
        bool libOk = false;
        for (const auto &x : libs) if (pj::str(x, "id") == pj::str(p, "libId")) libOk = true;
        if (!libOk) np["libId"] = libs[0]["id"];
        pj::arr(st(), "presentations").push_back(np);
    }
    Json pl;
    if (pj::at(d, "playlist").is_object()) {
        pl = d["playlist"];
        pl["id"] = uid();
    } else {
        pl = {{"id", uid()}, {"name", "Imported service"}, {"items", pj::at(d, "schedule").is_array() ? d["schedule"] : Json::array()}};
        for (auto &i : pl["items"]) if (!pj::truthy(pj::at(i, "id"))) i["id"] = uid();
    }
    pj::arr(st(), "playlists").push_back(pl);
    plId_ = pj::str(pl, "id");
    itemIdx_ = -1;
    view_ = "playlist";
    saveSoon();
    renderLibraries();
    renderPlaylists();
    renderItems();
    Style::toast(this, t("Opened") + QString::fromUtf8(" “") + pj::str(pl, "name") + QString::fromUtf8("”"));
}

// ----- media drawer -----
QWidget *ControlWindow::buildDrawer() {
    auto *w = new QWidget(this);
    w->setMinimumHeight(120);
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    auto *tabs = new QWidget(w);
    tabs->setStyleSheet("background:#1b1e23;");
    auto *tl = new QHBoxLayout(tabs);
    tl->setContentsMargins(8, 3, 8, 3);
    tabMedia_ = Style::button(t("Media"), QString(), tabs);
    tabSongs_ = Style::button(t("Songs"), QString(), tabs);
    tabMedia_->setCheckable(true);
    tabSongs_->setCheckable(true);
    connect(tabMedia_, &QPushButton::clicked, this, [this] { setDrawer("media"); });
    connect(tabSongs_, &QPushButton::clicked, this, [this] { setDrawer("songs"); });
    tl->addWidget(tabMedia_);
    tl->addWidget(tabSongs_);
    tl->addStretch(1);
    drawerTools_ = new QWidget(tabs);
    drawerToolsLayout_ = new QHBoxLayout(drawerTools_);
    drawerToolsLayout_->setContentsMargins(0, 0, 0, 0);
    tl->addWidget(drawerTools_);
    auto *sz = new QLabel(t("Size"), tabs);
    sz->setProperty("hint", true);
    mediaZoom_ = new QSlider(Qt::Horizontal, tabs);
    mediaZoom_->setRange(110, 360);
    mediaZoom_->setValue(int(pj::num(S(), "mediaZoom", 170)));
    mediaZoom_->setFixedWidth(110);
    connect(mediaZoom_, &QSlider::valueChanged, this, [this](int v) {
        S()["mediaZoom"] = v;
        saveSoon();
        renderMedia();
    });
    tl->addSpacing(8);
    tl->addWidget(sz);
    tl->addWidget(mediaZoom_);
    v->addWidget(tabs);

    drawerStack_ = new QStackedWidget(w);
    mediaGrid_ = new MediaBin(drawerStack_);
    mediaGrid_->setViewMode(QListView::IconMode);
    mediaGrid_->setResizeMode(QListView::Adjust);
    mediaGrid_->setMovement(QListView::Static);
    mediaGrid_->setSpacing(6);
    mediaGrid_->setWordWrap(true);
    mediaGrid_->setDragEnabled(true);
    mediaGrid_->setDragDropMode(QAbstractItemView::DragOnly);
    mediaGrid_->setSelectionMode(QAbstractItemView::SingleSelection);
    mediaGrid_->setContextMenuPolicy(Qt::CustomContextMenu);
    mediaGrid_->setStyleSheet("QListWidget { background:#14161a; } QListWidget::item { color:#c3c7ce; border-radius:6px; }");
    connect(mediaGrid_, &QListWidget::itemClicked, this, [this](QListWidgetItem *li) {
        Json *fld = nullptr;
        if (Json *m = findMediaFile(li->data(Qt::UserRole).toString(), &fld)) triggerMedia(*m, *fld);
    });
    connect(mediaGrid_, &QWidget::customContextMenuRequested, this, [this](const QPoint &p) {
        if (QListWidgetItem *li = mediaGrid_->itemAt(p)) mediaContextMenu(li->data(Qt::UserRole).toString(), mediaGrid_->viewport()->mapToGlobal(p));
    });
    drawerStack_->addWidget(mediaGrid_);
    connect(&VideoThumbs::instance(), &VideoThumbs::ready, this, [this] {
        static QTimer *t = nullptr;
        if (!t) {
            t = new QTimer(this);
            t->setSingleShot(true);
            t->setInterval(200);
            connect(t, &QTimer::timeout, this, [this] { if (drawer_ == "media") renderMedia(); });
        }
        t->start();
    });

    auto *songsBox = new QWidget(drawerStack_);
    auto *sv = new QVBoxLayout(songsBox);
    sv->setContentsMargins(8, 6, 8, 6);
    auto *sbar = new QHBoxLayout;
    songSearch_ = new QLineEdit(songsBox);
    songSearch_->setPlaceholderText(t("Search song titles and lyrics…"));
    songSearch_->setClearButtonEnabled(true);
    connect(songSearch_, &QLineEdit::textChanged, this, &ControlWindow::renderSongList);
    auto *btnImport = Style::button(QString::fromUtf8("⤓ ") + t("Import"), t("Import ChordPro (.cho, .chordpro) or text files"), songsBox);
    connect(btnImport, &QPushButton::clicked, this, &ControlWindow::importSongs);
    auto *btnNew = Style::button(QString::fromUtf8("＋ ") + t("New song"), QString(), songsBox, true);
    connect(btnNew, &QPushButton::clicked, this, [this] { newSong(); });
    sbar->addWidget(songSearch_, 1);
    sbar->addWidget(btnImport);
    sbar->addWidget(btnNew);
    sv->addLayout(sbar);
    songList_ = new QListWidget(songsBox);
    songList_->setViewMode(QListView::IconMode);
    songList_->setResizeMode(QListView::Adjust);
    songList_->setMovement(QListView::Static);
    songList_->setGridSize(QSize(230, 46));
    songList_->setUniformItemSizes(true);
    songList_->setDragEnabled(true);
    songList_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(songList_, &QListWidget::itemClicked, this, [this](QListWidgetItem *li) { openSong(li->data(Qt::UserRole).toString()); });
    connect(songList_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *li) { editSong(li->data(Qt::UserRole).toString()); });
    connect(songList_, &QWidget::customContextMenuRequested, this, [this](const QPoint &p) {
        QListWidgetItem *li = songList_->itemAt(p);
        if (!li) return;
        const QString id = li->data(Qt::UserRole).toString();
        QMenu m(this);
        m.addAction(QString::fromUtf8("▶  ") + t("Show"), this, [this, id] { openSong(id); goLive(0); });
        m.addAction(QString::fromUtf8("＋  ") + t("Add to playlist"), this, [this, id] { openSong(id); addCurToPlaylist(); });
        m.addAction(QString::fromUtf8("✎  ") + t("Edit…"), this, [this, id] { editSong(id); });
        m.addAction(t("Rename…"), this, [this, id] { renameLibItem("song", id); });
        m.addAction(QString::fromUtf8("⤒  ") + t("Export…"), this, [this, id] {
            Pack::Selection s;
            s.songs << id;
            exportPack(s);
        });
        m.exec(songList_->viewport()->mapToGlobal(p));
    });
    sv->addWidget(songList_, 1);
    drawerStack_->addWidget(songsBox);
    v->addWidget(drawerStack_, 1);
    return w;
}

void ControlWindow::setDrawer(const QString &d) {
    if (d == "bible") return showBible(true);
    drawer_ = d;
    tabMedia_->setChecked(d == "media");
    tabSongs_->setChecked(d == "songs");
    drawerStack_->setCurrentIndex(d == "songs" ? 1 : 0);
    renderDrawerTools();
    if (d == "media") renderMedia();
    if (d == "songs") renderSongList();
    renderFolders();
}

void ControlWindow::renderDrawerTools() {
    while (QLayoutItem *i = drawerToolsLayout_->takeAt(0)) {
        if (i->widget()) { i->widget()->hide(); i->widget()->deleteLater(); }
        delete i;
    }
    Json *f = folder();
    if (drawer_ != "media" || !f) return;
    const QString id = pj::str(*f, "id");
    auto *hint = new QLabel(t(QString::fromUtf8("Click media to show it · drag files here to add ·")), drawerTools_);
    hint->setProperty("hint", true);
    auto *mode = new QComboBox(drawerTools_);
    mode->addItem(t("Full screen (clears slide text)"), "foreground");
    mode->addItem(t("Background (behind slide text)"), "background");
    mode->setToolTip(t("What clicking media in this folder does"));
    mode->setCurrentIndex(pj::str(*f, "mode") == "background" ? 1 : 0);
    auto *loop = new QCheckBox(t("Loop videos"), drawerTools_);
    loop->setChecked(pj::str(*f, "mode") == "background" ? true : pj::boolean(*f, "loop"));
    loop->setEnabled(pj::str(*f, "mode") != "background");
    auto *add = Style::button(QString::fromUtf8("＋ ") + t("Add files"), QString(), drawerTools_, true);
    connect(mode, &QComboBox::currentIndexChanged, this, [this, id, mode] {
        if (Json *fl = store().mediaFolder(ss(id))) (*fl)["mode"] = ss(mode->currentData().toString());
        saveSoon();
        QTimer::singleShot(0, this, [this] { renderDrawerTools(); renderMedia(); });
    });
    connect(loop, &QCheckBox::toggled, this, [this, id](bool on) {
        if (Json *fl = store().mediaFolder(ss(id))) (*fl)["loop"] = on;
        saveSoon();
    });
    connect(add, &QPushButton::clicked, this, &ControlWindow::addMediaFiles);
    drawerToolsLayout_->addWidget(hint);
    drawerToolsLayout_->addWidget(mode);
    drawerToolsLayout_->addWidget(loop);
    drawerToolsLayout_->addWidget(add);
}

QImage ControlWindow::mediaThumb(const Json &file, const Json &fld, QSize size) {
    const QString path = pj::str(file, "path");
    QImage frame = pj::str(file, "type") == "video" ? VideoThumbs::instance().get(path) : SlideRenderer::loadImage(path);
    QImage img(size, QImage::Format_ARGB32_Premultiplied);
    img.fill(QColor("#0c0d10"));
    if (frame.isNull()) return img;
    QPainter p(&img);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    Json m = {{"props", pj::at(file, "props")}, {"mode", pj::at(fld, "mode")}};
    SlideRenderer::drawMedia(p, size, frame, m, 1.0);
    return img;
}

void ControlWindow::renderMedia() {
    if (!mediaGrid_) return;
    const int w = int(pj::num(S(), "mediaZoom", 170));
    const QSize thumb(w, w * 9 / 16);
    mediaGrid_->clear();
    mediaGrid_->setIconSize(thumb);
    mediaGrid_->setGridSize(QSize(w + 14, thumb.height() + 42));
    Json *f = folder();
    if (!f) return;
    for (const auto &m : pj::at(*f, "files")) {
        QString label = pj::str(m, "name");
        if (pj::str(m, "type") == "video") {
            double d = VideoThumbs::instance().duration(pj::str(m, "path"));
            label = QString::fromUtf8("▶ ") + (d > 0 ? StageTimer::format(qRound(d)) + "  " : QString()) + label;
        }
        auto *li = new QListWidgetItem(QIcon(QPixmap::fromImage(mediaThumb(m, *f, thumb))), label);
        li->setData(Qt::UserRole, pj::str(m, "id"));
        li->setData(Qt::UserRole + 1, pj::str(m, "path"));
        li->setToolTip(pj::str(m, "path"));
        li->setSizeHint(QSize(w + 8, thumb.height() + 38));
        mediaGrid_->addItem(li);
    }
    markLive();
}

void ControlWindow::renderSongList() {
    if (!songList_) return;
    const QString q = songSearch_->text().toLower();
    std::vector<const Json *> list;
    for (const auto &s : pj::at(st(), "songs"))
        if (q.isEmpty() || pj::str(s, "title").toLower().contains(q) || pj::str(s, "lyrics").toLower().contains(q)) list.push_back(&s);
    std::sort(list.begin(), list.end(), [](const Json *a, const Json *b) { return QString::localeAwareCompare(pj::str(*a, "title"), pj::str(*b, "title")) < 0; });
    songList_->clear();
    const QString curSong = cur_.on ? pj::str(*curItem(), "songId") : QString();
    for (const Json *s : list) {
        auto *li = new QListWidgetItem(QString::fromUtf8("♪  ") + pj::str(*s, "title") + (pj::str(*s, "author").isEmpty() ? QString() : "\n     " + pj::str(*s, "author")));
        li->setData(Qt::UserRole, pj::str(*s, "id"));
        li->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        li->setSizeHint(QSize(224, 42));
        songList_->addItem(li);
        if (pj::str(*s, "id") == curSong) li->setSelected(true);
    }
}

void ControlWindow::addMediaFiles() {
    Json *f = folder();
    if (!f) return;
    const QStringList paths = QFileDialog::getOpenFileNames(this, t("Add media"), QString(), kMediaFilter);
    if (!paths.isEmpty()) addPathsToFolder(paths, f);
}

void ControlWindow::addPathsToFolder(const QStringList &paths, Json *f) {
    if (!f) { toast(QString::fromUtf8("Create a media folder on the left with ＋.")); return; }
    int added = 0, skipped = 0;
    Json &files = pj::arr(*f, "files");
    for (const QString &p : paths) {
        if (!isMediaPath(p)) { ++skipped; continue; }
        bool have = false;
        for (const auto &x : files) if (pj::str(x, "path") == p) have = true;
        if (have) continue;
        files.push_back({{"id", uid()}, {"path", ss(p)}, {"name", ss(stripExtension(baseName(p)))}, {"type", isVideoPath(p) ? "video" : "image"}});
        ++added;
    }
    saveSoon();
    folderId_ = pj::str(*f, "id");
    const QString name = pj::str(*f, "name");
    setDrawer("media");
    if (added) Style::toast(this, t(QString("Added %1 file%2").arg(added).arg(added == 1 ? "" : "s")) + QString::fromUtf8(" → “") + name + QString::fromUtf8("”"));
    if (skipped)
        QTimer::singleShot(added ? 2300 : 0, this, [this, skipped] {
            Style::toast(this, t(QString("Skipped %1 file%2 that aren't images or videos").arg(skipped).arg(skipped == 1 ? "" : "s")));
        });
}

void ControlWindow::addFolderFileToPlaylist(const QString &fileId) {
    Json *fld = nullptr;
    Json *m = findMediaFile(fileId, &fld);
    if (!m) return;
    Json *pl = playlist();
    pj::arr(*pl, "items").push_back({{"id", uid()}, {"type", "media"}, {"title", pj::at(*m, "name")}, {"path", pj::at(*m, "path")},
                                     {"mediaType", pj::at(*m, "type")}, {"fileId", ss(fileId)}, {"mode", ss(pj::str(*fld, "mode", "foreground"))},
                                     {"loop", pj::boolean(*fld, "loop")}, {"props", pj::at(*m, "props").is_object() ? pj::at(*m, "props") : Json(nullptr)}});
    saveSoon();
    renderItems();
    renderPlaylists();
    Style::toast(this, t("Added") + QString::fromUtf8(" “") + pj::str(*m, "name") + QString::fromUtf8("” → ") + pj::str(*pl, "name"));
}

void ControlWindow::mediaContextMenu(const QString &fileId, const QPoint &pos) {
    Json *fld = nullptr;
    Json *m = findMediaFile(fileId, &fld);
    if (!m) return;
    QMenu menu(this);
    menu.addAction(QString::fromUtf8("▶  ") + t("Show"), this, [this, fileId] {
        Json *f2 = nullptr;
        if (Json *m2 = findMediaFile(fileId, &f2)) triggerMedia(*m2, *f2);
    });
    menu.addAction(QString::fromUtf8("⚙  ") + t("Media properties…"), this, [this, fileId] { openMediaInspector({{"fileId", ss(fileId)}}); });
    menu.addAction(QString::fromUtf8("＋  ") + t("Add to playlist"), this, [this, fileId] { addFolderFileToPlaylist(fileId); });
    menu.addAction(QString::fromUtf8("⊘  ") + t("Clear when shown…"), this, [this, fileId, pos] {
        Json *m2 = findMediaFile(fileId);
        if (!m2) return;
        clearMenu(pos, pj::str(*m2, "clear"), [this, fileId](const QString &v) {
            if (Json *m3 = findMediaFile(fileId)) {
                if (v.isEmpty()) m3->erase("clear");
                else (*m3)["clear"] = ss(v);
            }
            saveSoon();
        });
    });
    menu.addSeparator();
    addUpscaleActions(menu, fileId);
    menu.addSeparator();
    menu.addAction(QString::fromUtf8("✕  ") + t("Remove from folder"), this, [this, fileId] {
        Json *f2 = nullptr;
        if (!findMediaFile(fileId, &f2)) return;
        Json &files = pj::arr(*f2, "files");
        for (auto i = files.begin(); i != files.end(); ++i) if (pj::str(*i, "id") == fileId) { files.erase(i); break; }
        saveSoon();
        renderMedia();
        renderFolders();
    });
    menu.exec(pos);
}
