#include "OnlineBible.h"

#include "Store.h"

#include <QFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <algorithm>

namespace OnlineBible {

const char *const kEsvCopyright =
    "Scripture quotations are from the ESV\u00AE Bible (The Holy Bible, English Standard Version\u00AE), \u00A9 2001 by Crossway, "
    "a publishing ministry of Good News Publishers. Used by permission. All rights reserved. The ESV text may not be quoted "
    "in any publication made available to the public by a Creative Commons license. The ESV may not be translated into any "
    "other language.";

namespace {

const char *const kUsfm[66] = {
    "GEN", "EXO", "LEV", "NUM", "DEU", "JOS", "JDG", "RUT", "1SA", "2SA", "1KI", "2KI", "1CH", "2CH", "EZR", "NEH", "EST",
    "JOB", "PSA", "PRO", "ECC", "SNG", "ISA", "JER", "LAM", "EZK", "DAN", "HOS", "JOL", "AMO", "OBA", "JON", "MIC", "NAM",
    "HAB", "ZEP", "HAG", "ZEC", "MAL", "MAT", "MRK", "LUK", "JHN", "ACT", "ROM", "1CO", "2CO", "GAL", "EPH", "PHP", "COL",
    "1TH", "2TH", "1TI", "2TI", "TIT", "PHM", "HEB", "JAS", "1PE", "2PE", "1JN", "2JN", "3JN", "JUD", "REV"};

Json sourceJson(const Source &s) {
    return {{"id", ss(s.id)}, {"apiId", ss(s.apiId)}, {"name", ss(s.name)}, {"lang", ss(s.lang)}, {"copyright", ss(s.copyright)}};
}

int bookVerses(const Bible &b, int book) {
    int n = 0;
    for (const auto &ch : b.books[book].chapters) n += int(ch.size());
    return n;
}

}  // namespace

// ----- settings file -----
QString Config::file() { return Store::dataDir() + "/online-bibles.json"; }

Config Config::load() {
    Config c;
    QFile f(file());
    if (!f.open(QIODevice::ReadOnly)) return c;
    Json j = Json::parse(f.readAll().toStdString(), nullptr, false);
    if (!j.is_object()) return c;
    c.esvKey = pj::str(pj::at(j, "esv"), "key").trimmed();
    c.esvOn = pj::at(pj::at(j, "esv"), "on").is_boolean() ? pj::boolean(pj::at(j, "esv"), "on") : true;
    c.apiKey = pj::str(pj::at(j, "apiBible"), "key").trimmed();
    for (const auto &b : pj::at(pj::at(j, "apiBible"), "bibles")) {
        Source s;
        s.service = Service::ApiBible;
        s.id = pj::str(b, "id");
        s.apiId = pj::str(b, "apiId");
        s.name = pj::str(b, "name");
        s.lang = pj::str(b, "lang");
        s.copyright = pj::str(b, "copyright");
        if (!s.id.isEmpty() && !s.apiId.isEmpty()) c.apiBibles.push_back(s);
    }
    c.deviceId = pj::str(j, "deviceId");
    return c;
}

bool Config::save(QString *error) const {
    Json bibles = Json::array();
    for (const Source &s : apiBibles) bibles.push_back(sourceJson(s));
    Json j = {{"esv", {{"key", ss(esvKey)}, {"on", esvOn}}}, {"apiBible", {{"key", ss(apiKey)}, {"bibles", bibles}}}, {"deviceId", ss(deviceId)}};
    QSaveFile f(file());
    if (!f.open(QIODevice::WriteOnly)) {
        if (error) *error = f.errorString();
        return false;
    }
    f.write(QByteArray::fromStdString(j.dump(2)));
    if (!f.commit()) {
        if (error) *error = f.errorString();
        return false;
    }
    return true;
}

std::vector<Source> Config::sources() const {
    std::vector<Source> out;
    if (!esvKey.isEmpty() && esvOn) {
        Source s;
        s.id = "ESV";
        s.service = Service::Esv;
        s.name = "English Standard Version";
        s.lang = "en";
        s.copyright = QString::fromUtf8(kEsvCopyright);
        out.push_back(s);
    }
    if (!apiKey.isEmpty())
        for (const Source &s : apiBibles) out.push_back(s);
    return out;
}

// ----- replies -----
QString usfmCode(int book) { return book >= 0 && book < 66 ? QString::fromLatin1(kUsfm[book]) : QString(); }

std::map<int, QString> parseNumbered(const QString &text) {
    std::map<int, QString> out;
    static const QRegularExpression mark("\\[(\\d{1,3})\\]");
    static const QRegularExpression space("\\s+");
    auto it = mark.globalMatch(text);
    int num = 0;
    qsizetype from = -1;
    auto put = [&](qsizetype to) {
        if (num <= 0 || from < 0) return;
        QString v = text.mid(from, to - from);
        v.remove(QChar(0x00B6));   // paragraph sign some texts carry
        v = v.replace(space, " ").trimmed();
        if (v.isEmpty()) return;
        QString &slot = out[num];
        slot = slot.isEmpty() ? v : slot + " " + v;
    };
    while (it.hasNext()) {
        const auto m = it.next();
        put(m.capturedStart());
        num = m.captured(1).toInt();
        from = m.capturedEnd();
    }
    put(text.size());
    return out;
}

bool parseEsv(const QByteArray &body, std::map<int, QString> &verses, QString *error) {
    Json j = Json::parse(body.toStdString(), nullptr, false);
    if (!j.is_object()) {
        if (error) *error = "The ESV service sent something Pillar can't read.";
        return false;
    }
    const Json &passages = pj::at(j, "passages");
    if (!passages.is_array() || passages.empty()) {
        if (error) *error = pj::str(j, "detail", "The ESV service found no verses for that.");
        return false;
    }
    QString all;
    for (const auto &p : passages) if (p.is_string()) all += qs(p.get<std::string>()) + "\n";
    // In case the short notice was left on: "(ESV)" at the end
    all.remove(QRegularExpression("\\(ESV\\)\\s*$"));
    verses = parseNumbered(all);
    if (verses.empty() && error) *error = "The ESV service found no verses for that.";
    return !verses.empty();
}

bool parseApiBible(const QByteArray &body, std::map<int, QString> &verses, QString *copyright, QString *fumsToken, QString *error) {
    Json j = Json::parse(body.toStdString(), nullptr, false);
    const Json &d = pj::at(j, "data");
    if (!d.is_object()) {
        if (error) *error = pj::str(j, "message", "API.Bible sent something Pillar can't read.");
        return false;
    }
    if (copyright) *copyright = pj::str(d, "copyright").simplified();
    if (fumsToken) *fumsToken = pj::str(pj::at(j, "meta"), "fumsToken");
    const Json &content = pj::at(d, "content");
    verses = parseNumbered(content.is_string() ? qs(content.get<std::string>()) : QString());
    if (verses.empty() && error) *error = "API.Bible sent no verses for that chapter.";
    return !verses.empty();
}

QString langCode(const QString &iso) {
    static const std::map<QString, QString> m = {{"eng", "en"}, {"kor", "ko"}, {"jpn", "ja"}, {"spa", "es"}, {"por", "pt"}, {"fra", "fr"},
                                                 {"deu", "de"}, {"zho", "zh"}, {"cmn", "zh"}, {"rus", "ru"}, {"ita", "it"}, {"nld", "nl"}};
    auto it = m.find(iso.toLower());
    return it != m.end() ? it->second : iso.left(2).toLower();
}

std::vector<Source> parseApiBibleList(const QByteArray &body, QString *error) {
    std::vector<Source> out;
    Json j = Json::parse(body.toStdString(), nullptr, false);
    const Json &d = pj::at(j, "data");
    if (!d.is_array()) {
        if (error) *error = pj::str(j, "message", "API.Bible sent something Pillar can't read.");
        return out;
    }
    for (const auto &b : d) {
        Source s;
        s.service = Service::ApiBible;
        s.apiId = pj::str(b, "id");
        s.id = pj::str(b, "abbreviationLocal", pj::str(b, "abbreviation")).trimmed();
        if (s.id.isEmpty()) s.id = pj::str(b, "abbreviation").trimmed();
        s.name = pj::str(b, "nameLocal", pj::str(b, "name")).trimmed();
        if (s.name.isEmpty()) s.name = pj::str(b, "name");
        const Json &lang = pj::at(b, "language");
        s.lang = langCode(pj::str(lang, "id"));
        s.language = pj::str(lang, "nameLocal", pj::str(lang, "name"));
        s.description = pj::str(b, "description");
        if (!s.apiId.isEmpty()) out.push_back(s);
    }
    return out;
}

// ----- what to ask for -----
std::vector<Unit> units(const Bible &sk, Service service, int book, int chapter) {
    std::vector<Unit> out;
    const int len = sk.verseCount(book, chapter);
    if (len <= 0) return out;
    if (service == Service::Esv && len * 2 > bookVerses(sk, book)) {
        const int half = std::max(1, bookVerses(sk, book) / 2);   // never more than half the book at once
        for (int lo = 1; lo <= len; lo += half) out.push_back({lo, std::min(len, lo + half - 1)});
        return out;
    }
    out.push_back({1, len});
    return out;
}

QString esvQuery(int book, int chapter, const Unit &u) {
    auto code = [&](int v) { return QString("%1%2%3").arg(book + 1, 2, 10, QChar('0')).arg(chapter, 3, 10, QChar('0')).arg(v, 3, 10, QChar('0')); };
    return code(u.lo) + "-" + code(u.hi);
}

std::shared_ptr<Bible> skeleton(const Bible &model, const Source &s) {
    auto b = std::make_shared<Bible>();
    b->id = s.id;
    b->name = s.name;
    b->lang = s.lang.isEmpty() ? QString("en") : s.lang;
    for (const BibleBook &bk : model.books) {
        BibleBook nb;
        nb.name = bk.name;
        for (const auto &ch : bk.chapters) nb.chapters.emplace_back(ch.size());
        b->books.push_back(std::move(nb));
    }
    // Where the ESV numbers differently from the KJV
    if (s.service == Service::Esv && b->books.size() >= 66) {
        auto grow = [&](int book, int chapter, int n) {
            auto &ch = b->books[book].chapters;
            if (chapter <= int(ch.size()) && int(ch[chapter - 1].size()) < n) ch[chapter - 1].resize(n);
        };
        grow(63, 1, 15);    // 3 John 1:15
        grow(65, 12, 18);   // Revelation 12:18
    }
    return b;
}

// ----- what's kept -----
bool VerseCache::has(const QString &bible, int book, int chapter, int lo) const {
    for (const Entry &e : list_)
        if (e.bible == bible && e.book == book && e.chapter == chapter && e.unit.lo == lo) return true;
    return false;
}

void VerseCache::touch(const QString &bible, int book, int chapter, int lo) {
    for (auto it = list_.begin(); it != list_.end(); ++it)
        if (it->bible == bible && it->book == book && it->chapter == chapter && it->unit.lo == lo) {
            Entry e = *it;
            list_.erase(it);
            list_.push_back(e);
            return;
        }
}

int VerseCache::total() const {
    int n = 0;
    for (const Entry &e : list_) n += e.unit.hi - e.unit.lo + 1;
    return n;
}

std::vector<VerseCache::Entry> VerseCache::add(const Entry &e, int bookVerses) {
    std::vector<Entry> gone;
    for (auto it = list_.begin(); it != list_.end();)
        if (it->bible == e.bible && it->book == e.book && it->chapter == e.chapter && it->unit.lo == e.unit.lo) it = list_.erase(it);
        else ++it;
    list_.push_back(e);
    auto size = [](const Entry &x) { return x.unit.hi - x.unit.lo + 1; };
    // half of a book (the ESV): forget the oldest parts of the same book first
    if (e.halfBook) {
        auto inBook = [&] {
            int n = 0;
            for (const Entry &x : list_) if (x.bible == e.bible && x.book == e.book) n += size(x);
            return n;
        };
        for (auto it = list_.begin(); inBook() * 2 > bookVerses && it != list_.end() - 1;) {
            if (it->bible == e.bible && it->book == e.book) {
                gone.push_back(*it);
                it = list_.erase(it);
            } else {
                ++it;
            }
        }
    }
    while (total() > max_ && list_.size() > 1) {
        gone.push_back(list_.front());
        list_.pop_front();
    }
    return gone;
}

void VerseCache::forget(const QString &bible) {
    list_.erase(std::remove_if(list_.begin(), list_.end(), [&](const Entry &e) { return e.bible == bible; }), list_.end());
}

}  // namespace OnlineBible
