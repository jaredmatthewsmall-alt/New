// Reading zip archives (ProPresenter bundles are zip files): the list of files, and unpacking one to
// disk. Stored and deflated entries, Zip64 included; no encryption. Self-contained (its own inflate),
// so it needs nothing beyond Qt Core.
#pragma once

#include <QIODevice>
#include <QList>
#include <QString>

class QFile;

class ZipReader {
public:
    struct Entry {
        QString name;           // path inside the archive, with '/' separators
        quint64 size = 0;       // unpacked
        quint64 packed = 0;
        quint64 localOffset = 0;
        int method = 0;         // 0 stored, 8 deflated
        bool isDir() const { return name.endsWith('/'); }
    };

    explicit ZipReader(const QString &path);
    ~ZipReader();
    bool isOpen() const { return ok_; }
    QString error() const { return err_; }
    const QList<Entry> &entries() const { return entries_; }

    // Unpack one entry into `out` (written from its current position)
    bool extract(const Entry &e, QIODevice *out);
    QByteArray read(const Entry &e, quint64 maxSize = 64ull << 20);
    // Unpack everything under `dir`, keeping the folders (names that would land outside `dir` are
    // skipped). Returns the files written.
    QStringList extractAll(const QString &dir);

private:
    bool readDirectory();
    QFile *f_ = nullptr;
    bool ok_ = false;
    QString err_;
    QList<Entry> entries_;
};

// Writing zip archives (Pillar's .pillarpack files): text is deflated, pictures and videos (already
// compressed) are stored. Files over 4 GB aren't supported.
class ZipWriter {
public:
    explicit ZipWriter(const QString &path);
    ~ZipWriter();
    bool isOpen() const { return ok_; }
    QString error() const { return err_; }
    bool addData(const QString &name, const QByteArray &data, bool compress = true);
    bool addFile(const QString &name, const QString &path);   // copied in pieces, never all in memory
    bool close();

private:
    struct Written {
        QByteArray name;
        quint32 crc = 0, packed = 0, size = 0, offset = 0;
        quint16 method = 0;
    };
    bool writeLocal(const QByteArray &name, quint16 method, quint32 crc, quint32 packed, quint32 size);
    QFile *f_ = nullptr;
    bool ok_ = false;
    QString err_;
    QList<Written> done_;
};

quint32 crc32Update(quint32 crc, const char *data, qint64 n);

// Raw deflate (RFC 1951) from `in` (exactly `packed` bytes) to `out`; false on damaged data
bool inflateRaw(QIODevice *in, quint64 packed, QIODevice *out);
