// Get more Bibles: the optional translations (public domain or openly licensed) that the installer
// offers, added or removed at any time from inside Pillar. The list and the files come from
// Pillar's GitHub repository (bibles/optional); a downloaded Bible goes to <data>/bibles.
#include "ControlWindow.h"

#include "Style.h"
#include "core/I18n.h"

#include <QCryptographicHash>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QPushButton>
#include <QSaveFile>
#include <QVBoxLayout>

using I18n::t;

namespace {
enum Role { IdRole = Qt::UserRole, FileRole, ShaRole, WhereRole, SizeRole };

// Where the list and the files are. PILLAR_BIBLES_URL points it elsewhere (a mirror, or the tests).
QString catalogBase() {
    QString b = qEnvironmentVariable("PILLAR_BIBLES_URL");
    if (b.isEmpty()) b = "https://raw.githubusercontent.com/jaredmatthewsmall-alt/pillar/main/bibles/optional/";
    if (!b.endsWith('/')) b += '/';
    return b;
}
}  // namespace

void ControlWindow::openMoreBibles() {
    if (moreBiblesDlg_) {
        moreBiblesDlg_->raise();
        moreBiblesDlg_->activateWindow();
        return;
    }
    auto *d = new QDialog(this);
    moreBiblesDlg_ = d;
    d->setAttribute(Qt::WA_DeleteOnClose);
    d->setObjectName("moreBibles");
    d->setWindowTitle(t("Get more Bibles"));
    auto *v = new QVBoxLayout(d);
    auto *h2 = new QLabel(t("Get more Bibles"), d);
    h2->setStyleSheet("font-size:14pt; font-weight:700;");
    v->addWidget(h2);
    auto *hint = new QLabel(t("Translations that are free to use: public domain, or under an open licence. Tick the ones you want and click Install; "
                              "untick one to remove it. Each is about 4 MB and is downloaded from Pillar's page on GitHub."), d);
    hint->setProperty("hint", true);
    hint->setWordWrap(true);
    v->addWidget(hint);
    auto *filter = new QLineEdit(d);
    filter->setObjectName("moreBiblesFilter");
    filter->setPlaceholderText(t(QString::fromUtf8("Filter by language or name…")));
    filter->setClearButtonEnabled(true);
    v->addWidget(filter);
    auto *list = new QListWidget(d);
    list->setObjectName("moreBiblesList");
    list->setMinimumHeight(300);
    v->addWidget(list, 1);
    auto *status = new QLabel(d);
    status->setObjectName("moreBiblesStatus");
    status->setWordWrap(true);
    v->addWidget(status);
    auto *row = new QHBoxLayout;
    auto *install = Style::button(t("Install"), t("Download the ticked Bibles and remove the unticked ones"), d, true);
    install->setObjectName("moreBiblesInstall");
    install->setEnabled(false);
    auto *close = Style::button(t("Close"), QString(), d);
    row->addStretch(1);
    row->addWidget(install);
    row->addWidget(close);
    v->addLayout(row);
    connect(close, &QPushButton::clicked, d, &QDialog::close);
    connect(filter, &QLineEdit::textChanged, d, [list](const QString &f) {
        for (int i = 0; i < list->count(); ++i) list->item(i)->setHidden(!f.isEmpty() && !list->item(i)->text().contains(f, Qt::CaseInsensitive));
    });
    Style::fitToScreen(d, 620, 620);
    d->show();

    auto *net = new QNetworkAccessManager(d);
    // where each Bible is now: "" not here, "data" added from Pillar (can be removed), "app" installed with Pillar
    auto whereIs = [this](const QString &id) {
        for (const BibleInfo &bi : bibleLib_.list()) {
            if (bi.id != id || bi.online) continue;
            return bi.file.startsWith(BibleLibrary::importDir()) ? QString("data") : QString("app");
        }
        return QString();
    };
    auto fill = [list, whereIs](const Json &catalog) {
        QSignalBlocker b(list);
        list->clear();
        for (const auto &c : pj::at(catalog, "bibles")) {
            const QString id = pj::str(c, "id");
            const QString where = whereIs(id);
            QString text = pj::str(c, "language") + QString::fromUtf8(" — ") + pj::str(c, "name");
            if (where == "app") text += QString::fromUtf8("  ·  ") + t("installed with Pillar");
            else if (where == "data") text += QString::fromUtf8("  ·  ") + t("installed");
            auto *li = new QListWidgetItem(text, list);
            li->setData(IdRole, id);
            li->setData(FileRole, pj::str(c, "file"));
            li->setData(ShaRole, pj::str(c, "sha256"));
            li->setData(WhereRole, where);
            li->setData(SizeRole, double(pj::num(c, "size")));
            li->setToolTip(pj::str(c, "copyright"));
            li->setFlags(where == "app" ? Qt::ItemIsUserCheckable : Qt::ItemIsUserCheckable | Qt::ItemIsEnabled);   // the installer's own stay
            li->setCheckState(where.isEmpty() ? Qt::Unchecked : Qt::Checked);
        }
    };
    QPointer<QDialog> dp(d);
    status->setText(t(QString::fromUtf8("Getting the list…")));
    QNetworkReply *r = net->get(QNetworkRequest(QUrl(catalogBase() + "catalog.json")));
    connect(r, &QNetworkReply::finished, d, [=, this] {
        r->deleteLater();
        Json cat;
        if (r->error() == QNetworkReply::NoError) cat = Json::parse(r->readAll().toStdString(), nullptr, false);
        if (!cat.is_object() || !pj::at(cat, "bibles").is_array()) {
            status->setText(t("Couldn't get the list of Bibles. Check the internet connection and try again.") +
                            (r->error() != QNetworkReply::NoError ? " (" + r->errorString() + ")" : QString()));
            return;
        }
        fill(cat);
        moreBiblesCatalog_ = cat;
        status->setText(t(QString("%1 Bibles available").arg(list->count())));
        install->setEnabled(true);
    });

    connect(install, &QPushButton::clicked, d, [=, this] {
        QStringList get, remove;
        for (int i = 0; i < list->count(); ++i) {
            QListWidgetItem *li = list->item(i);
            const QString where = li->data(WhereRole).toString();
            if (li->checkState() == Qt::Checked && where.isEmpty()) get << li->data(IdRole).toString();
            if (li->checkState() == Qt::Unchecked && where == "data") remove << li->data(IdRole).toString();
        }
        // removing: only Bibles added from here (in the data folder)
        for (const QString &id : remove) {
            for (const BibleInfo &bi : bibleLib_.list())
                if (bi.id == id && bi.file.startsWith(BibleLibrary::importDir())) QFile::remove(bi.file);
            bibleLib_.forget(id);
            if (bible_ && bible_->id == id) loadBible("KJV");
        }
        if (get.isEmpty()) {
            fillBibleSelect();
            fill(moreBiblesCatalog_);
            status->setText(remove.isEmpty() ? t("Nothing to change.") : t(QString("Removed %1").arg(remove.size())));
            return;
        }
        install->setEnabled(false);
        QDir().mkpath(BibleLibrary::importDir());
        auto left = std::make_shared<QStringList>(get);
        auto done = std::make_shared<QStringList>();
        auto failed = std::make_shared<QStringList>();
        auto next = std::make_shared<std::function<void()>>();
        *next = [=, this] {
            if (!dp) return;
            if (left->isEmpty()) {
                fillBibleSelect();
                fill(moreBiblesCatalog_);
                install->setEnabled(true);
                QString msg = done->isEmpty() ? QString() : t(QString("Installed %1").arg(done->join(", ")));
                if (!failed->isEmpty()) msg += (msg.isEmpty() ? "" : ". ") + t("Couldn't install") + " " + failed->join(", ");
                status->setText(msg);
                if (!done->isEmpty()) Style::toast(this, t(QString("Installed %1").arg(done->join(", "))));
                return;
            }
            const QString id = left->takeFirst();
            QListWidgetItem *li = nullptr;
            for (int i = 0; i < list->count(); ++i)
                if (list->item(i)->data(IdRole).toString() == id) li = list->item(i);
            if (!li) { (*next)(); return; }
            const QString file = li->data(FileRole).toString(), sha = li->data(ShaRole).toString();
            status->setText(t(QString::fromUtf8("Downloading %1…").arg(li->text().section(QString::fromUtf8(" — "), 1))));
            QNetworkReply *fr = net->get(QNetworkRequest(QUrl(catalogBase() + file)));
            connect(fr, &QNetworkReply::finished, d, [=, this] {
                fr->deleteLater();
                const QByteArray data = fr->readAll();
                // only a complete, unchanged file is kept
                const bool ok = fr->error() == QNetworkReply::NoError &&
                                (sha.isEmpty() || QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex() == sha.toLatin1());
                if (ok) {
                    QSaveFile out(BibleLibrary::importDir() + "/" + QFileInfo(file).fileName());
                    if (out.open(QIODevice::WriteOnly) && out.write(data) == data.size() && out.commit()) {
                        bibleLib_.forget(id);
                        *done << id;
                    } else *failed << id;
                } else *failed << id;
                (*next)();
            });
        };
        (*next)();
    });
}
