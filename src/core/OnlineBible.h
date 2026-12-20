// Online Bibles: translations read from the publisher's service with the church's own free key,
// one chapter at a time, instead of a file on this computer.
//
//   ESV   from Crossway (api.esv.org), with a free key for non-commercial use.
//   NLT, AMP, NASB, MSG, CEV ... from API.Bible (American Bible Society); its free Starter plan
//         includes up to three of these. Tyndale's own NLT service closes on 1 January 2027 and
//         points to API.Bible, so the NLT comes from there.
//
// This part holds what doesn't need the network (the settings file, reading the services' replies,
// what to ask for at once, and the limit on how much text is kept); the requests themselves are in
// remote/OnlineBibleClient.
#pragma once

#include "Bible.h"
#include "Common.h"

#include <QString>
#include <deque>
#include <map>
#include <memory>
#include <vector>

namespace OnlineBible {

enum class Service { Esv, ApiBible };

struct Source {
    QString id;          // what Pillar calls it: "ESV", "NLT" ... (shown after each reference)
    Service service = Service::Esv;
    QString apiId;       // API.Bible's bible id, e.g. "d6e14a625393b4da-01"
    QString name;        // "New Living Translation"
    QString lang;        // "en"
    QString copyright;   // the publisher's notice, as the service sends it
    QString language, description;   // only in API.Bible's list, for choosing
};

// Crossway's notice for the ESV (their wording)
extern const char *const kEsvCopyright;

// <data>/online-bibles.json. The keys are kept here, on this computer only: not in the library,
// the settings the remote and the output windows get, or exported Pillar files.
struct Config {
    QString esvKey;
    bool esvOn = true;
    QString apiKey;
    std::vector<Source> apiBibles;   // the API.Bible translations chosen to show in Pillar
    QString deviceId;                // anonymous id for API.Bible's fair-use report (made once)

    static QString file();
    static Config load();
    bool save(QString *error = nullptr) const;
    // What appears in the translation list: the ESV (when it has a key) and the chosen API.Bible ones
    std::vector<Source> sources() const;
};

// API.Bible's book codes (USFM), in Pillar's book order
QString usfmCode(int book);
// "[1] In the beginning ... [2] And ..." -> {1: "In the beginning ...", 2: "And ..."}. Text before
// the first number (a heading) is dropped; lines and runs of spaces become single spaces.
std::map<int, QString> parseNumbered(const QString &text);
// The ESV service's /v3/passage/text/ reply
bool parseEsv(const QByteArray &body, std::map<int, QString> &verses, QString *error);
// API.Bible's /chapters/{id} reply (content-type=text); also its copyright notice and fair-use token
bool parseApiBible(const QByteArray &body, std::map<int, QString> &verses, QString *copyright, QString *fumsToken, QString *error);
// API.Bible's /bibles reply
std::vector<Source> parseApiBibleList(const QByteArray &body, QString *error);
QString langCode(const QString &iso639_3);   // "eng" -> "en"

// The verses fetched together. Usually the whole chapter; but Crossway allows at most half of a
// book per request and kept on the computer, so a chapter longer than half its book (Jude, Philemon,
// Obadiah, 2 and 3 John, Haggai 2) comes in two halves.
struct Unit { int lo = 1, hi = 0; };
std::vector<Unit> units(const Bible &skeleton, Service service, int book, int chapter);
// The ESV question for those verses, e.g. "43003001-43003036" (book, chapter, verse numbers)
QString esvQuery(int book, int chapter, const Unit &u);

// A translation with every book, chapter and verse number in place (taken from another Bible,
// usually the KJV) but no words yet; the words are filled in as chapters arrive.
std::shared_ptr<Bible> skeleton(const Bible &model, const Source &s);

// Remembers which verses are held in memory and says which to forget: never more than 500 verses
// in all (Crossway's limit, and plenty for a service), and for the ESV never more than half of a book.
class VerseCache {
public:
    struct Entry { QString bible; int book = 0, chapter = 0; Unit unit; bool halfBook = false; };
    explicit VerseCache(int maxVerses = 500) : max_(maxVerses) {}
    bool has(const QString &bible, int book, int chapter, int lo) const;
    void touch(const QString &bible, int book, int chapter, int lo);
    // Adds the entry (newest) and returns the older entries to forget, oldest first
    std::vector<Entry> add(const Entry &e, int bookVerses);
    void forget(const QString &bible);
    int total() const;
    int count() const { return int(list_.size()); }

private:
    int max_;
    std::deque<Entry> list_;   // oldest first
};

}  // namespace OnlineBible
