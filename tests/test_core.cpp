// Checks of the core logic ported from the control window: slides, songs, timers, translations, store.
#include "core/FontLibrary.h"
#include "core/I18n.h"
#include "core/Pack.h"
#include "core/Zip.h"
#include "core/ProPresenter.h"
#include "core/Slides.h"
#include "core/StageTimer.h"
#include "core/Store.h"
#include "core/Themes.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <cstdio>

static int fails = 0;
static void check(bool ok, const char *what, const QString &got = QString()) {
    if (!ok) ++fails;
    std::printf("%s %s%s\n", ok ? "ok  " : "FAIL", what, got.isEmpty() ? "" : qPrintable(" -> " + got));
}

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    Store &st = store();
    st.load();
    st.migrate();
    check(st.data["playlists"].size() == 2, "first run makes two playlists");
    check(st.data["songs"].size() == 2, "starter songs");
    check(st.data["themes"].size() == 4, "starter themes");
    check(st.data["macros"].size() == 6, "default macros");

    auto slides = Slides::parse("[Verse 1]\nLine a\nLine b\n// slow down\n\nChorus\nC line\n\n[Bridge]\n\nB line\n@ref John 3:16");
    check(slides.size() == 3, "parse: three slides", QString::number(slides.size()));
    check(slides[0].label == "Verse 1" && slides[0].text == "Line a\nLine b" && slides[0].notes == "slow down", "parse: label, text, note");
    check(slides[1].label == "Chorus", "parse: bare Chorus header", slides[1].label);
    check(slides[2].label == "Bridge" && slides[2].reference == "John 3:16" && slides[2].ownRef, "parse: empty block carries label, @ref");
    check(Slides::toText(slides).contains("// slow down") && Slides::toText(slides).contains("@ref John 3:16"), "slides back to text");
    {   // an empty slide survives the trip to text and back (new songs and presentations start with one)
        auto b = Slides::parse("[Verse 1]\n@blank");
        check(b.size() == 1 && b[0].label == "Verse 1" && b[0].text.isEmpty(), "@blank is an empty slide");
        std::vector<Slide> two(2);
        two[1].text = "Hello";
        auto back = Slides::parse(Slides::toText(two));
        check(back.size() == 2 && back[0].text.isEmpty() && back[1].text == "Hello", "empty slides are kept when saved");
    }

    Json song = {{"title", "T"}, {"author", "A"}, {"lyrics", "[Verse 1]\nv1\n\n[Chorus]\nc\n\n[Verse 2]\nv2"}, {"arrangement", "V1, C, V2, C"},
                 {"copyright", "2020 X"}, {"ccli", "123"}};
    auto ss2 = Slides::forSong(song);
    QStringList texts;
    for (auto &s : ss2) texts << s.text;
    check(texts.join(",") == "v1,c,v2,c", "arrangement order", texts.join(","));
    check(ss2[0].reference.contains("CCLI Song # 123") && ss2[1].reference.isEmpty(), "copyright line on first slide", ss2[0].reference);
    check(Slides::arrKey("Chorus 1") == "chorus" && Slides::arrKey("PC") == "prechorus" && Slides::arrKey("v2") == "verse2", "arrKey");

    auto chunks = Slides::splitEvenly("In the beginning was the Word, and the Word was with God, and the Word was God. The same was in the beginning with God.", 60);
    check(chunks.size() == 2, "split long verse", chunks.join(" | "));

    Json cp = Slides::parseChordPro("{title: Song}\n{artist: Me}\n{soc}\n[G]Hello [C]world\n{eoc}\n", "x.cho");
    check(cp["title"] == "Song" && cp["author"] == "Me" && qs(cp["lyrics"]).contains("Hello world") && qs(cp["lyrics"]).contains("[Chorus]"), "ChordPro import",
          qs(cp["lyrics"]));

    Json t = {{"mode", "countdown"}, {"base", 90}, {"running", false}, {"startedAt", 0}};
    check(StageTimer::value(t) == 90 && StageTimer::format(90) == "1:30" && StageTimer::format(-5) == QString::fromUtf8("−0:05"), "timer format");
    t["running"] = true;
    t["startedAt"] = double(nowMs() - 100000);
    check(StageTimer::value(t) == -10, "timer overrun", QString::number(StageTimer::value(t)));
    t["overrun"] = false;
    check(StageTimer::value(t) == 0, "timer without overrun stops at 0");
    check(StageTimer::parseDuration("1:30") == 90 && StageTimer::parseDuration("5") == 300, "parse duration");

    I18n::setLang("ko");
    check(I18n::t("Playlists") == QString::fromUtf8("재생목록"), "Korean string", I18n::t("Playlists"));
    check(I18n::t("3 slides") == QString::fromUtf8("3개 슬라이드"), "Korean pattern", I18n::t("3 slides"));
    I18n::setLang("ja");
    check(I18n::t("Slide 2 of 5") == QString::fromUtf8("5 枚中 2 枚目"), "Japanese pattern", I18n::t("Slide 2 of 5"));
    I18n::setLang("en");

    Json th = Themes::normTheme({{"box", {{"fill", {{"on", true}}}}}});
    check(th["box"]["fill"]["on"] == true && th["box"]["fill"]["color"] == "#000000" && th["text"]["size"] == 110, "theme merge");



    {   // slide labels (ProPresenter's): "@label Repeat" is kept with the slide, not shown as words
        auto ls = Slides::parse("[Chorus]\n@label Repeat\nC line\n\n@label Key change\n@blank");
        check(ls.size() == 2 && ls[0].tag == "Repeat" && ls[0].text == "C line" && ls[1].tag == "Key change" && ls[1].text.isEmpty(), "slide labels parse");
        auto back = Slides::parse(Slides::toText(ls));
        check(back.size() == 2 && back[0].tag == "Repeat" && back[0].label == "Chorus" && back[1].tag == "Key change" && back[0].src == 0 && back[1].src == 1,
              "slide labels survive saving", Slides::toText(ls));
        // a colour picked for a group name wins over the built-in one
        const QColor before = Slides::groupColor("Chorus");
        pj::obj(S(), "groupColors")["chorus"] = "#00ff00";
        check(Slides::groupColor("Chorus") == QColor("#00ff00") && Slides::groupColor("Verse 1") == QColor("#2a5cb4"), "chosen group colour");
        S()["groupColors"].erase("chorus");
        check(Slides::groupColor("Chorus") == before, "group colour back to the default");
        // the arrangement keeps each slide's place in the song's own text
        Json arrSong = {{"lyrics", "[Verse 1]\nv1\n\n[Chorus]\nc"}, {"arrangement", "C, V1, C"}};
        QStringList srcs;
        for (const Slide &x : Slides::forSong(arrSong)) srcs << QString::number(x.src);
        check(srcs.join(",") == "1,0,1", "arranged slides know their place in the lyrics", srcs.join(","));
    }
    {   // font files: the family names come from the name table, in every language it holds
        const QString f = QStringLiteral(PILLAR_TEST_DATA) + "/fonts/PillarTestFont.ttf";
        const QStringList fams = Fonts::familiesInFile(f);
        check(fams.contains("Pillar Test Font") && fams.contains(QString::fromUtf8("필라 테스트")), "font file family names", fams.join(" | "));
        check(Fonts::familiesInFile(QStringLiteral(PILLAR_TEST_DATA) + "/propresenter/Amazing Grace.pro").isEmpty(), "a file that isn't a font has no families");
        check(Fonts::folders().contains(Fonts::pillarFolder()), "Pillar's own fonts folder is searched", Fonts::folders().join(" | "));
    }
    {   // sharing: a .pillarpack holds songs, presentations and themes with their media and fonts
        QTemporaryDir tmp;
        const QString pic = tmp.filePath("bg pic.png"), vid = tmp.filePath("clip.mp4");
        { QFile f(pic); f.open(QIODevice::WriteOnly); f.write(QByteArray(5000, 'p')); }
        { QFile f(vid); f.open(QIODevice::WriteOnly); f.write(QByteArray(9000, 'v')); }
        const QString fontF = QStringLiteral(PILLAR_TEST_DATA) + "/fonts/PillarTestFont.ttf";
        Json store = {
            {"songs", Json::array({Json{{"id", "s1"}, {"title", "Grace"}, {"lyrics", "[Verse 1]\nAmazing"}, {"themeRef", "th1/l1"},
                                        {"textStyle", {{"font", "Pillar Test Font"}, {"size", 90}}},
                                        {"slideActions", {{"0", {{"media", {{"path", ss(vid)}, {"type", "video"}}}, {"mediaProps", {{"blur", 4}}}}}}}}})},
            {"presentations", Json::array({Json{{"id", "p1"}, {"title", "Notices"}, {"libId", "lib-a"}, {"text", ss("[Point]\nHello\n\n@media " + pic)}}})},
            {"libraries", Json::array({Json{{"id", "lib-a"}, {"name", "Announcements"}}})},
            {"themes", Json::array({Json{{"id", "th1"}, {"name", "Navy"}, {"slides", Json::array({Json{{"id", "l1"}, {"name", "Lyrics"},
                                     {"theme", {{"objects", Json::array({Json{{"id", "o1"}, {"type", "image"}, {"src", ss(pic)}}})}}}}})}},
                                    Json{{"id", "th2"}, {"name", "Other"}, {"slides", Json::array()}}})}};
        check(Pack::mediaPaths(store).size() == 2, "the media a song, presentation and theme name", Pack::mediaPaths(store).join(" | "));
        const QString pack = tmp.filePath("share.pillarpack");
        Pack::Selection sel;
        sel.songs = {"s1"};
        sel.presentations = {"p1"};
        auto w = Pack::write(pack, store, sel, [&](const QString &fam) { return fam == "Pillar Test Font" ? fontF : QString(); });
        check(w.ok && w.songs == 1 && w.presentations == 1 && w.themes == 1 && w.media == 2 && w.fonts == 1,
              "export: a song brings the theme it uses, its media and its font", QString("%1 %2 %3 %4 %5 %6").arg(w.ok).arg(w.songs).arg(w.presentations).arg(w.themes).arg(w.media).arg(w.fonts) + w.error);
        {   // a zip any unzip tool reads: our own reader, entry by entry
            ZipReader z(pack);
            QStringList names;
            for (const auto &e : z.entries()) names << e.name;
            check(z.isOpen() && names.contains("pillar.json") && names.filter("media/").size() == 2 && names.contains("fonts/PillarTestFont.ttf"), "the pack is a zip with pillar.json, media and fonts", names.join(", "));
        }
        auto rd = Pack::read(pack, tmp.filePath("in"));
        check(rd.ok && rd.fonts.size() == 1 && QFileInfo(rd.fonts[0]).size() == QFileInfo(fontF).size(), "import: the font comes out whole", rd.error);
        const QString text = pj::str(pj::at(rd.manifest, "presentations")[0], "text");
        const QString newPic = text.section("@media ", 1).trimmed();
        check(newPic.startsWith(tmp.filePath("in")) && QFileInfo(newPic).size() == 5000, "import: media paths point at the unpacked copies", newPic);
        check(pj::str(pj::at(pj::at(pj::at(rd.manifest, "songs")[0], "slideActions"), "0")["media"], "path").startsWith(tmp.filePath("in")), "import: a slide background's path too");

        Json other = {{"songs", Json::array({Json{{"id", "s1"}, {"title", "Grace"}, {"lyrics", "old words"}}})},
                      {"themes", Json::array({Json{{"id", "th1"}, {"name", "Navy"}, {"slides", Json::array()}}})},
                      {"libraries", Json::array()}, {"presentations", Json::array()}};
        Pack::Selection all;
        all.songs = {"s1"};
        all.presentations = {"p1"};
        Json a = other;
        auto mr = Pack::merge(a, rd.manifest, all, Pack::Clash::KeepBoth);
        check(mr.songs == 1 && a["songs"].size() == 2 && pj::str(a["songs"][1], "title") == "Grace (2)" && pj::str(a["songs"][1], "id") != "s1",
              "keep both: a copy with its own id and name", QString::fromStdString(a["songs"].dump()).left(200));
        check(pj::str(a["songs"][1], "themeRef") == "th1/l1" && a["themes"].size() == 1, "a theme that came only with a song uses the one already here");
        check(a["libraries"].size() == 1 && pj::str(a["presentations"][0], "libId") == pj::str(a["libraries"][0], "id"), "a presentation brings its library");
        Json b = other;
        Pack::merge(b, rd.manifest, all, Pack::Clash::Replace);
        check(b["songs"].size() == 1 && pj::str(b["songs"][0], "lyrics").contains("Amazing") && pj::str(b["songs"][0], "id") == "s1", "replace: the song is updated in place");
        Json c = other;
        Pack::Selection th;
        th.themes = {"th1"};
        auto tr = Pack::merge(c, rd.manifest, th, Pack::Clash::KeepBoth);
        check(tr.themes == 1 && c["themes"].size() == 2 && pj::str(c["themes"][1], "name") == "Navy (2)" && pj::str(c["themes"][1], "id") != "th1", "a theme asked for is added alongside");
        Json e = other;
        auto sr = Pack::merge(e, rd.manifest, all, Pack::Clash::Skip);
        check(sr.skipped == 1 && sr.presentations == 1 && pj::str(e["songs"][0], "lyrics") == "old words", "skip: what's here stays");
        QFile junk(tmp.filePath("junk.pillarpack"));
        junk.open(QIODevice::WriteOnly);
        junk.write("not a zip");
        junk.close();
        check(!Pack::read(junk.fileName(), tmp.filePath("j")).ok, "a damaged file is refused");
    }
    {   // ProPresenter documents (tests/data/propresenter: made for these checks)
        const QString dir = QStringLiteral(PILLAR_TEST_DATA) + "/propresenter";
        QTemporaryDir tmp;
        QList<ProPresenter::Document> docs;
        QString err;
        check(ProPresenter::isProPresenterFile(dir + "/Amazing Grace.pro"), "ProPresenter 7 .pro is recognised");
        check(ProPresenter::readFile(dir + "/Amazing Grace.pro", tmp.filePath("a"), &docs, &err) && docs.size() == 1, "ProPresenter 7 song reads", err);
        if (docs.size() == 1) {
            const auto &d = docs[0];
            check(d.song && d.title == "Amazing Grace" && d.author == "John Newton" && d.ccli == "22025" && d.copyright == "1779 Public Domain",
                  "ProPresenter 7: title, author, CCLI", d.title + " / " + d.author + " / " + d.ccli + " / " + d.copyright);
            check(d.arrangement == "Verse 1, Chorus, Verse 2, Chorus", "ProPresenter 7: arrangement", d.arrangement);
            check(d.text.contains(QString::fromUtf8("I once was lost but now I’m found")) && d.text.contains("// Start softly")
                      && d.text.contains(QString::fromUtf8("놀라운 은혜 나 같은 죄인 🙏\n살리신 주")),
                  "ProPresenter 7: words (RTF, Unicode, emoji) and notes", d.text);
            Json song = {{"title", ss(d.title)}, {"lyrics", ss(d.text)}, {"arrangement", ss(d.arrangement)}};
            QStringList labels;
            for (const Slide &sl : Slides::forSong(song)) labels << (sl.label.isEmpty() ? "-" : sl.label);
            check(labels.join(",") == "Verse 1,-,Chorus,Verse 2,Chorus", "ProPresenter 7 song plays in its arrangement", labels.join(","));
        }
        docs.clear();
        check(ProPresenter::readFile(dir + "/Be Thou My Vision.pro6", tmp.filePath("b"), &docs, &err) && docs.size() == 1, "ProPresenter 6 song reads", err);
        if (docs.size() == 1) {
            const auto &d = docs[0];
            check(d.song && d.title == "Be Thou My Vision" && d.author == "Mary Byrne" && d.ccli == "30639" && d.arrangement == "Verse 2, Verse 1",
                  "ProPresenter 6: details and arrangement", d.arrangement);
            check(d.text == "[Verse 1]\nBe thou my vision\nO Lord of my heart\n\nNaught be all else to me\nSave that thou art\n// Key of D\n\n"
                            "[Verse 2]\nBe thou my wisdom\nAnd thou my true word",
                  "ProPresenter 6: XAML, plain and RTF text", d.text);
        }
        docs.clear();
        check(ProPresenter::readFile(dir + "/Welcome.pro", tmp.filePath("c"), &docs, &err) && docs.size() == 1, "ProPresenter 7 presentation reads", err);
        if (docs.size() == 1) {
            const auto &d = docs[0];
            auto sl = Slides::parse(d.text);
            check(!d.song && d.media == 2 && d.missingMedia.size() == 1 && sl.size() == 4 && sl[0].hasMedia() && sl[1].hasMedia() && sl[1].text == "Welcome to church"
                      && !sl[2].hasMedia() && sl[2].text == "Announcements" && Slides::isBlank(sl[3]),
                  "ProPresenter 7: pictures found by name, a missing video left out", d.text);
            check(sl.size() && QFileInfo(pj::str(sl[0].media, "path")).fileName() == "welcome-picture.png", "the picture is the one next to the file");
        }
        docs.clear();
        check(ProPresenter::readFile(dir + "/Welcome bundle.proBundle", tmp.filePath("d"), &docs, &err) && docs.size() == 1, "ProPresenter bundle reads", err);
        if (docs.size() == 1) {
            auto sl = Slides::parse(docs[0].text);
            const QString pic = sl.empty() ? QString() : pj::str(sl[0].media, "path");
            check(pic.startsWith(QDir(tmp.filePath("d")).absolutePath()) && QFileInfo(pic).size() == QFileInfo(dir + "/welcome-picture.png").size(),
                  "bundle: its picture is unpacked and used", pic);
        }
        {
            QFile cho(tmp.filePath("song.pro"));
            cho.open(QIODevice::WriteOnly);
            cho.write("{title: Song}\n[G]Hello [C]world\n");
            cho.close();
            check(!ProPresenter::isProPresenterFile(cho.fileName()), "a ChordPro .pro file stays ChordPro");
        }
        check(ProPresenter::rtfToText("{\\rtf1\\ansi{\\fonttbl\\f0 Arial;}\\pard Caf\\'e9\\par {\\*\\x hidden}x\\u8217?y}") == QString::fromUtf8("Café\nx’y"),
              "RTF to text", ProPresenter::rtfToText("{\\rtf1\\ansi{\\fonttbl\\f0 Arial;}\\pard Caf\\'e9\\par {\\*\\x hidden}x\\u8217?y}"));
    }

    std::printf("%s\n", fails ? "FAILED" : "all passed");
    return fails ? 1 : 0;
}
