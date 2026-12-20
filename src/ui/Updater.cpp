// Updates: Pillar asks GitHub for its newest release. When there's a newer version it says so;
// "Download and install" gets the installer, checks it, runs it quietly and closes Pillar, and the
// installer opens the new Pillar when it's done. "Skip for now" puts an Update button at the top
// of the window instead, which opens the same window again.
// A portable copy (and Pillar on other systems) opens the release page to download it by hand.
#include "ControlWindow.h"

#include "Style.h"
#include "core/I18n.h"
#include "core/Store.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QStandardPaths>
#include <QTextBrowser>
#include <QVBoxLayout>
#include <QVersionNumber>

#include <memory>

using I18n::t;

namespace {
// The newest release. PILLAR_UPDATE_URL points it elsewhere (a mirror, or the tests).
QString latestUrl() {
    const QString u = qEnvironmentVariable("PILLAR_UPDATE_URL");
    return u.isEmpty() ? QString("https://api.github.com/repos/jaredmatthewsmall-alt/pillar/releases/latest") : u;
}

QString versionOf(const Json &rel) {
    QString v = pj::str(rel, "tag_name");
    if (v.startsWith('v') || v.startsWith('V')) v.remove(0, 1);
    return v;
}

bool isNewer(const QString &theirs, const QString &ours) {
    const QVersionNumber a = QVersionNumber::fromString(theirs), b = QVersionNumber::fromString(ours);
    return !a.isNull() && QVersionNumber::compare(a, b) > 0;
}

bool selfTest() { return qEnvironmentVariableIsSet("PILLAR_SELFTEST_DIR"); }

// Installed with the installer (it leaves its uninstaller next to Pillar.exe), so the new installer can update it
bool canInstall() {
    if (selfTest()) return true;   // the self-test downloads and checks the file but never runs it
#ifdef Q_OS_WIN
    return QFileInfo::exists(QDir(QCoreApplication::applicationDirPath()).filePath("Uninstall Pillar.exe"));
#else
    return false;
#endif
}

Json setupAsset(const Json &rel) {
    for (const auto &a : pj::at(rel, "assets")) {
        const QString n = pj::str(a, "name");
        if (n.startsWith("Pillar-Setup-") && n.endsWith(".exe", Qt::CaseInsensitive)) return a;
    }
    return Json();
}

// Only this version's part of the notes (the file holds every version's)
QString notesOf(const Json &rel) {
    const QStringList lines = pj::str(rel, "body").split('\n');
    QStringList out;
    int heads = 0;
    for (const QString &l : lines) {
        if (l.startsWith("## ") && ++heads > 1) break;
        out << l;
    }
    return out.join('\n').trimmed();
}

QString sizeText(qint64 b) { return QString::number(double(b) / (1024.0 * 1024.0), 'f', 1) + " MB"; }
}  // namespace

void ControlWindow::checkForUpdates(bool manual) {
    if (updateChecking_) return;
    updateChecking_ = true;
    Json &u = S()["updates"];
    if (!u.is_object()) u = Json::object();
    u["lastCheck"] = QDateTime::currentMSecsSinceEpoch();
    saveSoon();
    if (!updateNet_) updateNet_ = new QNetworkAccessManager(this);
    QNetworkRequest req{QUrl(latestUrl())};
    req.setRawHeader("Accept", "application/vnd.github+json");
    req.setRawHeader("User-Agent", "Pillar-Updater");
    req.setTransferTimeout(20000);
    QNetworkReply *r = updateNet_->get(req);
    connect(r, &QNetworkReply::finished, this, [this, r, manual] {
        r->deleteLater();
        updateChecking_ = false;
        Json rel;
        if (r->error() == QNetworkReply::NoError) rel = Json::parse(r->readAll().toStdString(), nullptr, false);
        if (!rel.is_object() || versionOf(rel).isEmpty()) {
            if (manual)
                QMessageBox::warning(this, "Pillar", t("Couldn't check for updates. Check the internet connection and try again.") +
                                                         (r->error() != QNetworkReply::NoError ? "\n\n" + r->errorString() : QString()));
            return;
        }
        const QString v = versionOf(rel);
        if (!isNewer(v, QCoreApplication::applicationVersion())) {
            update_ = Json();
            if (S()["updates"].is_object()) S()["updates"].erase("pending");
            saveSoon();
            paintUpdateButton();
            if (manual)
                QMessageBox::information(this, "Pillar",
                                         t("Pillar is up to date.") + "\n\n" + t("Version") + " " + QCoreApplication::applicationVersion());
            return;
        }
        update_ = rel;
        // kept, so the Update button is there straight away next time, before (or without) the internet
        Json keep = {{"tag_name", rel.value("tag_name", Json())}, {"html_url", rel.value("html_url", Json())},
                     {"body", rel.value("body", Json())}, {"assets", Json::array()}};
        const Json a = setupAsset(rel);
        if (a.is_object())
            keep["assets"].push_back({{"name", a.value("name", Json())}, {"digest", a.value("digest", Json())},
                                      {"browser_download_url", a.value("browser_download_url", Json())}});
        S()["updates"]["pending"] = keep;
        saveSoon();
        paintUpdateButton();
        // A version that was skipped doesn't ask again by itself: the Update button at the top stays
        if (manual || pj::str(pj::at(S(), "updates"), "skipped") != v) openUpdate();
    });
}

// At startup: an update found earlier (and skipped) shows its button at once
void ControlWindow::restorePendingUpdate() {
    const Json &p = pj::at(pj::at(S(), "updates"), "pending");
    if (!p.is_object()) return;
    if (!isNewer(versionOf(p), QCoreApplication::applicationVersion())) {   // installed since
        S()["updates"].erase("pending");
        saveSoon();
        return;
    }
    update_ = p;
    paintUpdateButton();
}

void ControlWindow::paintUpdateButton() {
    if (!updateBtn_) return;
    const QString v = update_.is_object() ? versionOf(update_) : QString();
    updateBtn_->setVisible(!v.isEmpty());
    if (v.isEmpty()) return;
    updateBtn_->setText(QString::fromUtf8("⬆  ") + t("Update") + "  " + v);
    updateBtn_->setToolTip(t("Pillar $1 is available. Click to see what's new and install it.").replace("$1", v));
}

void ControlWindow::openUpdate() {
    if (!update_.is_object()) return;
    if (updateDlg_ && updateDlg_->isVisible()) {
        updateDlg_->raise();
        updateDlg_->activateWindow();
        return;
    }
    const Json rel = update_;
    const QString v = versionOf(rel);
    const Json asset = setupAsset(rel);
    const bool install = canInstall() && asset.is_object();

    auto *d = new QDialog(this);
    updateDlg_ = d;
    d->setAttribute(Qt::WA_DeleteOnClose);
    d->setObjectName("updateDialog");
    d->setWindowTitle(t("Update Pillar"));
    auto *lay = new QVBoxLayout(d);
    auto *h2 = new QLabel(t("Pillar $1 is available").replace("$1", v), d);
    h2->setStyleSheet("font-size:14pt; font-weight:700;");
    lay->addWidget(h2);
    auto *have = new QLabel(t("You have version $1.").replace("$1", QCoreApplication::applicationVersion()) + " " +
                                (install ? t("Your songs, playlists, themes, settings and Bibles are kept.")
                                         : t("This copy of Pillar wasn't set up with the installer, so download the new version from its page.")),
                            d);
    have->setProperty("hint", true);
    have->setWordWrap(true);
    lay->addWidget(have);
    auto *notes = new QTextBrowser(d);
    notes->setObjectName("updateNotes");
    notes->setOpenExternalLinks(true);
    notes->setMarkdown(notesOf(rel));
    lay->addWidget(notes, 1);
    auto *bar = new QProgressBar(d);
    bar->setObjectName("updateProgress");
    bar->hide();
    lay->addWidget(bar);
    auto *status = new QLabel(d);
    status->setObjectName("updateStatus");
    status->setWordWrap(true);
    lay->addWidget(status);
    auto *autoChk = new QCheckBox(t("Check for updates when Pillar starts"), d);
    autoChk->setChecked(pj::boolean(pj::at(S(), "updates"), "auto", true));
    lay->addWidget(autoChk);
    connect(autoChk, &QCheckBox::toggled, d, [this](bool on) {
        Json &u = S()["updates"];
        if (!u.is_object()) u = Json::object();
        u["auto"] = on;
        saveSoon();
    });
    auto *row = new QHBoxLayout;
    auto *skip = Style::button(t("Skip for now"), t("Close this. An Update button stays at the top of Pillar for when you're ready."), d);
    skip->setObjectName("updateSkip");
    auto *go = Style::button(install ? t("Download and install") : t("Open the download page"), QString(), d, true);
    go->setObjectName("updateInstall");
    row->addWidget(skip);
    row->addStretch(1);
    row->addWidget(go);
    lay->addLayout(row);
    Style::fitToScreen(d, 620, 560);

    auto markSkipped = [this, v] {
        Json &u = S()["updates"];
        if (!u.is_object()) u = Json::object();
        u["skipped"] = ss(v);
        saveSoon();
        paintUpdateButton();
    };
    connect(skip, &QPushButton::clicked, d, &QDialog::reject);
    // closing the window any way but installing counts as skipping it
    connect(d, &QDialog::rejected, this, markSkipped);

    connect(go, &QPushButton::clicked, d, [=] {
        if (!install) {
            QDesktopServices::openUrl(QUrl(pj::str(rel, "html_url")));
            d->reject();
            return;
        }
        if (outputOpen_ && !selfTest() &&
            QMessageBox::question(d, "Pillar", t("Pillar closes while the update is installed, so the projector will go blank for a minute. Install now?")) !=
                QMessageBox::Yes)
            return;
        go->setEnabled(false);
        skip->setEnabled(false);
        autoChk->setEnabled(false);
        bar->setRange(0, 0);
        bar->show();
        status->setText(t(QString::fromUtf8("Downloading…")));
        const QString name = pj::str(asset, "name");
        const QString digest = pj::str(asset, "digest");   // "sha256:…" (GitHub adds it to every file it hosts)
        QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::TempLocation));
        const QString path = QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation)).filePath(name);
        auto *file = new QFile(path, d);
        if (!file->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            status->setText(t("Couldn't save the update: $1").replace("$1", file->errorString()));
            go->setEnabled(true);
            skip->setEnabled(true);
            bar->hide();
            return;
        }
        auto hash = std::make_shared<QCryptographicHash>(QCryptographicHash::Sha256);
        QNetworkRequest req{QUrl(pj::str(asset, "browser_download_url"))};
        req.setRawHeader("User-Agent", "Pillar-Updater");
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        QNetworkReply *r = updateNet_->get(req);
        connect(d, &QObject::destroyed, r, [r] { r->abort(); });
        connect(r, &QNetworkReply::readyRead, d, [r, file, hash] {
            const QByteArray b = r->readAll();
            hash->addData(b);
            file->write(b);
        });
        connect(r, &QNetworkReply::downloadProgress, d, [bar, status](qint64 got, qint64 total) {
            if (total > 0) {
                bar->setRange(0, 1000);
                bar->setValue(int(got * 1000 / total));
                status->setText(t(QString::fromUtf8("Downloading…")) + "  " + sizeText(got) + " / " + sizeText(total));
            }
        });
        connect(r, &QNetworkReply::finished, d, [=] {
            r->deleteLater();
            const QByteArray rest = r->readAll();
            hash->addData(rest);
            file->write(rest);
            file->close();
            const QByteArray sum = hash->result().toHex();
            auto fail = [&](const QString &why) {
                QFile::remove(path);
                status->setText(why);
                bar->hide();
                go->setEnabled(true);
                skip->setEnabled(true);
                autoChk->setEnabled(true);
            };
            if (r->error() != QNetworkReply::NoError) {
                fail(t("The download didn't finish. Check the internet connection and try again.") + " (" + r->errorString() + ")");
                return;
            }
            if (digest.startsWith("sha256:") && QString::fromLatin1(sum) != digest.mid(7).toLower()) {
                fail(t("The downloaded file wasn't the one on GitHub, so it wasn't installed. Try again."));
                return;
            }
            bar->setRange(0, 1000);
            bar->setValue(1000);
            d->setProperty("installer", path);
            Json &u = S()["updates"];
            if (!u.is_object()) u = Json::object();
            u.erase("skipped");
            status->setText(t(QString::fromUtf8("Installing… Pillar will close and open again by itself.")));
            if (selfTest()) return;   // checked, never run
            // quietly, into this copy's folder; the installer closes Pillar, keeps the ticked Bibles and opens the new Pillar
            const QString dir = QDir::toNativeSeparators(QCoreApplication::applicationDirPath());
            store().saveNow();
            if (!QProcess::startDetached(path, {"/S", "/RELAUNCH", "/D=" + dir})) {
                fail(t("Couldn't start the installer. It was saved here: $1").replace("$1", QDir::toNativeSeparators(path)));
                return;
            }
            close();   // the installer waits a moment for Pillar to finish closing
        });
    });
    d->show();
}
