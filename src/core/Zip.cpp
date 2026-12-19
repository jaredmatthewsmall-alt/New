#include "Zip.h"

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

#include <cstring>

// ----- inflate (RFC 1951), streaming: input read in blocks, output kept to the last 32 KB -----
namespace {

struct BitIn {
    QIODevice *dev;
    quint64 left;               // compressed bytes not yet read from the device
    QByteArray buf;
    int pos = 0;
    quint32 bitbuf = 0;
    int bitcnt = 0;
    bool err = false;

    int byte() {
        if (pos >= buf.size()) {
            if (!left) { err = true; return 0; }
            buf = dev->read(qint64(qMin<quint64>(left, 1 << 16)));
            if (buf.isEmpty()) { err = true; left = 0; return 0; }
            left -= quint64(buf.size());
            pos = 0;
        }
        return uchar(buf[pos++]);
    }
    int bits(int need) {
        quint32 v = bitbuf;
        while (bitcnt < need) {
            v |= quint32(byte()) << bitcnt;
            bitcnt += 8;
        }
        bitbuf = need >= 32 ? 0 : v >> need;
        bitcnt -= need;
        return int(v & ((1u << need) - 1));
    }
};

struct Out {
    QIODevice *dev;
    QByteArray win;             // everything not yet written, plus the last 32 KB already written
    qsizetype written = 0;      // bytes of `win` already on the device
    bool err = false;

    void put(char c) {
        win.append(c);
        if (win.size() >= (1 << 20) + (1 << 15)) flush(false);
    }
    void flush(bool all) {
        const qsizetype upTo = all ? win.size() : win.size() - (1 << 15);
        if (upTo > written) {
            if (dev->write(win.constData() + written, upTo - written) != upTo - written) err = true;
            written = upTo;
        }
        if (!all && written > 0) {   // keep only the window
            const qsizetype drop = written;
            win.remove(0, drop);
            written = 0;
        }
    }
};

struct Huff {
    short count[16];
    short sym[320];
};

int build(Huff &h, const short *length, int n) {
    std::memset(h.count, 0, sizeof h.count);
    for (int s = 0; s < n; ++s) h.count[length[s]]++;
    if (h.count[0] == n) return 0;
    int left = 1;
    for (int len = 1; len < 16; ++len) {
        left <<= 1;
        left -= h.count[len];
        if (left < 0) return left;   // over-subscribed
    }
    short offs[16];
    offs[1] = 0;
    for (int len = 1; len < 15; ++len) offs[len + 1] = short(offs[len] + h.count[len]);
    for (int s = 0; s < n; ++s)
        if (length[s]) h.sym[offs[length[s]]++] = short(s);
    return left;
}

int decode(BitIn &s, const Huff &h) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len < 16; ++len) {
        code |= s.bits(1);
        const int count = h.count[len];
        if (code - count < first) return h.sym[index + (code - first)];
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
        if (s.err) return -1;
    }
    return -1;
}

bool codes(BitIn &s, Out &o, const Huff &lencode, const Huff &distcode) {
    static const short lbase[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static const short lext[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static const int dbase[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    static const short dext[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
    for (;;) {
        int sym = decode(s, lencode);
        if (sym < 0 || s.err) return false;
        if (sym < 256) { o.put(char(sym)); continue; }
        if (sym == 256) return true;
        sym -= 257;
        if (sym >= 29) return false;
        const int len = lbase[sym] + s.bits(lext[sym]);
        const int dsym = decode(s, distcode);
        if (dsym < 0 || dsym >= 30) return false;
        const qsizetype dist = dbase[dsym] + s.bits(dext[dsym]);
        if (s.err || dist > o.win.size()) return false;
        for (int k = 0; k < len; ++k) o.put(o.win.at(o.win.size() - dist));
    }
}

bool fixedBlock(BitIn &s, Out &o) {
    static Huff lencode, distcode;
    static bool made = false;
    if (!made) {
        short lengths[288];
        int sym = 0;
        for (; sym < 144; ++sym) lengths[sym] = 8;
        for (; sym < 256; ++sym) lengths[sym] = 9;
        for (; sym < 280; ++sym) lengths[sym] = 7;
        for (; sym < 288; ++sym) lengths[sym] = 8;
        build(lencode, lengths, 288);
        for (sym = 0; sym < 30; ++sym) lengths[sym] = 5;
        build(distcode, lengths, 30);
        made = true;
    }
    return codes(s, o, lencode, distcode);
}

bool dynamicBlock(BitIn &s, Out &o) {
    static const short order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    short lengths[320];
    const int nlen = s.bits(5) + 257, ndist = s.bits(5) + 1, ncode = s.bits(4) + 4;
    if (nlen > 286 || ndist > 30) return false;
    int index = 0;
    for (; index < ncode; ++index) lengths[order[index]] = short(s.bits(3));
    for (; index < 19; ++index) lengths[order[index]] = 0;
    Huff lencode, distcode;
    if (build(lencode, lengths, 19) != 0) return false;
    index = 0;
    while (index < nlen + ndist) {
        int sym = decode(s, lencode);
        if (sym < 0 || s.err) return false;
        if (sym < 16) { lengths[index++] = short(sym); continue; }
        short len = 0;
        if (sym == 16) {
            if (index == 0) return false;
            len = lengths[index - 1];
            sym = 3 + s.bits(2);
        } else if (sym == 17) sym = 3 + s.bits(3);
        else sym = 11 + s.bits(7);
        if (index + sym > nlen + ndist) return false;
        while (sym--) lengths[index++] = len;
    }
    if (lengths[256] == 0) return false;
    if (build(lencode, lengths, nlen) < 0) return false;
    if (build(distcode, lengths + nlen, ndist) < 0) return false;
    return codes(s, o, lencode, distcode);
}

}  // namespace

bool inflateRaw(QIODevice *in, quint64 packed, QIODevice *out) {
    BitIn s{in, packed};
    Out o{out};
    int last;
    do {
        last = s.bits(1);
        const int type = s.bits(2);
        bool ok = false;
        if (type == 0) {   // stored
            s.bitbuf = 0;
            s.bitcnt = 0;
            const int a = s.byte(), b = s.byte(), c = s.byte(), d = s.byte();
            const int len = a | (b << 8);
            if (s.err || (c | (d << 8)) != (~len & 0xffff)) return false;
            for (int k = 0; k < len; ++k) o.put(char(s.byte()));
            ok = !s.err;
        } else if (type == 1) ok = fixedBlock(s, o);
        else if (type == 2) ok = dynamicBlock(s, o);
        if (!ok || s.err) return false;
    } while (!last);
    o.flush(true);
    return !o.err;
}

// ----- the archive -----
namespace {
quint16 le16(const uchar *p) { return quint16(p[0] | (p[1] << 8)); }
quint32 le32(const uchar *p) { return quint32(p[0]) | (quint32(p[1]) << 8) | (quint32(p[2]) << 16) | (quint32(p[3]) << 24); }
quint64 le64(const uchar *p) { return quint64(le32(p)) | (quint64(le32(p + 4)) << 32); }
}  // namespace

ZipReader::ZipReader(const QString &path) : f_(new QFile(path)) {
    if (!f_->open(QIODevice::ReadOnly)) { err_ = f_->errorString(); return; }
    ok_ = readDirectory();
}

ZipReader::~ZipReader() { delete f_; }

bool ZipReader::readDirectory() {
    const qint64 size = f_->size();
    if (size < 22) { err_ = "not a zip file"; return false; }
    const qint64 tail = qMin<qint64>(size, 65535 + 22);
    f_->seek(size - tail);
    const QByteArray t = f_->read(tail);
    const auto *p = reinterpret_cast<const uchar *>(t.constData());
    qint64 eocd = -1;
    for (qint64 i = t.size() - 22; i >= 0; --i)
        if (le32(p + i) == 0x06054b50) { eocd = i; break; }
    if (eocd < 0) { err_ = "not a zip file"; return false; }
    quint64 count = le16(p + eocd + 10), cdSize = le32(p + eocd + 12), cdOff = le32(p + eocd + 16);
    if ((count == 0xffff || cdOff == 0xffffffffu) && eocd >= 20 && le32(p + eocd - 20) == 0x07064b50) {   // Zip64
        f_->seek(qint64(le64(p + eocd - 20 + 8)));
        const QByteArray z = f_->read(56);
        const auto *q = reinterpret_cast<const uchar *>(z.constData());
        if (z.size() == 56 && le32(q) == 0x06064b50) {
            count = le64(q + 32);
            cdSize = le64(q + 40);
            cdOff = le64(q + 48);
        }
    }
    if (cdOff + cdSize > quint64(size) || cdSize > (256u << 20)) { err_ = "damaged zip file"; return false; }
    f_->seek(qint64(cdOff));
    const QByteArray cd = f_->read(qint64(cdSize));
    const auto *c = reinterpret_cast<const uchar *>(cd.constData());
    qsizetype at = 0;
    for (quint64 k = 0; k < count && at + 46 <= cd.size(); ++k) {
        if (le32(c + at) != 0x02014b50) break;
        Entry e;
        const quint16 flags = le16(c + at + 8);
        e.method = le16(c + at + 10);
        e.packed = le32(c + at + 20);
        e.size = le32(c + at + 24);
        const int nameLen = le16(c + at + 28), extraLen = le16(c + at + 30), commentLen = le16(c + at + 32);
        e.localOffset = le32(c + at + 42);
        if (at + 46 + nameLen + extraLen > cd.size()) break;
        const QByteArray rawName = cd.mid(at + 46, nameLen);
        e.name = (flags & 0x800) ? QString::fromUtf8(rawName) : QString::fromLatin1(rawName);
        e.name.replace('\\', '/');
        // Zip64 sizes and offset
        qsizetype x = at + 46 + nameLen;
        const qsizetype xEnd = x + extraLen;
        while (x + 4 <= xEnd) {
            const int id = le16(c + x), len = le16(c + x + 2);
            if (id == 1) {
                qsizetype y = x + 4;
                if (e.size == 0xffffffffu && y + 8 <= x + 4 + len) { e.size = le64(c + y); y += 8; }
                if (e.packed == 0xffffffffu && y + 8 <= x + 4 + len) { e.packed = le64(c + y); y += 8; }
                if (e.localOffset == 0xffffffffu && y + 8 <= x + 4 + len) e.localOffset = le64(c + y);
            }
            x += 4 + len;
        }
        if (!(flags & 1)) entries_ << e;   // encrypted entries are left out
        at += 46 + nameLen + extraLen + commentLen;
    }
    return true;
}

bool ZipReader::extract(const Entry &e, QIODevice *out) {
    if (!ok_ || e.isDir()) return false;
    f_->seek(qint64(e.localOffset));
    const QByteArray h = f_->read(30);
    const auto *p = reinterpret_cast<const uchar *>(h.constData());
    if (h.size() < 30 || le32(p) != 0x04034b50) return false;
    f_->seek(qint64(e.localOffset) + 30 + le16(p + 26) + le16(p + 28));
    if (e.method == 0) {
        quint64 left = e.packed;
        while (left) {
            const QByteArray b = f_->read(qint64(qMin<quint64>(left, 1 << 20)));
            if (b.isEmpty() || out->write(b) != b.size()) return false;
            left -= quint64(b.size());
        }
        return true;
    }
    if (e.method == 8) return inflateRaw(f_, e.packed, out);
    return false;
}

QByteArray ZipReader::read(const Entry &e, quint64 maxSize) {
    if (e.size > maxSize) return {};
    QByteArray data;
    QBuffer b(&data);
    b.open(QIODevice::WriteOnly);
    if (!extract(e, &b)) return {};
    return data;
}

QStringList ZipReader::extractAll(const QString &dir) {
    QStringList files;
    const QString root = QDir::cleanPath(QDir(dir).absolutePath());
    for (const Entry &e : entries_) {
        if (e.isDir() || e.name.startsWith("__MACOSX/") || e.name.contains("/._") || e.name.startsWith("._")) continue;
        QString rel = e.name;
        while (rel.startsWith('/')) rel.remove(0, 1);
        if (rel.size() > 1 && rel[1] == ':') rel.remove(0, 2);   // a drive letter
        const QString path = QDir::cleanPath(root + "/" + rel);
        if (!path.startsWith(root + "/")) continue;   // would land outside the folder
        QDir().mkpath(QFileInfo(path).absolutePath());
        QSaveFile out(path);
        if (!out.open(QIODevice::WriteOnly)) continue;
        if (extract(e, &out) && out.commit()) files << path;
        else out.cancelWriting();
    }
    return files;
}

// =====================================================================================
// writing
// =====================================================================================
quint32 crc32Update(quint32 crc, const char *data, qint64 n) {
    static quint32 table[256];
    static bool made = false;
    if (!made) {
        for (quint32 i = 0; i < 256; ++i) {
            quint32 c = i;
            for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        made = true;
    }
    crc = ~crc;
    for (qint64 i = 0; i < n; ++i) crc = table[(crc ^ quint8(data[i])) & 0xff] ^ (crc >> 8);
    return ~crc;
}

namespace {
void le16(QByteArray &b, quint16 v) { b.append(char(v & 0xff)).append(char(v >> 8)); }
void le32(QByteArray &b, quint32 v) { for (int i = 0; i < 4; ++i) b.append(char((v >> (8 * i)) & 0xff)); }
}  // namespace

ZipWriter::ZipWriter(const QString &path) : f_(new QFile(path)) {
    ok_ = f_->open(QIODevice::WriteOnly | QIODevice::Truncate);
    if (!ok_) err_ = f_->errorString();
}

ZipWriter::~ZipWriter() {
    if (ok_) close();
    delete f_;
}

bool ZipWriter::writeLocal(const QByteArray &name, quint16 method, quint32 crc, quint32 packed, quint32 size) {
    QByteArray h;
    le32(h, 0x04034b50);
    le16(h, 20);          // version needed
    le16(h, 0x0800);      // names are UTF-8
    le16(h, method);
    le16(h, 0);           // time
    le16(h, 0x21);        // date: 1980-01-01
    le32(h, crc);
    le32(h, packed);
    le32(h, size);
    le16(h, quint16(name.size()));
    le16(h, 0);
    h += name;
    return f_->write(h) == h.size();
}

bool ZipWriter::addData(const QString &nameIn, const QByteArray &data, bool compress) {
    if (!ok_) return false;
    Written w;
    w.name = nameIn.toUtf8();
    w.size = quint32(data.size());
    w.crc = crc32Update(0, data.constData(), data.size());
    w.offset = quint32(f_->pos());
    QByteArray body = data;
    w.method = 0;
    if (compress && data.size() > 64) {
        // qCompress gives a 4-byte length, then a zlib stream: 2-byte header, raw deflate, 4-byte Adler-32
        const QByteArray z = qCompress(data, 9);
        if (z.size() > 10 && z.size() - 10 < data.size()) {
            body = z.mid(6, z.size() - 10);
            w.method = 8;
        }
    }
    w.packed = quint32(body.size());
    if (!writeLocal(w.name, w.method, w.crc, w.packed, w.size) || f_->write(body) != body.size()) { err_ = f_->errorString(); return ok_ = false; }
    done_ << w;
    return true;
}

bool ZipWriter::addFile(const QString &name, const QString &path) {
    if (!ok_) return false;
    QFile in(path);
    if (!in.open(QIODevice::ReadOnly)) { err_ = in.errorString(); return false; }
    if (in.size() >= 0xffffffffLL) { err_ = "too large"; return false; }
    // CRC first (stored entries need it in the header before the data)
    quint32 crc = 0;
    QByteArray buf;
    while (!(buf = in.read(1 << 20)).isEmpty()) crc = crc32Update(crc, buf.constData(), buf.size());
    Written w;
    w.name = name.toUtf8();
    w.crc = crc;
    w.size = w.packed = quint32(in.size());
    w.offset = quint32(f_->pos());
    if (!writeLocal(w.name, 0, w.crc, w.packed, w.size)) { err_ = f_->errorString(); return ok_ = false; }
    in.seek(0);
    while (!(buf = in.read(1 << 20)).isEmpty())
        if (f_->write(buf) != buf.size()) { err_ = f_->errorString(); return ok_ = false; }
    done_ << w;
    return true;
}

bool ZipWriter::close() {
    if (!ok_) return false;
    const quint32 start = quint32(f_->pos());
    QByteArray c;
    for (const Written &w : done_) {
        le32(c, 0x02014b50);
        le16(c, 20);
        le16(c, 20);
        le16(c, 0x0800);
        le16(c, w.method);
        le16(c, 0);
        le16(c, 0x21);
        le32(c, w.crc);
        le32(c, w.packed);
        le32(c, w.size);
        le16(c, quint16(w.name.size()));
        le16(c, 0);
        le16(c, 0);
        le16(c, 0);
        le16(c, 0);
        le32(c, 0);
        le32(c, w.offset);
        c += w.name;
    }
    const quint32 dirSize = quint32(c.size());
    le32(c, 0x06054b50);
    le16(c, 0);
    le16(c, 0);
    le16(c, quint16(done_.size()));
    le16(c, quint16(done_.size()));
    le32(c, dirSize);
    le32(c, start);
    le16(c, 0);
    const bool good = f_->write(c) == c.size() && f_->flush();
    if (!good) err_ = f_->errorString();
    f_->close();
    ok_ = false;
    return good;
}
