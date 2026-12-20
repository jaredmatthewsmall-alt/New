// Bible reference parser: "1 cor 13:4-7", "jn 3 16", "요 3:16", "ヨハネ３：１６" -> book/chapter/verses.
#pragma once

#include <QString>
#include <QStringList>
#include <array>
#include <vector>

struct Bible;

namespace BibleRef {

// A parsed reference. Chapters and verses are 1-based; 0 means "not given".
struct Ref {
    int book = -1;
    QString bookName;
    int chapter = 1;
    int start = 0;        // first verse (0 = whole chapter)
    int end = 0;          // last verse
    int endChapter = 0;   // for ranges across chapters, e.g. Romans 8:38-9:1
    std::vector<std::array<int, 3>> extra;   // more segments: {chapter, from, to}
};

struct Verse {
    int c = 0, v = 0;
    QString text;
};

// The 66 English book names (index = book number)
const QStringList &books();
const QStringList &koreanBooks();
const QStringList &japaneseBooks();
const QStringList &spanishBooks();

// Book index for a name or abbreviation in English, Korean or Japanese; -1 if unknown.
int findBook(const QString &text);

// The book names of the Bible in use (in its own language, e.g. Romanian or Finnish), so they can be
// typed too. Names other languages already use keep their meaning. Replaces the last call's names.
void setLocalBookNames(const QStringList &names);

// Parse a typed reference. Returns false if it isn't one.
bool parse(const QString &input, Ref &out);

// Expand a reference against a Bible into its verses.
std::vector<Verse> resolve(const Ref &ref, const Bible &bible);

// "John 3:16-18" or "Romans 8:38-9:1"
QString label(const QString &bookName, const std::vector<Verse> &verses);

}  // namespace BibleRef
