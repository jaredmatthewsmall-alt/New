// Sharing songs, presentations and themes with other Pillar users (.pillarpack files)
#include "ControlWindow.h"

#include "Style.h"
#include "ThemeBrowser.h"
#include "core/FontLibrary.h"
#include "core/I18n.h"
#include "core/Pack.h"
#include "core/Store.h"

#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTreeWidget>
#include <QVBoxLayout>

using I18n::t;

namespace {
QString nm(const char *s) { return t(QString::fromUtf8(s)); }

// Songs / Presentations / Themes, each a checkable list; returns the tree and fills `kinds`
QTreeWidget *contentsTree(QWidget *parent, const Json &src, const Pack::Selection &checked, bool allChecked) {
    auto *tree = new QTreeWidget(parent);
    tree->setObjectName("packTree");
    tree->setHeaderHidden(true);
    tree->setColumnCount(1);
    for (auto [key, label, nameKey] : {std::tuple{"songs", "Songs", "title"}, {"presentations", "Presentations", "title"}, {"themes", "Themes", "name"}}) {
        const Json &arr = pj::at(src, key);
        if (!arr.is_array() || arr.empty()) continue;
        auto *top = new QTreeWidgetItem(tree, {nm(label)});
        top->setFlags(top->flags() | Qt::ItemIsAutoTristate | Qt::ItemIsUserCheckable);
        top->setData(0, Qt::UserRole, QString(key));
        const QStringList &want = key[0] == 's' ? checked.songs : key[0] == 'p' ? checked.presentations : checked.themes;
        std::vector<std::pair<QString, QString>> rows;
        for (const auto &x : arr) rows.push_back({pj::str(x, nameKey), pj::str(x, "id")});
        std::sort(rows.begin(), rows.end(), [](const auto &a, const auto &b) { return a.first.localeAwareCompare(b.first) < 0; });
        for (const auto &[name, id] : rows) {
            auto *c = new QTreeWidgetItem(top, {name.isEmpty() ? QString::fromUtf8("—") : name});
            c->setFlags(c->flags() | Qt::ItemIsUserCheckable);
            c->setData(0, Qt::UserRole, id);
            c->setCheckState(0, allChecked || want.contains(id) ? Qt::Checked : Qt::Unchecked);
        }
        top->setExpanded(allChecked || !want.isEmpty() || rows.size() < 12);
    }
    return tree;
}

Pack::Selection checkedIn(QTreeWidget *tree) {
    Pack::Selection s;
    for (int i = 0; i < tree->topLevelItemCount(); ++i) {
        QTreeWidgetItem *top = tree->topLevelItem(i);
        const QString key = top->data(0, Qt::UserRole).toString();
        for (int k = 0; k < top->childCount(); ++k) {
            QTreeWidgetItem *c = top->child(k);
            if (c->checkState(0) != Qt::Checked) continue;
            (key == "songs" ? s.songs : key == "presentations" ? s.presentations : s.themes) << c->data(0, Qt::UserRole).toString();
        }
    }
    return s;
}

void filterTree(QTreeWidget *tree, const QString &text) {
    for (int i = 0; i < tree->topLevelItemCount(); ++i) {
        QTreeWidgetItem *top = tree->topLevelItem(i);
        for (int k = 0; k < top->childCount(); ++k) top->child(k)->setHidden(!text.isEmpty() && !top->child(k)->text(0).contains(text, Qt::CaseInsensitive));
        if (!text.isEmpty()) top->setExpanded(true);
    }
}

QString countsText(int songs, int pres, int themes) {
    QStringList parts;
    if (songs) parts << t(QString("%1 song%2").arg(songs).arg(songs == 1 ? "" : "s"));
    if (pres) parts << t(QString("%1 presentation%2").arg(pres).arg(pres == 1 ? "" : "s"));
    if (themes) parts << t(QString("%1 theme%2").arg(themes).arg(themes == 1 ? "" : "s"));
    return parts.join(", ");
}
}  // namespace

void ControlWindow::exportPack(const Pack::Selection &pre, const QString &toFile) {
    QDialog d(this);
    d.setObjectName("exportPack");
    d.setWindowTitle(t("Export for another Pillar"));
    d.resize(560, 640);
    auto *v = new QVBoxLayout(&d);
    auto *intro = new QLabel(t("Tick the songs, presentations and themes to share. The file also carries the themes they use, their pictures and videos, and fonts you added to Pillar, so they look the same on the other computer. Open it there with File ▸ Import a Pillar file, or drag it onto Pillar."), &d);
    intro->setWordWrap(true);
    v->addWidget(intro);
    auto *find = new QLineEdit(&d);
    find->setPlaceholderText(t("Find…"));
    find->setClearButtonEnabled(true);
    v->addWidget(find);
    auto *tree = contentsTree(&d, st(), pre, false);
    v->addWidget(tree, 1);
    connect(find, &QLineEdit::textChanged, &d, [tree](const QString &s) { filterTree(tree, s.trimmed()); });
    auto *summary = new QLabel(&d);
    summary->setProperty("hint", true);
    v->addWidget(summary);
    auto *row = new QHBoxLayout;
    auto *cancel = Style::button(t("Cancel"), QString(), &d);
    auto *save = Style::button(t("Export…"), QString(), &d, true);
    save->setObjectName("packSave");
    row->addStretch(1);
    row->addWidget(cancel);
    row->addWidget(save);
    v->addLayout(row);
    auto update = [&] {
        const Pack::Selection s = checkedIn(tree);
        summary->setText(s.empty() ? t("Nothing ticked yet.") : countsText(int(s.songs.size()), int(s.presentations.size()), int(s.themes.size())));
        save->setEnabled(!s.empty());
    };
    connect(tree, &QTreeWidget::itemChanged, &d, update);
    update();
    connect(cancel, &QPushButton::clicked, &d, &QDialog::reject);
    connect(save, &QPushButton::clicked, &d, [&] {
        const Pack::Selection s = checkedIn(tree);
        QString name;
        if (s.songs.size() + s.presentations.size() + s.themes.size() == 1) {
            const char *key = !s.songs.isEmpty() ? "songs" : !s.presentations.isEmpty() ? "presentations" : "themes";
            const QString id = !s.songs.isEmpty() ? s.songs[0] : !s.presentations.isEmpty() ? s.presentations[0] : s.themes[0];
            if (const Json *x = pj::findById(pj::at(st(), key), ss(id))) name = pj::str(*x, key[0] == 't' ? "name" : "title");
        }
        if (name.isEmpty()) name = "Pillar " + QDate::currentDate().toString("yyyy-MM-dd");
        name.replace(QRegularExpression("[\\\\/:*?\"<>|]"), "-");
        QString f = toFile;
        if (f.isEmpty())
            f = QFileDialog::getSaveFileName(&d, t("Export for another Pillar"),
                                             QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/" + name + ".pillarpack",
                                             t("Pillar file (*.pillarpack)"));
        if (f.isEmpty()) return;
        if (!f.endsWith(".pillarpack", Qt::CaseInsensitive)) f += ".pillarpack";
        const Pack::WriteResult r = Pack::write(f, st(), s, [](const QString &fam) { return FontLibrary::instance().shareableFile(fam); });
        if (!r.ok) {
            Style::toast(this, t("Could not export: %1").arg(t(r.error)));
            return;
        }
        QString msg = t("Exported %1").arg(countsText(r.songs, r.presentations, r.themes));
        if (r.media) msg += QString::fromUtf8(" · ") + t(QString("%1 picture or video file%2").arg(r.media).arg(r.media == 1 ? "" : "s"));
        if (r.fonts) msg += QString::fromUtf8(" · ") + t(QString("%1 font%2").arg(r.fonts).arg(r.fonts == 1 ? "" : "s"));
        Style::toast(this, msg);
        lastExport_ = f;
        d.accept();
    });
    d.exec();
}

void ControlWindow::importPack(const QString &fileIn, int clashChoice) {
    QString file = fileIn;
    if (file.isEmpty())
        file = QFileDialog::getOpenFileName(this, t("Import a Pillar file"), QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),
                                            t("Pillar file (*.pillarpack);;All files (*)"));
    if (file.isEmpty()) return;
    // its pictures, videos and fonts are kept in <data>/imported/<file name>
    QString base = QFileInfo(file).completeBaseName();
    base.replace(QRegularExpression("[^\\w .-]"), "_");
    QString dir = QDir(Store::dataDir()).filePath("imported/" + base);
    for (int k = 2; QFileInfo::exists(dir); ++k) dir = QDir(Store::dataDir()).filePath(QString("imported/%1 (%2)").arg(base).arg(k));
    const Pack::ReadResult rd = Pack::read(file, dir);
    if (!rd.ok) {
        QDir(dir).removeRecursively();
        Style::toast(this, t("Could not import: %1").arg(t(rd.error)));
        return;
    }
    const Json &m = rd.manifest;

    QDialog d(this);
    d.setObjectName("importPack");
    d.setWindowTitle(t("Import a Pillar file"));
    d.resize(560, 620);
    auto *v = new QVBoxLayout(&d);
    auto *head = new QLabel("<b>" + QFileInfo(file).fileName().toHtmlEscaped() + "</b><br>" +
                                countsText(int(pj::at(m, "songs").size()), int(pj::at(m, "presentations").size()), int(pj::at(m, "themes").size())) +
                                (rd.fonts.isEmpty() ? QString() : QString::fromUtf8(" · ") + t(QString("%1 font%2").arg(rd.fonts.size()).arg(rd.fonts.size() == 1 ? "" : "s"))),
                            &d);
    head->setWordWrap(true);
    v->addWidget(head);
    auto *tree = contentsTree(&d, m, {}, true);
    v->addWidget(tree, 1);
    auto *clashRow = new QHBoxLayout;
    clashRow->addWidget(new QLabel(t("If it's already in your library:"), &d));
    auto *clash = new QComboBox(&d);
    clash->setObjectName("packClash");
    clash->addItem(t("Keep both (add a copy)"), int(Pack::Clash::KeepBoth));
    clash->addItem(t("Replace mine"), int(Pack::Clash::Replace));
    clash->addItem(t("Skip it"), int(Pack::Clash::Skip));
    clashRow->addWidget(clash, 1);
    v->addLayout(clashRow);
    auto *hint = new QLabel(t("Themes a song uses come with it; if you already have a theme by that name, the song uses yours."), &d);
    hint->setProperty("hint", true);
    hint->setWordWrap(true);
    v->addWidget(hint);
    auto *row = new QHBoxLayout;
    auto *cancel = Style::button(t("Cancel"), QString(), &d);
    auto *go = Style::button(t("Import"), QString(), &d, true);
    go->setObjectName("packImport");
    row->addStretch(1);
    row->addWidget(cancel);
    row->addWidget(go);
    v->addLayout(row);
    connect(tree, &QTreeWidget::itemChanged, &d, [&] { go->setEnabled(!checkedIn(tree).empty()); });
    connect(cancel, &QPushButton::clicked, &d, &QDialog::reject);
    connect(go, &QPushButton::clicked, &d, &QDialog::accept);
    if (clashChoice >= 0) {   // the self-test: no questions
        clash->setCurrentIndex(clash->findData(clashChoice));
        QTimer::singleShot(0, &d, &QDialog::accept);
    }
    if (d.exec() != QDialog::Accepted) {
        QDir(dir).removeRecursively();
        return;
    }
    const Pack::MergeResult r = Pack::merge(st(), m, checkedIn(tree), Pack::Clash(clash->currentData().toInt()));
    QStringList fams;
    if (!rd.fonts.isEmpty()) fams = FontLibrary::instance().addFiles(rd.fonts);
    saveSoon();
    renderLibraries();
    renderItems();
    if (drawer_ == "songs") renderSongList();
    if (themeBrowser_) themeBrowser_->render();
    rebuildCur();
    QString msg = r.songs + r.presentations + r.themes + r.replaced == 0 ? t("Nothing new to import.")
                                                                       : t("Imported %1").arg(countsText(r.songs, r.presentations, r.themes));
    if (r.replaced) msg += QString::fromUtf8(" · ") + t(QString("%1 replaced").arg(r.replaced));
    if (r.skipped) msg += QString::fromUtf8(" · ") + t(QString("%1 already here, skipped").arg(r.skipped));
    if (!fams.isEmpty()) msg += QString::fromUtf8(" · ") + t("Added font: %1").arg(fams.join(", "));
    Style::toast(this, msg);
    lastImport_ = r;
}
