// Installed fonts: finds font files in the computer's font folders, the user's own font folder and
// Pillar's "fonts" folder, and adds to Pillar's font lists any that Qt doesn't list yet (a font
// installed while Pillar is open, one installed only for this user, or one put in Pillar's folder so
// it travels with a portable copy). It watches those folders, so a newly installed font shows up by
// itself. Font files are read in the background: only each file's name table, not the whole font.
#pragma once

#include <QHash>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <functional>

class QFileSystemWatcher;

namespace Fonts {
// The family names in a font file (.ttf, .otf, .ttc, .otc): name IDs 1 and 16, in every language
QStringList familiesInFile(const QString &path);
// Pillar's own font folder (<data folder>/fonts); fonts copied there are loaded at start
QString pillarFolder();
// The folders searched: the computer's, the user's, and Pillar's
QStringList folders();
// Is this family one Qt can draw with (installed or added)? Case doesn't matter.
bool isAvailable(const QString &family);
}  // namespace Fonts

class FontLibrary : public QObject {
    Q_OBJECT
public:
    static FontLibrary &instance();

    // First search (in the background) and start watching the font folders
    void start();
    // Search again; done(families added) runs on the GUI thread when finished
    void rescan(std::function<void(const QStringList &)> done = {});
    // Copy font files into Pillar's fonts folder and load them. Returns the families they hold
    // (installed or new); *error says what failed, if anything.
    QStringList addFiles(const QStringList &files, QString *error = nullptr);
    // Families added this session (not ones Qt already listed)
    QStringList added() const { return added_; }
    bool scanning() const { return busy_; }
    // The file holding this family, if it's one that may travel with an export: a font added to
    // Pillar's fonts folder or installed for this user only (not the computer's own fonts). "" if none.
    QString shareableFile(const QString &family) const;
    // Extra folders to search (for tests)
    void addFolder(const QString &dir);

signals:
    // New families are ready. firstScan: found by the search at start (no need to announce them)
    void fontsAdded(const QStringList &families, bool firstScan);

private:
    FontLibrary();
    void runScan();
    struct Found {
        QString path;
        qint64 stamp = 0;
        QStringList families;
    };
    void apply(const QList<Found> &found);
    void watch();

    QHash<QString, qint64> seen_;   // path -> size+time of the version looked at
    QHash<QString, QStringList> fams_;   // path -> the families in it
    QStringList added_, extra_;
    QList<std::function<void(const QStringList &)>> waiting_;
    QFileSystemWatcher *watcher_ = nullptr;
    QTimer debounce_;
    bool busy_ = false, again_ = false, started_ = false, first_ = true;
};
