#include "BibleRef.h"

#include "Bible.h"

#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <utility>

namespace BibleRef {

namespace {

const QStringList kBooks = {
    "Genesis", "Exodus", "Leviticus", "Numbers", "Deuteronomy", "Joshua", "Judges", "Ruth", "1 Samuel", "2 Samuel",
    "1 Kings", "2 Kings", "1 Chronicles", "2 Chronicles", "Ezra", "Nehemiah", "Esther", "Job", "Psalms", "Proverbs",
    "Ecclesiastes", "Song of Solomon", "Isaiah", "Jeremiah", "Lamentations", "Ezekiel", "Daniel", "Hosea", "Joel", "Amos",
    "Obadiah", "Jonah", "Micah", "Nahum", "Habakkuk", "Zephaniah", "Haggai", "Zechariah", "Malachi", "Matthew",
    "Mark", "Luke", "John", "Acts", "Romans", "1 Corinthians", "2 Corinthians", "Galatians", "Ephesians", "Philippians",
    "Colossians", "1 Thessalonians", "2 Thessalonians", "1 Timothy", "2 Timothy", "Titus", "Philemon", "Hebrews", "James",
    "1 Peter", "2 Peter", "1 John", "2 John", "3 John", "Jude", "Revelation"};

const QStringList kKo = {
    "창세기", "출애굽기", "레위기", "민수기", "신명기", "여호수아", "사사기", "룻기", "사무엘상", "사무엘하", "열왕기상", "열왕기하",
    "역대상", "역대하", "에스라", "느헤미야", "에스더", "욥기", "시편", "잠언", "전도서", "아가", "이사야", "예레미야", "예레미야애가",
    "에스겔", "다니엘", "호세아", "요엘", "아모스", "오바댜", "요나", "미가", "나훔", "하박국", "스바냐", "학개", "스가랴", "말라기",
    "마태복음", "마가복음", "누가복음", "요한복음", "사도행전", "로마서", "고린도전서", "고린도후서", "갈라디아서", "에베소서",
    "빌립보서", "골로새서", "데살로니가전서", "데살로니가후서", "디모데전서", "디모데후서", "디도서", "빌레몬서", "히브리서",
    "야고보서", "베드로전서", "베드로후서", "요한일서", "요한이서", "요한삼서", "유다서", "요한계시록"};

const QStringList kKoAbbr = {
    "창", "출", "레", "민", "신", "수", "삿", "룻", "삼상", "삼하", "왕상", "왕하", "대상", "대하", "스", "느", "에", "욥", "시", "잠",
    "전", "아", "사", "렘", "애", "겔", "단", "호", "욜", "암", "옵", "욘", "미", "나", "합", "습", "학", "슥", "말", "마", "막", "눅",
    "요", "행", "롬", "고전", "고후", "갈", "엡", "빌", "골", "살전", "살후", "딤전", "딤후", "딛", "몬", "히", "약", "벧전", "벧후",
    "요일", "요이", "요삼", "유", "계"};

const QStringList kJa = {
    "創世記", "出エジプト記", "レビ記", "民数記", "申命記", "ヨシュア記", "士師記", "ルツ記", "サムエル記上", "サムエル記下",
    "列王紀上", "列王紀下", "歴代志上", "歴代志下", "エズラ記", "ネヘミヤ記", "エステル記", "ヨブ記", "詩篇", "箴言", "伝道の書",
    "雅歌", "イザヤ書", "エレミヤ書", "哀歌", "エゼキエル書", "ダニエル書", "ホセア書", "ヨエル書", "アモス書", "オバデヤ書",
    "ヨナ書", "ミカ書", "ナホム書", "ハバクク書", "ゼパニヤ書", "ハガイ書", "ゼカリヤ書", "マラキ書", "マタイによる福音書",
    "マルコによる福音書", "ルカによる福音書", "ヨハネによる福音書", "使徒行伝", "ローマ人への手紙", "コリント人への第一の手紙",
    "コリント人への第二の手紙", "ガラテヤ人への手紙", "エペソ人への手紙", "ピリピ人への手紙", "コロサイ人への手紙",
    "テサロニケ人への第一の手紙", "テサロニケ人への第二の手紙", "テモテへの第一の手紙", "テモテへの第二の手紙", "テトスへの手紙",
    "ピレモンへの手紙", "ヘブル人への手紙", "ヤコブの手紙", "ペテロの第一の手紙", "ペテロの第二の手紙", "ヨハネの第一の手紙",
    "ヨハネの第二の手紙", "ヨハネの第三の手紙", "ユダの手紙", "ヨハネの黙示録"};

const QStringList kEs = {
    "Génesis", "Éxodo", "Levítico", "Números", "Deuteronomio", "Josué", "Jueces", "Rut", "1 Samuel", "2 Samuel", "1 Reyes",
    "2 Reyes", "1 Crónicas", "2 Crónicas", "Esdras", "Nehemías", "Ester", "Job", "Salmos", "Proverbios", "Eclesiastés",
    "Cantares", "Isaías", "Jeremías", "Lamentaciones", "Ezequiel", "Daniel", "Oseas", "Joel", "Amós", "Abdías", "Jonás",
    "Miqueas", "Nahúm", "Habacuc", "Sofonías", "Hageo", "Zacarías", "Malaquías", "Mateo", "Marcos", "Lucas", "Juan", "Hechos",
    "Romanos", "1 Corintios", "2 Corintios", "Gálatas", "Efesios", "Filipenses", "Colosenses", "1 Tesalonicenses",
    "2 Tesalonicenses", "1 Timoteo", "2 Timoteo", "Tito", "Filemón", "Hebreos", "Santiago", "1 Pedro", "2 Pedro", "1 Juan",
    "2 Juan", "3 Juan", "Judas", "Apocalipsis"};

// Spanish abbreviations and other names (accents are ignored when matching)
const std::vector<std::pair<const char *, int>> kEsAlias = {
    {"exodo", 1}, {"jue", 6}, {"jueces", 6}, {"1r", 10}, {"1re", 10}, {"1rey", 10}, {"2r", 11}, {"2re", 11}, {"2rey", 11},
    {"1cr", 12}, {"1cro", 12}, {"2cr", 13}, {"2cro", 13}, {"esd", 14}, {"sal", 18}, {"salmo", 18}, {"cnt", 21},
    {"cantar", 21}, {"cantardeloscantares", 21}, {"lm", 24}, {"os", 27}, {"abd", 30}, {"sof", 35}, {"zac", 37},
    {"lc", 41}, {"hch", 43}, {"hech", 43}, {"hechosdelosapostoles", 43}, {"ef", 48}, {"fil", 49}, {"1ts", 51}, {"2ts", 52},
    {"flm", 56}, {"stg", 58}, {"sant", 58}, {"ap", 65}, {"apoc", 65}};

// Common English abbreviations (lower case, no spaces) -> book index
const std::vector<std::pair<const char *, int>> kAlias = {
    {"gen", 0}, {"ge", 0}, {"gn", 0}, {"exo", 1}, {"ex", 1}, {"exod", 1}, {"lev", 2}, {"le", 2}, {"lv", 2},
    {"num", 3}, {"nu", 3}, {"nm", 3}, {"nb", 3}, {"deut", 4}, {"deu", 4}, {"dt", 4}, {"de", 4},
    {"josh", 5}, {"jos", 5}, {"jsh", 5}, {"judg", 6}, {"jdg", 6}, {"jg", 6}, {"jdgs", 6}, {"rut", 7}, {"ru", 7}, {"rth", 7},
    {"1sam", 8}, {"1sa", 8}, {"1sm", 8}, {"1s", 8}, {"2sam", 9}, {"2sa", 9}, {"2sm", 9}, {"2s", 9},
    {"1kgs", 10}, {"1ki", 10}, {"1kg", 10}, {"1k", 10}, {"2kgs", 11}, {"2ki", 11}, {"2kg", 11}, {"2k", 11},
    {"1chr", 12}, {"1ch", 12}, {"1chron", 12}, {"2chr", 13}, {"2ch", 13}, {"2chron", 13},
    {"ezr", 14}, {"neh", 15}, {"ne", 15}, {"est", 16}, {"esth", 16}, {"es", 16}, {"jb", 17},
    {"ps", 18}, {"psa", 18}, {"psalm", 18}, {"pss", 18}, {"psm", 18}, {"prov", 19}, {"pro", 19}, {"prv", 19}, {"pr", 19},
    {"eccl", 20}, {"ecc", 20}, {"eccles", 20}, {"qoh", 20}, {"song", 21}, {"sos", 21}, {"sng", 21}, {"songofsongs", 21},
    {"canticles", 21}, {"cant", 21}, {"ss", 21}, {"isa", 22}, {"is", 22}, {"jer", 23}, {"je", 23}, {"jr", 23},
    {"lam", 24}, {"la", 24}, {"ezek", 25}, {"eze", 25}, {"ezk", 25}, {"dan", 26}, {"da", 26}, {"dn", 26},
    {"hos", 27}, {"ho", 27}, {"joe", 28}, {"jl", 28}, {"amo", 29}, {"obad", 30}, {"oba", 30}, {"ob", 30},
    {"jon", 31}, {"jnh", 31}, {"mic", 32}, {"mc", 32}, {"nah", 33}, {"na", 33}, {"hab", 34}, {"hb", 34},
    {"zeph", 35}, {"zep", 35}, {"zp", 35}, {"hag", 36}, {"hg", 36}, {"zech", 37}, {"zec", 37}, {"zc", 37}, {"mal", 38}, {"ml", 38},
    {"matt", 39}, {"mat", 39}, {"mt", 39}, {"mrk", 40}, {"mk", 40}, {"mr", 40}, {"luk", 41}, {"lk", 41},
    {"jn", 42}, {"jhn", 42}, {"joh", 42}, {"act", 43}, {"ac", 43}, {"rom", 44}, {"ro", 44}, {"rm", 44},
    {"1cor", 45}, {"1co", 45}, {"2cor", 46}, {"2co", 46}, {"gal", 47}, {"ga", 47}, {"eph", 48}, {"ephes", 48},
    {"phil", 49}, {"php", 49}, {"pp", 49}, {"col", 50}, {"co", 50}, {"1thess", 51}, {"1th", 51}, {"1thes", 51},
    {"2thess", 52}, {"2th", 52}, {"2thes", 52}, {"1tim", 53}, {"1ti", 53}, {"1tm", 53}, {"2tim", 54}, {"2ti", 54}, {"2tm", 54},
    {"tit", 55}, {"ti", 55}, {"philem", 56}, {"phm", 56}, {"pm", 56}, {"heb", 57}, {"jas", 58}, {"jm", 58}, {"jam", 58},
    {"1pet", 59}, {"1pe", 59}, {"1pt", 59}, {"1p", 59}, {"2pet", 60}, {"2pe", 60}, {"2pt", 60}, {"2p", 60},
    {"1jn", 61}, {"1jo", 61}, {"1jhn", 61}, {"1j", 61}, {"2jn", 62}, {"2jo", 62}, {"2jhn", 62}, {"2j", 62},
    {"3jn", 63}, {"3jo", 63}, {"3jhn", 63}, {"3j", 63}, {"jud", 64}, {"jde", 64}, {"rev", 65}, {"re", 65}, {"rv", 65},
    {"revelations", 65}, {"apocalypse", 65}};

const std::vector<std::pair<const char *, int>> kJaAbbr = {
    {"創", 0}, {"創世", 0}, {"出", 1}, {"出エジプト", 1}, {"レビ", 2}, {"民", 3}, {"民数", 3}, {"申", 4}, {"申命", 4},
    {"ヨシュア", 5}, {"士", 6}, {"士師", 6}, {"ルツ", 7}, {"サム上", 8}, {"サムエル上", 8}, {"1サムエル", 8}, {"サム下", 9},
    {"サムエル下", 9}, {"2サムエル", 9}, {"列上", 10}, {"列王上", 10}, {"列下", 11}, {"列王下", 11}, {"歴上", 12}, {"歴代上", 12},
    {"歴下", 13}, {"歴代下", 13}, {"エズラ", 14}, {"ネヘミヤ", 15}, {"エステル", 16}, {"ヨブ", 17}, {"詩", 18}, {"詩編", 18},
    {"箴", 19}, {"伝", 20}, {"伝道", 20}, {"コヘレト", 20}, {"雅", 21}, {"イザヤ", 22}, {"エレミヤ", 23}, {"哀", 24},
    {"エゼキエル", 25}, {"ダニエル", 26}, {"ホセア", 27}, {"ヨエル", 28}, {"アモス", 29}, {"オバデヤ", 30}, {"ヨナ", 31},
    {"ミカ", 32}, {"ナホム", 33}, {"ハバクク", 34}, {"ゼパニヤ", 35}, {"ハガイ", 36}, {"ゼカリヤ", 37}, {"マラキ", 38},
    {"マタイ", 39}, {"マタイ福音書", 39}, {"マルコ", 40}, {"ルカ", 41}, {"ヨハネ", 42}, {"ヨハネ福音書", 42}, {"使徒", 43},
    {"使", 43}, {"使徒言行録", 43}, {"ローマ", 44}, {"ロマ", 44}, {"1コリント", 45}, {"コリント1", 45}, {"コリント第一", 45},
    {"第一コリント", 45}, {"2コリント", 46}, {"コリント2", 46}, {"コリント第二", 46}, {"第二コリント", 46}, {"ガラテヤ", 47},
    {"エペソ", 48}, {"エフェソ", 48}, {"ピリピ", 49}, {"フィリピ", 49}, {"コロサイ", 50}, {"1テサロニケ", 51},
    {"テサロニケ第一", 51}, {"2テサロニケ", 52}, {"テサロニケ第二", 52}, {"1テモテ", 53}, {"テモテ第一", 53}, {"2テモテ", 54},
    {"テモテ第二", 54}, {"テトス", 55}, {"ピレモン", 56}, {"フィレモン", 56}, {"ヘブル", 57}, {"ヘブライ", 57}, {"ヤコブ", 58},
    {"1ペテロ", 59}, {"ペテロ第一", 59}, {"1ペトロ", 59}, {"2ペテロ", 60}, {"ペテロ第二", 60}, {"2ペトロ", 60}, {"1ヨハネ", 61},
    {"ヨハネ第一", 61}, {"2ヨハネ", 62}, {"ヨハネ第二", 62}, {"3ヨハネ", 63}, {"ヨハネ第三", 63}, {"ユダ", 64}, {"黙示録", 65},
    {"黙", 65}, {"ヨハネ黙示録", 65}};

// Single-chapter books: "Jude 24" means verse 24
const QSet<int> kSingle = {30, 56, 62, 63, 64};

QString norm(const QString &s) {
    static const QRegularExpression accents("[\\x{0300}-\\x{036f}]");   // Génesis = genesis; Korean and Japanese untouched
    QString t = s.normalized(QString::NormalizationForm_D).remove(accents).normalized(QString::NormalizationForm_C).toLower();
    static const QRegularExpression ordinal(R"(^(first|1st|iii?|i)\s+)");
    auto m = ordinal.match(t);
    if (m.hasMatch()) {
        QString w = m.captured(1);
        QString rep = w == "first" || w == "1st" || w == "i" ? "1" : w == "ii" ? "2" : w == "iii" ? "3" : m.captured(0);
        t = rep + t.mid(m.capturedLength(0));
    }
    static const QRegularExpression second(R"(^(second|2nd)\s+)"), third(R"(^(third|3rd)\s+)");
    t.replace(second, "2");
    t.replace(third, "3");
    static const QRegularExpression nonWord(R"([^\p{L}\p{N}])", QRegularExpression::UseUnicodePropertiesOption);
    t.remove(nonWord);
    return t;
}

struct Tables {
    QHash<QString, int> alias;
    QStringList full;                         // normalised English names
    std::vector<std::pair<QString, int>> intl;   // normalised Korean + Japanese names
    Tables() {
        for (auto &[k, i] : kAlias) alias.insert(QString::fromUtf8(k), i);
        for (auto &b : kBooks) full << norm(b);
        for (int i = 0; i < kKo.size(); ++i) {
            alias.insert(norm(kKo[i]), i);
            if (!alias.contains(norm(kKoAbbr[i]))) alias.insert(norm(kKoAbbr[i]), i);
        }
        alias.insert(norm("요"), 42);
        alias.insert(norm("시편"), 18);
        alias.insert(norm("아가서"), 21);
        alias.insert(norm("예레미야애가"), 24);
        for (int i = 0; i < kJa.size(); ++i) alias.insert(norm(kJa[i]), i);
        for (auto &[k, i] : kJaAbbr) alias.insert(norm(QString::fromUtf8(k)), i);
        // Spanish: full names and abbreviations, without taking any English one
        for (int i = 0; i < kEs.size(); ++i)
            if (!alias.contains(norm(kEs[i])) && !full.contains(norm(kEs[i]))) alias.insert(norm(kEs[i]), i);
        for (auto &[k, i] : kEsAlias)
            if (!alias.contains(QString::fromUtf8(k))) alias.insert(QString::fromUtf8(k), i);
        for (int i = 0; i < kKo.size(); ++i) intl.push_back({norm(kKo[i]), i});
        for (int i = 0; i < kJa.size(); ++i) intl.push_back({norm(kJa[i]), i});
        for (int i = 0; i < kEs.size(); ++i) intl.push_back({norm(kEs[i]), i});
    }
};

const Tables &tables() {
    static const Tables t;
    return t;
}

}  // namespace

const QStringList &books() { return kBooks; }
const QStringList &koreanBooks() { return kKo; }
const QStringList &japaneseBooks() { return kJa; }
const QStringList &spanishBooks() { return kEs; }

namespace {
std::vector<std::pair<QString, int>> &localNames() {
    static std::vector<std::pair<QString, int>> v;
    return v;
}
}  // namespace

void setLocalBookNames(const QStringList &names) {
    auto &v = localNames();
    v.clear();
    for (int i = 0; i < names.size() && i < 66; ++i) {
        const QString n = norm(names[i]);
        if (!n.isEmpty()) v.push_back({n, i});
    }
}

int findBook(const QString &text) {
    const Tables &T = tables();
    QString n = norm(text);
    if (n.isEmpty()) return -1;
    auto it = T.alias.find(n);
    if (it != T.alias.end()) return *it;
    int i = T.full.indexOf(n);
    if (i >= 0) return i;
    for (auto &[f, k] : localNames())   // the open Bible's own names, whole
        if (f == n) return k;
    for (int k = 0; k < T.full.size(); ++k)   // first prefix match on full names
        if (T.full[k].startsWith(n)) return k;
    for (auto &[f, k] : T.intl)
        if (f.startsWith(n)) return k;
    for (auto &[f, k] : localNames())
        if (f.startsWith(n)) return k;
    return -1;
}

bool parse(const QString &input, Ref &res) {
    if (input.trimmed().isEmpty()) return false;
    // NFKC turns full-width digits/colons (３：１６) into ASCII; 장/章 = chapter, 절/節/편/篇 = verse/psalm markers
    QString s = input.normalized(QString::NormalizationForm_KC).trimmed();
    static const QRegularExpression ws(R"(\s+)"), dashes("[–—~〜]"), chap(R"((\d)\s*(장|章)\s*)"),
        verse(R"((\d)\s*(절|節|편|篇))"), letterDot(R"(([a-z])\.)", QRegularExpression::CaseInsensitiveOption), dot(R"(\.)");
    s.replace(ws, " ");
    s.replace(dashes, "-");
    s.replace(chap, "\\1:");
    s.replace(verse, "\\1");
    s.replace(letterDot, "\\1");
    s.replace(dot, ":");

    // book = optional leading number + letters (may include spaces), then numbers
    static const QRegularExpression head(
        R"(^((?:[1-3]|i{1,3}|first|second|third|1st|2nd|3rd)?\s*\p{L}[\p{L}\s]*?)\s*(\d.*)?$)",
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    auto m = head.match(s);
    if (!m.hasMatch()) return false;
    int book = findBook(m.captured(1));
    if (book < 0) return false;

    static const QRegularExpression sep(R"(\s*([:,-])\s*)");
    QString rest = m.captured(2);
    rest.replace(sep, "\\1");
    rest = rest.trimmed();

    res = Ref();
    res.book = book;
    res.bookName = kBooks[book];
    if (rest.isEmpty()) return true;

    QStringList parts = rest.split(',');
    QString first = parts.takeFirst();
    static const QRegularExpression firstRe(R"(^(\d+)(?:[: ](\d+))?(?:-(\d+)(?:[: ](\d+))?)?$)");
    auto fm = firstRe.match(first);
    if (!fm.hasMatch()) return true;   // book only, chapter 1
    QString c1 = fm.captured(1), c2 = fm.captured(2), c3 = fm.captured(3), c4 = fm.captured(4);
    res.chapter = c1.toInt();
    static const QRegularExpression hasVerse(R"(:| \d)");
    if (kSingle.contains(book) && !hasVerse.match(first).hasMatch()) {
        c4 = QString();
        c3 = fm.captured(3);
        c2 = c1;
        c1 = "1";
        res.chapter = 1;
    }
    if (!c2.isEmpty()) {
        res.start = c2.toInt();
        if (!c3.isEmpty() && !c4.isEmpty()) { res.endChapter = c3.toInt(); res.end = c4.toInt(); }
        else if (!c3.isEmpty()) res.end = c3.toInt();
        else res.end = res.start;
    }
    // more segments: ",20" ",22-24" or ",5:1-3"
    int curC = res.endChapter ? res.endChapter : res.chapter;
    static const QRegularExpression extraRe(R"(^(?:(\d+):)?(\d+)(?:-(\d+))?$)");
    for (const QString &p : parts) {
        auto em = extraRe.match(p);
        if (!em.hasMatch()) continue;
        if (!em.captured(1).isEmpty()) curC = em.captured(1).toInt();
        int a = em.captured(2).toInt();
        int z = em.captured(3).isEmpty() ? a : em.captured(3).toInt();
        res.extra.push_back({curC, a, z});
    }
    return true;
}

std::vector<Verse> resolve(const Ref &ref, const Bible &bible) {
    std::vector<Verse> out;
    if (ref.book < 0 || ref.book >= int(bible.books.size())) return out;
    const auto &b = bible.books[ref.book];
    auto push = [&](int c, int v1, int v2) {
        if (c < 1 || c > int(b.chapters.size())) return;
        const auto &ch = b.chapters[c - 1];
        int lo = std::max(1, v1 ? v1 : 1), hi = std::min(int(ch.size()), v2 ? v2 : int(ch.size()));
        for (int v = lo; v <= hi; ++v) out.push_back({c, v, ch[v - 1]});
    };
    if (ref.endChapter) {
        push(ref.chapter, ref.start, 0);
        for (int c = ref.chapter + 1; c < ref.endChapter; ++c) push(c, 1, 0);
        push(ref.endChapter, 1, ref.end);
    } else {
        push(ref.chapter, ref.start, ref.end);
    }
    for (auto &e : ref.extra) push(e[0], e[1], e[2]);
    return out;
}

QString label(const QString &bookName, const std::vector<Verse> &verses) {
    if (verses.empty()) return bookName;
    const auto &f = verses.front(), &l = verses.back();
    if (f.c == l.c)
        return QString("%1 %2:%3%4").arg(bookName).arg(f.c).arg(f.v).arg(l.v != f.v ? "-" + QString::number(l.v) : QString());
    return QString("%1 %2:%3-%4:%5").arg(bookName).arg(f.c).arg(f.v).arg(l.c).arg(l.v);
}

}  // namespace BibleRef
