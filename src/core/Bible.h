// Bible text: loading the built-in and imported translations, and word search.
#pragma once

#include "Common.h"

#include <QString>
#include <functional>
#include <memory>
#include <vector>

struct BibleBook {
    QString name;
    std::vector<std::vector<QString>> chapters;   // chapters[c-1][v-1]
};

struct Bible {
    QString id, name, lang;
    QString copyright;   // the credit its licence asks for (shown under the verses), or "Public domain."
    std::vector<BibleBook> books;

    // Word-search index, built the first time it's needed: one row per verse.
    struct Row { int book, chapter, verse; QString norm; };
    const std::vector<Row> &index() const;

    const QString *verse(int book, int chapter, int verse) const;
    int chapterCount(int book) const;
    int verseCount(int book, int chapter) const;

private:
    mutable std::vector<Row> index_;
};

struct BibleInfo {
    QString id, name, lang;
    QString file;          // where it is (empty for online ones)
    bool builtin = false;
    bool online = false;   // read from the publisher's service a chapter at a time (OnlineBible)
};

struct SearchHit { int book, chapter, verse; };

struct SearchResult {
    std::vector<SearchHit> hits;   // at most `limit`
    int total = 0;
    QStringList terms;             // what to highlight
    bool phrase = false;
};

class BibleLibrary {
public:
    // Built-in translations shipped in the "bibles" folder next to the program
    static const std::vector<BibleInfo> &builtins();
    static QString builtinDir();
    static QString importDir();   // <data>/bibles (imported files, and optional Bibles added from Pillar)
    static bool isImported(const QString &file);   // the file is in importDir (same folder however the path is spelled)
    static QString optionalDir();   // the optional Bibles in the source tree (bibles/optional), while developing
    // A Bible file's id, name and language, from its first few kilobytes when they come first
    static bool readHeader(const QString &file, BibleInfo &out);

    std::vector<BibleInfo> list() const;
    // Loads (and caches) a translation; nullptr if it can't be found or read.
    std::shared_ptr<Bible> load(const QString &id, QString *error = nullptr);
    // Copy a JSON Bible in one of the accepted formats into the data folder. Returns its id.
    bool importFile(const QString &file, BibleInfo &out, QString *error);

    // Accepts several common Bible JSON layouts and converts them to
    // { id, name, books: [{ name, chapters: [[verse, ...], ...] }] }
    static Json normalize(const Json &raw, const QString &fallbackId);

    // Online translations (the ESV, the NLT ...) are listed after the others and come from these
    std::function<std::vector<BibleInfo>()> onlineList;
    std::function<std::shared_ptr<Bible>(const QString &)> onlineLoad;

    void forget(const QString &id);
    static std::shared_ptr<Bible> loadFile(const QString &file, QString *error = nullptr);   // one Bible file, not kept   // drop a cached copy (after its file is replaced or removed)

private:
    std::vector<std::pair<QString, std::shared_ptr<Bible>>> cache_;
    std::vector<BibleInfo> files() const;   // every Bible file in the program's and the data folder
};

// Lower-case, NFKC (full-width -> ASCII), keep letters/digits of every script
QString searchNorm(const QString &t);
bool isCJK(const QString &w);

// Word search: all words must appear (CJK terms match anywhere, others at word starts).
// Quotes ("...", 「...」) search for an exact phrase.
SearchResult searchBible(const Bible &bible, const QString &query, int limit = 300);
