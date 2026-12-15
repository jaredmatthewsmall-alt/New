// Desktop and Start menu shortcuts with the Pillar icon (Windows).
// The installer makes these itself; a copy run from anywhere else offers to make them on first run.
#include "Shortcuts.h"

#include "core/I18n.h"
#include "core/Store.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QWidget>

#ifdef Q_OS_WIN
#include <objbase.h>
#include <shlobj.h>
#include <shobjidl.h>
#endif

using I18n::t;

namespace {

QString exeTarget() { return QDir::toNativeSeparators(QCoreApplication::applicationFilePath()); }

QStringList shortcutPaths() {
    return {QDir(QStandardPaths::writableLocation(QStandardPaths::DesktopLocation)).filePath("Pillar.lnk"),
            QDir(QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation)).filePath("Pillar.lnk")};
}

#ifdef Q_OS_WIN
// Shortcuts need a real .ico on disk (not inside the program's resources)
QString iconFile() {
    QDir().mkpath(Store::dataDir());
    const QString dest = QDir(Store::dataDir()).filePath("Pillar.ico");
    QFile::remove(dest);
    QFile::copy(":/pillar/icon.ico", dest);
    QFile(dest).setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ReadUser | QFile::WriteUser);
    return QDir::toNativeSeparators(dest);
}

bool writeLink(const QString &lnk, const QString &target, const QString &icon) {
    IShellLinkW *link = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void **>(&link)))) return false;
    link->SetPath(reinterpret_cast<LPCWSTR>(target.utf16()));
    const QString dir = QDir::toNativeSeparators(QFileInfo(target).absolutePath());
    link->SetWorkingDirectory(reinterpret_cast<LPCWSTR>(dir.utf16()));
    link->SetIconLocation(reinterpret_cast<LPCWSTR>(icon.utf16()), 0);
    link->SetDescription(L"Pillar");
    IPersistFile *file = nullptr;
    bool ok = false;
    if (SUCCEEDED(link->QueryInterface(IID_IPersistFile, reinterpret_cast<void **>(&file)))) {
        const QString native = QDir::toNativeSeparators(lnk);
        ok = SUCCEEDED(file->Save(reinterpret_cast<LPCWSTR>(native.utf16()), TRUE));
        file->Release();
    }
    link->Release();
    return ok;
}

QString readLinkTarget(const QString &lnk) {
    IShellLinkW *link = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void **>(&link)))) return QString();
    QString out;
    IPersistFile *file = nullptr;
    if (SUCCEEDED(link->QueryInterface(IID_IPersistFile, reinterpret_cast<void **>(&file)))) {
        const QString native = QDir::toNativeSeparators(lnk);
        if (SUCCEEDED(file->Load(reinterpret_cast<LPCWSTR>(native.utf16()), STGM_READ))) {
            wchar_t buf[MAX_PATH] = {};
            if (SUCCEEDED(link->GetPath(buf, MAX_PATH, nullptr, 0))) out = QString::fromWCharArray(buf);
        }
        file->Release();
    }
    link->Release();
    return out;
}
#endif

bool createShortcuts() {
#ifdef Q_OS_WIN
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const QString icon = iconFile();
    bool ok = true;
    for (const QString &lnk : shortcutPaths()) {
        QDir().mkpath(QFileInfo(lnk).absolutePath());
        ok = writeLink(lnk, exeTarget(), icon) && ok;
    }
    Json prefs = Store::readPrefs();
    prefs["shortcutsMade"] = true;
    prefs["shortcutsAsked"] = true;
    Store::writePrefs(prefs);
    return ok;
#else
    return false;
#endif
}

// If the program has been moved, point our existing shortcuts at its new place
void refreshShortcuts() {
#ifdef Q_OS_WIN
    if (!pj::boolean(Store::readPrefs(), "shortcutsMade")) return;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    for (const QString &lnk : shortcutPaths())
        if (QFile::exists(lnk) && QDir::toNativeSeparators(readLinkTarget(lnk)).compare(exeTarget(), Qt::CaseInsensitive) != 0) {
            createShortcuts();
            return;
        }
#endif
}

// Installed copies (Program Files) already have shortcuts from the installer
bool installed() {
    const QString exe = exeTarget().toLower();
    return exe.contains("\\program files") || QFile::exists(QDir(QCoreApplication::applicationDirPath()).filePath("Uninstall Pillar.exe"));
}

}  // namespace

void pillarCreateShortcuts(QWidget *parent) {
#ifdef Q_OS_WIN
    const bool ok = createShortcuts();
    QMessageBox::information(parent, "Pillar", ok ? t("Pillar shortcuts were added to your Desktop and Start menu.") : t("Some shortcuts could not be created."));
#else
    QMessageBox::information(parent, "Pillar", t("Shortcuts can only be created on Windows."));
#endif
}

void pillarOfferShortcuts(QWidget *parent) {
#ifdef Q_OS_WIN
    if (installed()) return;
    Json prefs = Store::readPrefs();
    if (pj::boolean(prefs, "shortcutsAsked")) { refreshShortcuts(); return; }
    QMessageBox box(QMessageBox::Question, "Pillar", t("Add Pillar to your Desktop and Start menu?"), QMessageBox::NoButton, parent);
    box.setInformativeText(t(QString::fromUtf8("Pillar will make shortcuts with the Pillar icon so you can open it from the Desktop or the Start menu. You can do this later from File ▸ Create desktop and Start menu shortcuts.")));
    QPushButton *yes = box.addButton(t("Create shortcuts"), QMessageBox::AcceptRole);
    box.addButton(t("Not now"), QMessageBox::RejectRole);
    box.exec();
    prefs["shortcutsAsked"] = true;
    Store::writePrefs(prefs);
    if (box.clickedButton() == yes) createShortcuts();
#else
    (void)parent;
#endif
}
