#include "Bible.h"

#include "Store.h"

#include <QCoreApplication>
#include <QDir>
#include <QDateTime>
#include <QHash>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

namespace {

std::shared_ptr<Bible> fromJson(const Json &j, const QString &fallbackId) {
    auto b = std::make_shared<Bible>();
    b->id = pj::str(j, "id", fallbackId);
    b->name = pj::str(j, "name", b->id);
    b->lang = pj::str(j, "lang");
    b->copyright = pj::str(j, "copyright");
    const Json &books = pj::at(j, "books");
    if (!books.is_array()) return nullptr;
    b->books.reserve(books.size());
    for (const auto &bk : books) {
        BibleBook book;
        book.name = pj::str(bk, "name");
        for (const auto &ch : pj::at(bk, "chapters")) {
            std::vector<QString> verses;
            if (ch.is_array()) {
                verses.reserve(ch.size());
                for (const auto &v : ch) verses.push_back(v.is_string() ? qs(v.get<std::string>()) : pj::str(v, "text"));
            }
            book.chapters.push_back(std::move(verses));
        }
        b->books.push_back(std::move(book));
    }
    return b;
}

bool readJsonFile(const QString &file, Json &out, QString *error) {
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = f.errorString();
        return false;
    }
    QByteArray data = f.readAll();
    if (data.startsWith("\xEF\xBB\xBF")) data.remove(0, 3);   // UTF-8 BOM
    try {
        out = Json::parse(data.constData(), data.constData() + data.size());
        return true;
    } catch (const std::exception &e) {
        if (error) *error = QString::fromUtf8(e.what());
        return false;
    }
}

}  // namespace

const std::vector<Bible::Row> &Bible::index() const {
    if (index_.empty()) {
        for (int bi = 0; bi < int(books.size()); ++bi)
            for (int ci = 0; ci < int(books[bi].chapters.size()); ++ci)
                for (int vi = 0; vi < int(books[bi].chapters[ci].size()); ++vi)
                    index_.push_back({bi, ci + 1, vi + 1, ' ' + searchNorm(books[bi].chapters[ci][vi]) + ' '});
    }
    return index_;
}

const QString *Bible::verse(int book, int chapter, int verse) const {
    if (book < 0 || book >= int(books.size())) return nullptr;
    const auto &chs = books[book].chapters;
    if (chapter < 1 || chapter > int(chs.size())) return nullptr;
    if (verse < 1 || verse > int(chs[chapter - 1].size())) return nullptr;
    return &chs[chapter - 1][verse - 1];
}

int Bible::chapterCount(int book) const { return book >= 0 && book < int(books.size()) ? int(books[book].chapters.size()) : 0; }

int Bible::verseCount(int book, int chapter) const {
    if (chapter < 1 || chapter > chapterCount(book)) return 0;
    return int(books[book].chapters[chapter - 1].size());
}

const std::vector<BibleInfo> &BibleLibrary::builtins() {
    static const std::vector<BibleInfo> list = {
        {"KJV", "King James Version", "en", "", true},
        {"KRV", QString::fromUtf8("개역한글 (Korean Revised, 1961)"), "ko", "", true},
        {"JA1955", QString::fromUtf8("口語訳 (Japanese Colloquial, 1955)"), "ja", "", true}};
    return list;
}

QString BibleLibrary::builtinDir() {
    // Next to the program (installed), or in the source tree's "bibles" folder while developing
    QDir app(QCoreApplication::applicationDirPath());
    for (const QString &rel : {QString("bibles"), QString("../bibles"), QString("../../bibles"), QString("../share/pillar/bibles")})
        if (QFileInfo::exists(app.filePath(rel + "/KJV.json"))) return QDir::cleanPath(app.filePath(rel));
#ifdef PILLAR_SOURCE_BIBLES
    return QString(PILLAR_SOURCE_BIBLES);
#else
    return app.filePath("bibles");
#endif
}

QString BibleLibrary::importDir() { return Store::dataDir() + "/bibles"; }

bool BibleLibrary::isImported(const QString &file) {
    auto real = [](const QString &p) {
        const QFileInfo fi(p);
        const QString c = fi.canonicalFilePath();
        return QDir::cleanPath(c.isEmpty() ? fi.absoluteFilePath() : c);
    };
#ifdef Q_OS_WIN
    const Qt::CaseSensitivity cs = Qt::CaseInsensitive;
#else
    const Qt::CaseSensitivity cs = Qt::CaseSensitive;
#endif
    return real(QFileInfo(file).absolutePath()).compare(real(importDir()), cs) == 0;
}

QString BibleLibrary::optionalDir() { return builtinDir() + "/optional"; }

bool BibleLibrary::readHeader(const QString &file, BibleInfo &out) {
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) return false;
    // Pillar's own Bible files start {"id":…,"name":…,"lang":…; other files are read whole
    const QString head = QString::fromUtf8(f.read(4096));
    static const QRegularExpression key(R"re("(id|name|lang)"\s*:\s*"((?:[^"\\]|\\.)*)")re");
    const int books = head.indexOf("\"books\"");
    QString id, name, lang;
    for (auto it = key.globalMatch(books >= 0 ? head.left(books) : head); it.hasNext();) {
        const auto m = it.next();
        const QString v = m.captured(2).replace("\\\"", "\"").replace("\\\\", "\\");
        if (m.captured(1) == "id" && id.isEmpty()) id = v;
        else if (m.captured(1) == "name" && name.isEmpty()) name = v;
        else if (m.captured(1) == "lang" && lang.isEmpty()) lang = v;
    }
    if (id.isEmpty() || name.isEmpty()) {
        f.close();
        Json j;
        if (!readJsonFile(file, j, nullptr) || !j.is_object()) return false;
        id = pj::str(j, "id", QFileInfo(file).completeBaseName());
        name = pj::str(j, "name", QFileInfo(file).fileName());
        lang = pj::str(j, "lang");
    }
    out.id = id;
    out.name = name;
    out.lang = lang;
    out.file = file;
    return true;
}

std::vector<BibleInfo> BibleLibrary::files() const {
    // the three that come with Pillar, then the others in the program's folder (optional Bibles the
    // installer added), then the data folder (imported, or added from Pillar), each id once
    std::vector<BibleInfo> out;
    auto have = [&](const QString &id) {
        for (const BibleInfo &o : out) if (o.id == id) return true;
        return false;
    };
    for (BibleInfo bi : builtins()) {
        bi.file = builtinDir() + "/" + bi.id + ".json";
        if (QFileInfo::exists(bi.file)) out.push_back(bi);
    }
    // headers are cached by file, size and time, so listing stays quick with many Bibles
    static QHash<QString, std::pair<QString, BibleInfo>> seen;
    for (const QString &dirPath : {builtinDir(), importDir()}) {
        QDir dir(dirPath);
        for (const QFileInfo &fi : dir.entryInfoList({"*.json"}, QDir::Files, QDir::Name)) {
            const QString stamp = QString::number(fi.size()) + "/" + QString::number(fi.lastModified().toMSecsSinceEpoch());
            BibleInfo info;
            auto c = seen.constFind(fi.absoluteFilePath());
            if (c != seen.constEnd() && c->first == stamp) info = c->second;
            else {
                if (!readHeader(fi.absoluteFilePath(), info)) continue;
                seen.insert(fi.absoluteFilePath(), {stamp, info});
            }
            if (info.id.isEmpty() || have(info.id)) continue;
            out.push_back(info);
        }
    }
    return out;
}

std::vector<BibleInfo> BibleLibrary::list() const {
    std::vector<BibleInfo> out = files();
    if (onlineList)
        for (BibleInfo bi : onlineList()) {
            bool clash = false;
            for (const BibleInfo &o : out) clash = clash || o.id == bi.id;
            bi.online = true;
            if (!clash) out.push_back(bi);
        }
    return out;
}

std::shared_ptr<Bible> BibleLibrary::loadFile(const QString &file, QString *error) {
    Json j;
    if (!readJsonFile(file, j, error)) return nullptr;
    return fromJson(j, QFileInfo(file).completeBaseName());
}

void BibleLibrary::forget(const QString &id) {
    for (auto it = cache_.begin(); it != cache_.end();)
        if (it->first == id) it = cache_.erase(it);
        else ++it;
}

std::shared_ptr<Bible> BibleLibrary::load(const QString &id, QString *error) {
    for (auto &[k, b] : cache_)
        if (k == id) return b;
    std::shared_ptr<Bible> bible;
    for (const BibleInfo &bi : files()) {
        if (bi.id != id) continue;
        Json j;
        if (readJsonFile(bi.file, j, error)) {
            bible = fromJson(j, id);
            if (bible) {
                bible->id = id;
                if (bible->lang.isEmpty()) bible->lang = bi.lang;
            }
        }
        break;
    }
    if (!bible && onlineLoad)
        if (auto b = onlineLoad(id)) return b;   // not kept here: the online client owns it
    if (!bible) {
        if (error && error->isEmpty()) *error = "Bible not found: " + id;
        return nullptr;
    }
    cache_.push_back({id, bible});
    return bible;
}

Json BibleLibrary::normalize(const Json &raw, const QString &fallbackId) {
    QString idSrc = pj::str(raw, "id");
    if (idSrc.isEmpty()) idSrc = pj::str(raw, "abbreviation");
    if (idSrc.isEmpty()) idSrc = pj::str(raw, "translation");
    if (idSrc.isEmpty()) idSrc = fallbackId;
    static const QRegularExpression bad("[^A-Z0-9_-]");
    QString id = idSrc.toUpper().remove(bad);
    if (id.isEmpty()) id = "BIBLE";
    QString name = pj::str(raw, "name");
    if (name.isEmpty()) name = pj::str(raw, "translation", id);

    // Format A: already ours, or [{name, chapters:[[...]]}]
    const Json &arr = raw.is_array() ? raw : pj::at(raw, "books");
    if (arr.is_array() && !arr.empty() && pj::at(arr[0], "chapters").is_array()) {
        Json books = Json::array();
        for (const auto &b : arr) {
            Json book = {{"name", ss(pj::str(b, "name", pj::str(b, "book")))}, {"chapters", Json::array()}};
            for (const auto &c : pj::at(b, "chapters")) {
                Json verses = Json::array();
                const Json &list = c.is_array() ? c : pj::at(c, "verses");
                for (const auto &v : list) verses.push_back(v.is_string() ? v.get<std::string>() : ss(pj::str(v, "text")));
                book["chapters"].push_back(verses);
            }
            books.push_back(book);
        }
        return {{"id", ss(id)}, {"name", ss(name)}, {"books", books}};
    }
    // Format B: flat verse list [{book_name|book, chapter, verse, text}]
    const Json &verses = raw.is_array() ? raw : pj::at(raw, "verses");
    if (verses.is_array() && !verses.empty() && !pj::at(verses[0], "text").is_null()) {
        std::vector<std::pair<QString, std::vector<std::vector<QString>>>> books;
        for (const auto &v : verses) {
            QString bn = pj::str(v, "book_name");
            if (bn.isEmpty()) bn = pj::str(v, "book");
            if (bn.isEmpty()) bn = pj::str(v, "name");
            auto it = std::find_if(books.begin(), books.end(), [&](auto &p) { return p.first == bn; });
            if (it == books.end()) { books.push_back({bn, {}}); it = books.end() - 1; }
            int c = pj::integer(v, "chapter") - 1, n = pj::integer(v, "verse") - 1;
            if (c < 0 || n < 0) continue;
            if (int(it->second.size()) <= c) it->second.resize(c + 1);
            auto &ch = it->second[c];
            if (int(ch.size()) <= n) ch.resize(n + 1);
            ch[n] = pj::str(v, "text").trimmed();
        }
        Json out = Json::array();
        for (auto &[bn, chs] : books) {
            Json book = {{"name", ss(bn)}, {"chapters", Json::array()}};
            for (auto &ch : chs) {
                Json vs = Json::array();
                for (auto &t : ch) vs.push_back(ss(t));
                book["chapters"].push_back(vs);
            }
            out.push_back(book);
        }
        return {{"id", ss(id)}, {"name", ss(name)}, {"books", out}};
    }
    throw std::runtime_error("Unrecognised Bible JSON format");
}

bool BibleLibrary::importFile(const QString &file, BibleInfo &out, QString *error) {
    Json raw;
    if (!readJsonFile(file, raw, error)) return false;
    Json b;
    try {
        b = normalize(raw, QFileInfo(file).completeBaseName());
    } catch (const std::exception &e) {
        if (error) *error = QString::fromUtf8(e.what());
        return false;
    }
    QDir().mkpath(importDir());
    QFile f(importDir() + "/" + qs(b["id"].get<std::string>()) + ".json");
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error) *error = f.errorString();
        return false;
    }
    f.write(QByteArray::fromStdString(b.dump()));
    out.id = qs(b["id"].get<std::string>());
    out.name = qs(b["name"].get<std::string>());
    // forget any cached copy with the same id
    cache_.erase(std::remove_if(cache_.begin(), cache_.end(), [&](auto &p) { return p.first == out.id; }), cache_.end());
    return true;
}

QString searchNorm(const QString &t) {
    static const QRegularExpression keep(R"([^\p{L}\p{N}' ])", QRegularExpression::UseUnicodePropertiesOption);
    static const QRegularExpression ws(R"(\s+)");
    // accents on Latin letters don't matter (Spanish: "jehova" finds "Jehová"); Korean and Japanese are untouched
    static const QRegularExpression accents("[\\x{0300}-\\x{036f}]");
    QString s = t.normalized(QString::NormalizationForm_KD).remove(accents).normalized(QString::NormalizationForm_KC).toLower();
    s.replace(keep, " ");
    s.replace(ws, " ");
    return s.trimmed();
}

bool isCJK(const QString &w) {
    for (QChar ch : w) {
        ushort u = ch.unicode();
        if ((u >= 0x3040 && u <= 0x30ff) || (u >= 0x3400 && u <= 0x9fff) || (u >= 0xac00 && u <= 0xd7af)) return true;
    }
    return false;
}

SearchResult searchBible(const Bible &bible, const QString &q, int limit) {
    SearchResult r;
    static const QRegularExpression phraseRe(QString::fromUtf8("^[\"“「『].*[\"”」』]$"));
    static const QRegularExpression quotes(QString::fromUtf8("[\"“”「」『』]"));
    r.phrase = phraseRe.match(q).hasMatch();
    QString stripped = q;
    stripped.remove(quotes);
    const QString clean = searchNorm(stripped);
    QStringList words = clean.split(' ', Qt::SkipEmptyParts);
    if (words.isEmpty()) return r;
    r.terms = r.phrase ? QStringList{clean} : words;
    // Korean/Japanese have no reliable word spaces (particles attach to words), so CJK terms match anywhere
    QStringList needles;
    for (const QString &w : words) needles << (isCJK(w) ? w : ' ' + w);
    const QString phraseNeedle = isCJK(clean) ? clean : ' ' + clean + ' ';
    for (const auto &row : bible.index()) {
        bool ok = true;
        if (r.phrase) ok = row.norm.contains(phraseNeedle);
        else
            for (const QString &n : needles)
                if (!row.norm.contains(n)) { ok = false; break; }
        if (!ok) continue;
        ++r.total;
        if (int(r.hits.size()) < limit) r.hits.push_back({row.book, row.chapter, row.verse});
    }
    return r;
}
