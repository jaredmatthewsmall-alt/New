#include "FontLibrary.h"

#include "Store.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QFontDatabase>
#include <QPointer>
#include <QSet>
#include <QStandardPaths>
#include <QThreadPool>

namespace {

const QStringList kExt = {"ttf", "otf", "ttc", "otc"};

quint16 u16(const QByteArray &b, qint64 at) {
    if (at < 0 || at + 2 > b.size()) return 0;
    return quint16((uchar(b[at]) << 8) | uchar(b[at + 1]));
}
quint32 u32(const QByteArray &b, qint64 at) {
    if (at < 0 || at + 4 > b.size()) return 0;
    return (quint32(uchar(b[at])) << 24) | (quint32(uchar(b[at + 1])) << 16) | (quint32(uchar(b[at + 2])) << 8) | uchar(b[at + 3]);
}
QByteArray readAt(QFile &f, qint64 at, qint64 n) {
    if (at < 0 || n <= 0 || at + n > f.size() || !f.seek(at)) return {};
    return f.read(n);
}

// The family names of the font that starts at offset `base` (one font of a collection, or the file)
void familiesOf(QFile &f, qint64 base, QStringList &out) {
    const QByteArray head = readAt(f, base, 12);
    const int numTables = u16(head, 4);
    if (head.size() < 12 || numTables <= 0 || numTables > 200) return;
    const QByteArray dir = readAt(f, base + 12, qint64(numTables) * 16);
    qint64 nameOff = -1, nameLen = 0;
    for (int i = 0; i < numTables; ++i)
        if (dir.mid(i * 16, 4) == "name") {
            nameOff = u32(dir, i * 16 + 8);
            nameLen = u32(dir, i * 16 + 12);
        }
    if (nameOff < 0 || nameLen < 6 || nameLen > 4 * 1024 * 1024) return;
    const QByteArray name = readAt(f, nameOff, nameLen);   // offsets in the table directory are from the file's start
    const int count = u16(name, 2), strings = u16(name, 4);
    for (int i = 0; i < count; ++i) {
        const qint64 r = 6 + qint64(i) * 12;
        const int platform = u16(name, r), encoding = u16(name, r + 2), id = u16(name, r + 6);
        const int len = u16(name, r + 8), off = u16(name, r + 10);
        if (id != 1 && id != 16) continue;
        const QByteArray s = name.mid(strings + off, len);
        if (s.size() != len || !len) continue;
        QString v;
        if (platform == 0 || (platform == 3 && (encoding == 0 || encoding == 1 || encoding == 10))) {
            for (int k = 0; k + 1 < s.size(); k += 2) v += QChar(ushort((uchar(s[k]) << 8) | uchar(s[k + 1])));
        } else if (platform == 1 && encoding == 0) {
            v = QString::fromLatin1(s);
        } else {
            continue;
        }
        v = v.trimmed();
        if (!v.isEmpty() && !out.contains(v)) out << v;
    }
}

}  // namespace

namespace Fonts {

QStringList familiesInFile(const QString &path) {
    QStringList out;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return out;
    const QByteArray head = readAt(f, 0, 12);
    if (head.size() < 12) return out;
    const QByteArray tag = head.left(4);
    if (tag == "ttcf") {   // a collection: several fonts in one file
        const quint32 n = std::min<quint32>(u32(head, 8), 64);
        const QByteArray offs = readAt(f, 12, qint64(n) * 4);
        for (quint32 i = 0; i < n; ++i) familiesOf(f, u32(offs, i * 4), out);
    } else if (tag == QByteArray("\x00\x01\x00\x00", 4) || tag == "OTTO" || tag == "true") {
        familiesOf(f, 0, out);
    }
    return out;
}

QString pillarFolder() { return QDir(Store::dataDir()).filePath("fonts"); }

QStringList folders() {
    QStringList d;
    auto add = [&d](const QString &p) {
        const QString c = QDir::cleanPath(p);
        if (!p.isEmpty() && !d.contains(c, Qt::CaseInsensitive)) d << c;
    };
#ifdef Q_OS_WIN
    add(qEnvironmentVariable("WINDIR", "C:/Windows") + "/Fonts");
    add(qEnvironmentVariable("LOCALAPPDATA") + "/Microsoft/Windows/Fonts");   // "Install for me only"
#elif defined(Q_OS_MACOS)
    add("/System/Library/Fonts");
    add("/Library/Fonts");
    add(QDir::homePath() + "/Library/Fonts");
#else
    add("/usr/share/fonts");
    add("/usr/local/share/fonts");
    add(QDir::homePath() + "/.local/share/fonts");
    add(QDir::homePath() + "/.fonts");
#endif
    for (const QString &p : QStandardPaths::standardLocations(QStandardPaths::FontsLocation)) add(p);
    add(pillarFolder());
    return d;
}

bool isAvailable(const QString &family) {
    const QString f = family.trimmed();
    if (f.isEmpty()) return true;
    for (const QString &x : QFontDatabase::families())
        if (x.compare(f, Qt::CaseInsensitive) == 0) return true;
    return false;
}

}  // namespace Fonts

FontLibrary &FontLibrary::instance() {
    static FontLibrary *lib = new FontLibrary;
    return *lib;
}

FontLibrary::FontLibrary() {
    debounce_.setSingleShot(true);
    debounce_.setInterval(1500);   // an installer copies several files: look once they're all there
    connect(&debounce_, &QTimer::timeout, this, [this] { rescan(); });
}

void FontLibrary::addFolder(const QString &dir) {
    if (!extra_.contains(dir)) extra_ << dir;
    if (watcher_ && QFileInfo(dir).isDir()) watcher_->addPath(dir);
}

void FontLibrary::start() {
    if (started_) return;
    started_ = true;
    QDir().mkpath(Fonts::pillarFolder());
    watch();
    rescan();
}

void FontLibrary::watch() {
    if (!watcher_) {
        watcher_ = new QFileSystemWatcher(this);
        connect(watcher_, &QFileSystemWatcher::directoryChanged, this, [this] { debounce_.start(); });
    }
    QStringList dirs = Fonts::folders() + extra_;
    for (const QString &d : dirs)
        if (QFileInfo(d).isDir() && !watcher_->directories().contains(d)) watcher_->addPath(d);
}

void FontLibrary::rescan(std::function<void(const QStringList &)> done) {
    if (done) waiting_ << std::move(done);
    if (busy_) { again_ = true; return; }
    runScan();
}

void FontLibrary::runScan() {
    busy_ = true;
    again_ = false;
    if (watcher_) watch();   // folders that didn't exist before (the user's font folder after a first install)
    const QStringList dirs = Fonts::folders() + extra_;
    const QHash<QString, qint64> seen = seen_;
    QPointer<FontLibrary> self(this);
    QThreadPool::globalInstance()->start([self, dirs, seen] {
        QList<Found> found;
        for (const QString &d : dirs) {
            QDirIterator it(d, QDir::Files | QDir::Readable, QDirIterator::Subdirectories);
            while (it.hasNext()) {
                const QString p = it.next();
                const QFileInfo fi = it.fileInfo();
                if (!kExt.contains(fi.suffix().toLower())) continue;
                const qint64 stamp = fi.size() ^ (fi.lastModified().toMSecsSinceEpoch() << 20);
                if (seen.value(p, -1) == stamp) continue;
                found.push_back({p, stamp, Fonts::familiesInFile(p)});
            }
        }
        QMetaObject::invokeMethod(QCoreApplication::instance(), [self, found] {
            if (self) self->apply(found);
        }, Qt::QueuedConnection);
    });
}

void FontLibrary::apply(const QList<Found> &found) {
    QSet<QString> known;
    for (const QString &f : QFontDatabase::families()) known.insert(f.toLower());
    QStringList added;
    for (const Found &f : found) {
        seen_.insert(f.path, f.stamp);
        if (f.families.isEmpty()) continue;
        fams_.insert(f.path, f.families);
        bool have = false;
        for (const QString &fam : f.families) have = have || known.contains(fam.toLower());
        if (have) continue;
        const int id = QFontDatabase::addApplicationFont(f.path);
        if (id < 0) continue;
        for (const QString &fam : QFontDatabase::applicationFontFamilies(id)) {
            known.insert(fam.toLower());
            if (!added.contains(fam)) added << fam;
        }
        for (const QString &fam : f.families) known.insert(fam.toLower());
    }
    added.sort(Qt::CaseInsensitive);
    added_ += added;
    const bool first = first_;
    first_ = false;
    busy_ = false;
    if (!added.isEmpty()) emit fontsAdded(added, first);
    if (again_) { runScan(); return; }
    const auto waiting = std::move(waiting_);
    waiting_.clear();
    for (const auto &cb : waiting) cb(added);
}

QStringList FontLibrary::addFiles(const QStringList &files, QString *error) {
    const QString dir = Fonts::pillarFolder();
    QDir().mkpath(dir);
    QStringList families, bad;
    QSet<QString> known;
    for (const QString &f : QFontDatabase::families()) known.insert(f.toLower());
    for (const QString &src : files) {
        const QStringList fams = Fonts::familiesInFile(src);
        if (fams.isEmpty()) { bad << QFileInfo(src).fileName(); continue; }
        const QString dst = QDir(dir).filePath(QFileInfo(src).fileName());
        if (QFileInfo(src).absoluteFilePath() != QFileInfo(dst).absoluteFilePath()) {
            QFile::remove(dst);
            if (!QFile::copy(src, dst)) { bad << QFileInfo(src).fileName(); continue; }
        }
        bool have = false;
        for (const QString &fam : fams) have = have || known.contains(fam.toLower());
        if (!have) {
            const int id = QFontDatabase::addApplicationFont(dst);
            if (id < 0) { bad << QFileInfo(src).fileName(); continue; }
            for (const QString &fam : QFontDatabase::applicationFontFamilies(id)) {
                known.insert(fam.toLower());
                if (!added_.contains(fam)) added_ << fam;
            }
        }
        fams_.insert(QFileInfo(dst).filePath(), fams);
        const QFileInfo di(dst);
        seen_.insert(di.filePath(), di.size() ^ (di.lastModified().toMSecsSinceEpoch() << 20));
        families << fams.first();
    }
    if (error) *error = bad.isEmpty() ? QString() : "Not a font Pillar can use: " + bad.join(", ");
    if (!families.isEmpty()) emit fontsAdded(families, false);
    return families;
}

QString FontLibrary::shareableFile(const QString &family) const {
    const QString want = family.trimmed();
    if (want.isEmpty()) return {};
    const QString mine = QDir::cleanPath(Fonts::pillarFolder()) + "/", home = QDir::cleanPath(QDir::homePath()) + "/";
    QString best;
    for (auto it = fams_.cbegin(); it != fams_.cend(); ++it) {
        bool has = false;
        for (const QString &f : it.value()) has = has || f.compare(want, Qt::CaseInsensitive) == 0;
        if (!has || !QFileInfo::exists(it.key())) continue;
        const QString p = QDir::cleanPath(it.key());
        if (p.startsWith(mine)) return p;   // Pillar's own copy first
        if (p.startsWith(home) && best.isEmpty()) best = p;
    }
    return best;
}
