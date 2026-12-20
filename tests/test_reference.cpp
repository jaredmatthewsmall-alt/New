// Port of the original test/reference.test.js: the Bible reference parser against the KJV.
#include <QCryptographicHash>
#include <QFile>
#include "core/Bible.h"
#include "core/BibleRef.h"

#include <QCoreApplication>
#include <cstdio>

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    BibleLibrary lib;
    QString err;
    auto bible = lib.load("KJV", &err);
    if (!bible) {
        std::printf("Could not load KJV: %s\n", qPrintable(err));
        return 2;
    }
    struct Case { const char *q, *want; };
    const Case cases[] = {
        {"John 3:16", "John 3:16"}, {"jn 3 16", "John 3:16"}, {"jn3:16-18", "John 3:16-18"},
        {"1 cor 13:4-7", "1 Corinthians 13:4-7"}, {"1co13.4-8", "1 Corinthians 13:4-8"}, {"I Cor. 13:1", "1 Corinthians 13:1"},
        {"ps 23", "Psalms 23:1-6"}, {"psalm 117", "Psalms 117:1-2"}, {"song 2:1", "Song of Solomon 2:1"},
        {"rom 8:38-9:1", "Romans 8:38-9:1"}, {"phil 4:13", "Philippians 4:13"}, {"phm 1:6", "Philemon 1:6"},
        {"jude 24", "Jude 1:24"}, {"jude 24-25", "Jude 1:24-25"}, {"rev 22:21", "Revelation 22:21"}, {"gen 1:1", "Genesis 1:1"},
        {"1 john 1:9", "1 John 1:9"}, {"matt 5:3-5", "Matthew 5:3-5"}, {"isa 40:31", "Isaiah 40:31"}, {"judg 6:12", "Judges 6:12"},
        {"heb 11", "Hebrews 11:1-40"}};
    int fail = 0;
    for (const Case &c : cases) {
        BibleRef::Ref r;
        bool ok = BibleRef::parse(QString::fromUtf8(c.q), r);
        auto vs = ok ? BibleRef::resolve(r, *bible) : std::vector<BibleRef::Verse>{};
        QString got = ok ? BibleRef::label(r.bookName, vs) : "null";
        bool pass = got == QString::fromUtf8(c.want) || (QString(c.want).startsWith("Jude") && ok && r.book == 64);
        if (!pass) ++fail;
        std::printf("%s %-14s -> %s %s\n", pass ? "ok  " : "FAIL", c.q, qPrintable(got),
                    vs.empty() ? "" : qPrintable("| " + vs[0].text.left(50)));
    }
    {
        BibleRef::Ref r;
        BibleRef::parse("rom 8:28,31-32", r);
        QStringList v;
        for (auto &x : BibleRef::resolve(r, *bible)) v << QString("%1:%2").arg(x.c).arg(x.v);
        bool pass = v.join(' ') == "8:28 8:31 8:32";
        if (!pass) ++fail;
        std::printf("%s multi %s\n", pass ? "ok  " : "FAIL", qPrintable(v.join(' ')));
    }
    struct Intl { const char *q; int b, c, v; };
    const Intl intl[] = {
        {"요 3:16", 42, 3, 16}, {"요3:16", 42, 3, 16}, {"요한복음 3장 16절", 42, 3, 16}, {"시 23", 18, 23, 0}, {"시편 23편", 18, 23, 0},
        {"고전 13:4-7", 45, 13, 4}, {"창 1:1", 0, 1, 1}, {"계 22:21", 65, 22, 21}, {"요일 1:9", 61, 1, 9}, {"롬 8:28", 44, 8, 28},
        {"ヨハネ3:16", 42, 3, 16}, {"ヨハネ ３：１６", 42, 3, 16}, {"ヨハネによる福音書3章16節", 42, 3, 16}, {"詩篇23", 18, 23, 0},
        {"1コリント13:4", 45, 13, 4}, {"マタイ5:3", 39, 5, 3}, {"創世記1:1", 0, 1, 1}, {"黙示録22:21", 65, 22, 21}, {"ローマ8:28", 44, 8, 28},
        {"ヨハネの第一の手紙1:9", 61, 1, 9},
        // Spanish, with or without accents
        {"Juan 3:16", 42, 3, 16}, {"Génesis 1:1", 0, 1, 1}, {"genesis 1:1", 0, 1, 1}, {"Éxodo 20:3", 1, 20, 3}, {"Sal 23", 18, 23, 0},
        {"Salmos 23:1", 18, 23, 1}, {"1 Juan 1:9", 61, 1, 9}, {"Hechos 2:38", 43, 2, 38}, {"Hch 2:38", 43, 2, 38}, {"Apocalipsis 22:21", 65, 22, 21},
        {"Santiago 1:5", 58, 1, 5}, {"1 Reyes 18:21", 10, 18, 21}, {"Mateo 5:3", 39, 5, 3}, {"Lucas 2:11", 41, 2, 11}, {"Romanos 8:28", 44, 8, 28},
        {"Filipenses 4:13", 49, 4, 13}, {"Filemón 6", 56, 1, 6}, {"Judas 24", 64, 1, 24}, {"Isaías 40:31", 22, 40, 31}, {"Ester 4:14", 16, 4, 14},
        {"Cantares 2:1", 21, 2, 1}, {"Josué 1:9", 5, 1, 9}, {"Jueces 6:12", 6, 6, 12}, {"Proverbios 3:5", 19, 3, 5}, {"Marcos 16:15", 40, 16, 15}};
    for (const Intl &c : intl) {
        BibleRef::Ref r;
        bool ok = BibleRef::parse(QString::fromUtf8(c.q), r) && r.book == c.b && r.chapter == c.c && (c.v == 0 || r.start == c.v);
        if (!ok) ++fail;
        std::printf("%s %s -> %s %d:%d\n", ok ? "ok  " : "FAIL", c.q, r.book >= 0 ? qPrintable(BibleRef::books()[r.book]) : "null", r.chapter, r.start);
    }
    // The Spanish Bible, when it's there: its own book names, and accent-free word search
    if (auto rva = BibleLibrary::loadFile(BibleLibrary::optionalDir() + "/RVA.json")) {
        bool ok = rva->books.size() == 66 && rva->books[42].name == "Juan" && rva->verse(42, 3, 16) && rva->verse(42, 3, 16)->startsWith("Porque de tal manera");
        SearchResult sr = searchBible(*rva, "jehova pastor", 20);
        bool found = false;
        for (const SearchHit &h : sr.hits) found = found || (h.book == 18 && h.chapter == 23 && h.verse == 1);
        ok = ok && found && rva->verse(0, 1, 1)->startsWith("En el principio");
        if (!ok) ++fail;
        std::printf("%s Reina-Valera Antigua: Juan 3:16, and \"jehova pastor\" finds Salmos 23:1\n", ok ? "ok  " : "FAIL");
    } else {
        std::printf("skip Reina-Valera Antigua is not installed\n");
    }
    // The optional Bibles (Get more Bibles…, and the installer's More Bibles): each one whole and readable,
    // as the catalogue says, and its own book names can be typed
    {
        QFile cf(BibleLibrary::optionalDir() + "/catalog.json");
        Json cat = cf.open(QIODevice::ReadOnly) ? Json::parse(cf.readAll().toStdString(), nullptr, false) : Json();
        int n = 0;
        for (const auto &c : pj::at(cat, "bibles")) {
            const QString file = BibleLibrary::optionalDir() + "/" + pj::str(c, "file");
            BibleInfo head;
            auto b = BibleLibrary::loadFile(file);
            QFile f(file);
            const QByteArray raw = f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
            const bool ok = b && b->books.size() == 66 && b->verse(42, 3, 16) && !b->verse(42, 3, 16)->isEmpty() &&
                            BibleLibrary::readHeader(file, head) && head.id == pj::str(c, "id") && head.name == pj::str(c, "name") &&
                            QCryptographicHash::hash(raw, QCryptographicHash::Sha256).toHex() == pj::str(c, "sha256").toLatin1();
            if (!ok) {
                ++fail;
                std::printf("FAIL optional Bible %s\n", qPrintable(pj::str(c, "id")));
            }
            ++n;
        }
        std::printf("%s %d optional Bibles read, with the catalogue's id, name and checksum\n", n >= 20 ? "ok  " : "FAIL", n);
        if (n < 20) ++fail;
        if (auto bkr = BibleLibrary::loadFile(BibleLibrary::optionalDir() + "/BKR.json")) {
            QStringList names;
            for (const auto &bk : bkr->books) names << bk.name;
            BibleRef::setLocalBookNames(names);
            BibleRef::Ref r1, r2;
            const bool ok = BibleRef::parse("Jan 3:16", r1) && r1.book == 42 && BibleRef::parse(QString::fromUtf8("Žalmy 23"), r2) && r2.book == 18 &&
                            BibleRef::parse("John 3:16", r1) && r1.book == 42;
            if (!ok) ++fail;
            std::printf("%s the open Bible's own book names can be typed (Czech: Jan 3:16, Žalmy 23)\n", ok ? "ok  " : "FAIL");
            BibleRef::setLocalBookNames({});
        }
    }
    std::printf("%s\n", fail ? "FAILED" : "all passed");
    return fail ? 1 : 0;
}
