// Checks of the core logic ported from the control window: slides, songs, timers, translations, store.
#include "core/I18n.h"
#include "core/Slides.h"
#include "core/StageTimer.h"
#include "core/Store.h"
#include "core/Themes.h"

#include <QCoreApplication>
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

    std::printf("%s\n", fails ? "FAILED" : "all passed");
    return fails ? 1 : 0;
}
