#include "Themes.h"

namespace Themes {

const Json &defaultTheme() {
    static const Json t = {
        {"box", {{"x", 5.73}, {"y", 8.33}, {"w", 88.54}, {"h", 77.78}, {"rotation", 0}, {"opacity", 1}, {"visible", true}, {"radius", 0}, {"padding", 20},
                 {"fill", {{"on", false}, {"color", "#000000"}, {"alpha", 0.6}}},
                 {"stroke", {{"on", false}, {"color", "#ffffff"}, {"width", 4}}},
                 {"shadow", {{"on", false}, {"color", "#000000"}, {"alpha", 0.6}, {"blur", 40}, {"x", 0}, {"y", 12}}},
                 {"feather", {{"on", false}, {"amount", 30}}},
                 {"blur", {{"on", false}, {"amount", 24}}}}},
        {"text", {{"font", "Segoe UI"}, {"weight", 600}, {"size", 110}, {"scaling", "fit"}, {"bold", false}, {"italic", false},
                  {"underline", false}, {"strike", false}, {"caps", "none"}, {"fillMode", "color"}, {"color", "#ffffff"},
                  {"gradient", {{"from", "#ffffff"}, {"to", "#fdc906"}, {"angle", 180}}}, {"media", nullptr},
                  {"fx", {{"blur", 14}}}, {"fade", {{"to", 0.15}, {"angle", 180}}},
                  {"align", "center"}, {"valign", "middle"}, {"lineHeight", 1.22}, {"letterSpacing", 0},
                  {"stroke", {{"on", false}, {"color", "#000000"}, {"width", 3}}},
                  {"shadow", {{"on", true}, {"color", "#000000"}, {"alpha", 0.85}, {"blur", 18}, {"x", 0}, {"y", 4}}}}},
        {"ref", {{"show", true}, {"position", "bottom"}, {"size", 46}}},
        {"objects", Json::array()}};
    return t;
}

const std::vector<std::pair<std::string, Json>> &presets() {
    static const std::vector<std::pair<std::string, Json>> p = {
        {"full", {{"label", "Full screen"}, {"box", {{"x", 5.73}, {"y", 8.33}, {"w", 88.54}, {"h", 77.78}, {"rotation", 0}, {"fill", {{"on", false}}}}},
                  {"text", {{"valign", "middle"}, {"align", "center"}}}, {"ref", {{"position", "bottom"}}}}},
        {"lower", {{"label", "Lower third (livestream)"},
                   {"box", {{"x", 4.2}, {"y", 68}, {"w", 91.6}, {"h", 26}, {"radius", 18}, {"fill", {{"on", true}, {"color", "#000000"}, {"alpha", 0.62}}}}},
                   {"text", {{"size", 64}, {"valign", "middle"}, {"align", "center"}}}, {"ref", {{"position", "below"}, {"size", 34}}}}},
        {"top", {{"label", "Top third"},
                 {"box", {{"x", 4.2}, {"y", 5}, {"w", 91.6}, {"h", 30}, {"radius", 18}, {"fill", {{"on", true}, {"color", "#000000"}, {"alpha", 0.55}}}}},
                 {"text", {{"size", 70}}}, {"ref", {{"position", "below"}, {"size", 34}}}}},
        {"left", {{"label", "Left half"},
                  {"box", {{"x", 4}, {"y", 8}, {"w", 46}, {"h", 84}, {"fill", {{"on", true}, {"color", "#011f53"}, {"alpha", 0.8}}}, {"radius", 12}}},
                  {"text", {{"align", "left"}}}, {"ref", {{"position", "below"}}}}},
        {"boxed", {{"label", "Centred card"},
                   {"box", {{"x", 12}, {"y", 15}, {"w", 76}, {"h", 62}, {"radius", 24}, {"fill", {{"on", true}, {"color", "#000000"}, {"alpha", 0.5}}},
                            {"blur", {{"on", true}, {"amount", 24}}}}},
                   {"ref", {{"position", "below"}}}}}};
    return p;
}

Json normTheme(const Json &t) { return pj::merge(defaultTheme(), t.is_object() ? t : Json::object()); }

Json normObject(const Json &o) {
    const Json &base = defaultTheme();
    Json objectBox = {{"padding", 10}, {"fill", {{"on", false}, {"color", "#011f53"}, {"alpha", 1}}}};
    Json objectText = {{"size", 60}, {"shadow", {{"on", false}}}};
    Json out = {{"id", pj::at(o, "id")},
                {"type", ss(pj::str(o, "type", "shape"))},
                {"name", ss(pj::str(o, "name"))},
                {"content", ss(pj::str(o, "content"))},
                {"media", pj::truthy(pj::at(o, "media")) ? pj::at(o, "media") : Json(nullptr)},
                {"fit", ss(pj::str(o, "fit", "contain"))},
                {"slides", pj::at(o, "slides").is_array() ? pj::at(o, "slides") : Json(nullptr)}};
    // a shape's outline: "rect" (corners rounded by box.radius), "ellipse" or "line" (across the box)
    const QString kind = pj::str(o, "shape", "rect");
    out["shape"] = ss(kind == "ellipse" || kind == "line" ? kind : QString("rect"));
    // added on the slide itself (Edit), not part of its template: kept when another template is put on it
    if (pj::boolean(o, "own")) out["own"] = true;
    out["box"] = pj::merge(pj::merge(base["box"], objectBox), pj::at(o, "box"));
    out["text"] = pj::merge(pj::merge(base["text"], objectText), pj::at(o, "text"));
    if (out["content"].get<std::string>().empty()) out["content"] = "";
    return out;
}

Json fromLegacy(const Json &s) {
    Json t = normTheme({{"text", {{"font", ss(pj::str(s, "fontFamily", "Segoe UI"))},
                                  {"weight", pj::num(s, "fontWeight", 600)},
                                  {"color", ss(pj::str(s, "textColor", "#ffffff"))},
                                  {"size", pj::num(s, "maxFontSize", 110)},
                                  {"align", ss(pj::str(s, "textAlign", "center"))},
                                  {"shadow", {{"on", pj::at(s, "textShadow") != Json(false)}}}}},
                        {"ref", {{"show", pj::at(s, "showReference") != Json(false)},
                                 {"position", pj::str(s, "referencePosition") == "top" ? "top" : "bottom"}}}});
    if (pj::boolean(s, "lowerThird")) {
        for (auto &[id, p] : presets())
            if (id == "lower") t = pj::merge(t, p);
    }
    return t;
}

namespace {

int counter = 0;
std::string oid() { return "st" + std::to_string(++counter); }

Json bg(const char *color, double alpha = 1) {
    return {{"id", oid()}, {"type", "shape"}, {"name", "Background"},
            {"box", {{"x", 0}, {"y", 0}, {"w", 100}, {"h", 100}, {"padding", 0}, {"fill", {{"on", true}, {"color", color}, {"alpha", alpha}}}}}};
}
Json bar(double x, double y, double w, double h, const char *color, const char *name = "Bar") {
    return {{"id", oid()}, {"type", "shape"}, {"name", name},
            {"box", {{"x", x}, {"y", y}, {"w", w}, {"h", h}, {"padding", 0}, {"fill", {{"on", true}, {"color", color}, {"alpha", 1}}}}}};
}
Json label(const char *content, double x, double y, double w, double h, Json text) {
    Json t = {{"size", 40}, {"weight", 700}};
    for (auto it = text.begin(); it != text.end(); ++it) t[it.key()] = it.value();
    return {{"id", oid()}, {"type", "text"}, {"name", content}, {"content", content},
            {"box", {{"x", x}, {"y", y}, {"w", w}, {"h", h}, {"padding", 4}}}, {"text", t}};
}
Json L(const char *name, const char *kind, Json theme) { return {{"id", oid()}, {"name", name}, {"kind", kind}, {"theme", theme}}; }
const Json MAIN = {{"id", "main"}};
const char *NAVY = "#011f53", *GOLD = "#fdc906", *INK = "#111418";
const Json noShadow = {{"on", false}};

}  // namespace

Json starterThemes() {
    counter = 0;
    Json pillar = {{"id", "th-pillar"}, {"name", "Pillar Navy"}, {"folder", ""}, {"slides", Json::array({
        L("Title", "title", {{"box", {{"x", 8}, {"y", 30}, {"w", 84}, {"h", 40}}},
                             {"text", {{"size", 140}, {"weight", 800}, {"caps", "upper"}, {"color", GOLD}, {"letterSpacing", 4}, {"shadow", noShadow}}},
                             {"objects", Json::array({bg(NAVY), bar(40, 72, 20, 0.6, GOLD, "Underline"), MAIN})}}),
        L("Main Point", "point", {{"box", {{"x", 10}, {"y", 22}, {"w", 80}, {"h", 56}}},
                                  {"text", {{"size", 96}, {"weight", 700}, {"align", "left"}, {"shadow", noShadow}}},
                                  {"objects", Json::array({bg(NAVY), bar(6, 26, 0.7, 48, GOLD, "Gold bar"), MAIN})}}),
        L("Scripture", "scripture", {{"box", {{"x", 8}, {"y", 12}, {"w", 84}, {"h", 66}}},
                                     {"text", {{"size", 74}, {"weight", 500}, {"shadow", noShadow}}}, {"ref", {{"position", "below"}, {"size", 40}}},
                                     {"objects", Json::array({bg(NAVY), bar(0, 94, 100, 6, GOLD, "Footer"), MAIN})}}),
        L("Quote", "quote", {{"box", {{"x", 12}, {"y", 24}, {"w", 76}, {"h", 52}}},
                             {"text", {{"size", 80}, {"italic", true}, {"weight", 500}, {"shadow", noShadow}}},
                             {"objects", Json::array({bg(NAVY), label("\xE2\x80\x9C", 6, 8, 12, 30, {{"size", 260}, {"color", GOLD}, {"font", "Georgia"}}), MAIN})}}),
        L("Lyrics", "lyrics", {{"box", {{"x", 6}, {"y", 10}, {"w", 88}, {"h", 80}}}, {"text", {{"size", 100}, {"weight", 700}}},
                               {"objects", Json::array({bg(NAVY, 0.55), MAIN})}}),
        L("Lower 3rd Lyrics", "lyrics", {{"box", {{"x", 4.2}, {"y", 70}, {"w", 91.6}, {"h", 24}, {"radius", 16},
                                                  {"fill", {{"on", true}, {"color", NAVY}, {"alpha", 0.88}}}, {"stroke", {{"on", true}, {"color", GOLD}, {"width", 3}}}}},
                                         {"text", {{"size", 60}, {"weight", 700}}}, {"ref", {{"position", "below"}, {"size", 30}}}}),
        L("Lower 3rd Scripture", "scripture", {{"box", {{"x", 4.2}, {"y", 64}, {"w", 91.6}, {"h", 30}, {"radius", 16}, {"fill", {{"on", true}, {"color", NAVY}, {"alpha", 0.9}}}}},
                                               {"text", {{"size", 50}, {"weight", 500}}}, {"ref", {{"position", "below"}, {"size", 30}}},
                                               {"objects", Json::array({MAIN, bar(4.2, 64, 0.6, 30, GOLD, "Gold edge")})}})})}};

    Json whiteStroke5 = {{"on", true}, {"color", "#ffffff"}, {"width", 5}}, whiteStroke4 = {{"on", true}, {"color", "#ffffff"}, {"width", 4}},
         whiteStroke3 = {{"on", true}, {"color", "#ffffff"}, {"width", 3}};
    Json black = {{"id", "th-black"}, {"name", "Black"}, {"folder", ""}, {"slides", Json::array({
        L("Title & Subtitle", "title", {{"box", {{"x", 20}, {"y", 34}, {"w", 60}, {"h", 24}, {"stroke", whiteStroke5}}},
                                        {"text", {{"size", 96}, {"weight", 800}, {"caps", "upper"}, {"letterSpacing", 6}, {"shadow", noShadow}}},
                                        {"objects", Json::array({bg("#000000"), label("SUBTITLE GOES HERE", 20, 60, 60, 8, {{"size", 34}, {"weight", 500}, {"letterSpacing", 4}, {"color", "#bfc4cc"}}), MAIN})}}),
        L("Title", "title", {{"box", {{"x", 20}, {"y", 38}, {"w", 60}, {"h", 24}, {"stroke", whiteStroke5}}},
                             {"text", {{"size", 104}, {"weight", 800}, {"caps", "upper"}, {"letterSpacing", 6}, {"shadow", noShadow}}},
                             {"objects", Json::array({bg("#000000"), MAIN})}}),
        L("Main Point", "point", {{"box", {{"x", 10}, {"y", 16}, {"w", 80}, {"h", 68}, {"stroke", whiteStroke4}, {"padding", 50}}},
                                  {"text", {{"size", 80}, {"weight", 700}, {"align", "left"}, {"valign", "top"}, {"shadow", noShadow}}},
                                  {"objects", Json::array({bg("#000000"), MAIN})}}),
        L("Scripture", "scripture", {{"box", {{"x", 10}, {"y", 14}, {"w", 80}, {"h", 64}}}, {"text", {{"size", 70}, {"weight", 500}, {"shadow", noShadow}}},
                                     {"ref", {{"position", "below"}, {"size", 36}}}, {"objects", Json::array({bg("#000000"), MAIN})}}),
        L("Quote", "quote", {{"box", {{"x", 12}, {"y", 24}, {"w", 76}, {"h", 52}}}, {"text", {{"size", 76}, {"italic", true}, {"weight", 500}, {"shadow", noShadow}}},
                             {"objects", Json::array({bg("#000000"), MAIN})}}),
        L("General Text Slide", "text", {{"box", {{"x", 12}, {"y", 18}, {"w", 76}, {"h", 64}, {"stroke", whiteStroke4}, {"padding", 40}}},
                                         {"text", {{"size", 64}, {"weight", 500}, {"shadow", noShadow}}}, {"objects", Json::array({bg("#000000"), MAIN})}}),
        L("Lyrics", "lyrics", {{"box", {{"x", 14}, {"y", 36}, {"w", 72}, {"h", 28}, {"stroke", whiteStroke4}, {"fill", {{"on", true}, {"color", "#000000"}, {"alpha", 0.7}}}}},
                               {"text", {{"size", 64}, {"weight", 700}, {"caps", "upper"}}}}),
        L("Lower 3rd Lyrics", "lyrics", {{"box", {{"x", 10}, {"y", 76}, {"w", 80}, {"h", 18}, {"stroke", whiteStroke3}, {"fill", {{"on", true}, {"color", "#000000"}, {"alpha", 0.75}}}}},
                                         {"text", {{"size", 52}, {"weight", 700}, {"caps", "upper"}}}}),
        L("Lower 3rd Scripture", "scripture", {{"box", {{"x", 10}, {"y", 70}, {"w", 80}, {"h", 24}, {"stroke", whiteStroke3}, {"fill", {{"on", true}, {"color", "#000000"}, {"alpha", 0.8}}}}},
                                               {"text", {{"size", 44}, {"weight", 500}}}, {"ref", {{"position", "below"}, {"size", 28}}}})})}};

    Json white = {{"id", "th-white"}, {"name", "White"}, {"folder", ""}, {"slides", Json::array({
        L("Title", "title", {{"box", {{"x", 12}, {"y", 34}, {"w", 76}, {"h", 32}}},
                             {"text", {{"size", 120}, {"weight", 800}, {"caps", "upper"}, {"color", INK}, {"letterSpacing", 6}, {"shadow", noShadow}}},
                             {"objects", Json::array({bg("#f5f5f2"), MAIN})}}),
        L("Main Point", "point", {{"box", {{"x", 10}, {"y", 20}, {"w", 80}, {"h", 60}}},
                                  {"text", {{"size", 88}, {"weight", 700}, {"color", INK}, {"align", "left"}, {"shadow", noShadow}}},
                                  {"objects", Json::array({bg("#f5f5f2"), bar(6, 24, 0.6, 52, NAVY), MAIN})}}),
        L("Scripture", "scripture", {{"box", {{"x", 10}, {"y", 14}, {"w", 80}, {"h", 64}}}, {"text", {{"size", 70}, {"weight", 500}, {"color", INK}, {"shadow", noShadow}}},
                                     {"ref", {{"position", "below"}, {"size", 36}}}, {"objects", Json::array({bg("#f5f5f2"), MAIN})}}),
        L("Lyrics", "lyrics", {{"box", {{"x", 6}, {"y", 10}, {"w", 88}, {"h", 80}}}, {"text", {{"size", 96}, {"weight", 700}, {"color", INK}, {"shadow", noShadow}}},
                               {"objects", Json::array({bg("#f5f5f2"), MAIN})}})})}};

    Json lyricStyles = {{"id", "th-lyricstyles"}, {"name", "Lyric Styles"}, {"folder", "Lyric Styles"}, {"slides", Json::array({
        L("Black Box", "lyrics", {{"box", {{"x", 14}, {"y", 38}, {"w", 72}, {"h", 24}, {"fill", {{"on", true}, {"color", "#000000"}, {"alpha", 0.78}}}, {"radius", 6}}},
                                  {"text", {{"size", 60}, {"weight", 700}, {"shadow", noShadow}}}}),
        L("White Box", "lyrics", {{"box", {{"x", 14}, {"y", 38}, {"w", 72}, {"h", 24}, {"fill", {{"on", true}, {"color", "#ffffff"}, {"alpha", 0.95}}}, {"radius", 6}}},
                                  {"text", {{"size", 60}, {"weight", 700}, {"color", INK}, {"shadow", noShadow}}}}),
        L("Lines", "lyrics", {{"box", {{"x", 14}, {"y", 36}, {"w", 72}, {"h", 28}}}, {"text", {{"size", 60}, {"weight", 700}, {"caps", "upper"}, {"letterSpacing", 2}}},
                              {"objects", Json::array({bar(12, 38, 0.35, 24, "#ffffff", "Left line"), bar(87.65, 38, 0.35, 24, "#ffffff", "Right line"), MAIN})}}),
        L("Cut Out", "lyrics", {{"box", {{"x", 10}, {"y", 30}, {"w", 80}, {"h", 40}, {"fill", {{"on", true}, {"color", "#000000"}, {"alpha", 1}}}, {"radius", 10}}},
                                {"text", {{"size", 90}, {"weight", 900}, {"caps", "upper"}, {"fillMode", "cutout"}}}}),
        L("Navy & Gold", "lyrics", {{"box", {{"x", 8}, {"y", 66}, {"w", 84}, {"h", 26}, {"radius", 14}, {"fill", {{"on", true}, {"color", NAVY}, {"alpha", 0.9}}},
                                             {"stroke", {{"on", true}, {"color", GOLD}, {"width", 3}}}}},
                                    {"text", {{"size", 58}, {"weight", 700}}}})})}};

    return Json::array({pillar, black, white, lyricStyles});
}

Json sampleFor(const std::string &kind) {
    static const Json samples = {
        {"title", {{"text", "Your title here"}}},
        {"point", {{"text", "Your first point goes here"}}},
        {"scripture", {{"text", "For God so loved the world, that he gave his only begotten Son, that whosoever believeth in him should not perish, but have everlasting life."},
                       {"reference", "John 3:16  \xC2\xB7  KJV"}}},
        {"quote", {{"text", "A quote about something that will inspire your church."}}},
        {"text", {{"text", "A general text slide for announcements and anything else."}}},
        {"lyrics", {{"text", "Amazing grace! How sweet the sound\nThat saved a wretch like me!"}}}};
    Json s = samples.contains(kind) ? samples[kind] : samples["lyrics"];
    s["idx"] = 0;
    return s;
}

const std::vector<std::pair<QString, QString>> &resolutions() {
    static const std::vector<std::pair<QString, QString>> r = {
        {"auto", "Match output screen"},
        {"1280x720", QString::fromUtf8("1280 × 720 — HD 720p (16:9)")},
        {"1920x1080", QString::fromUtf8("1920 × 1080 — Full HD 1080p (16:9)")},
        {"2560x1440", QString::fromUtf8("2560 × 1440 — QHD 1440p (16:9)")},
        {"3840x2160", QString::fromUtf8("3840 × 2160 — 4K UHD (16:9)")},
        {"4096x2160", QString::fromUtf8("4096 × 2160 — DCI 4K (17:9)")},
        {"1920x1200", QString::fromUtf8("1920 × 1200 — WUXGA (16:10)")},
        {"2560x1600", QString::fromUtf8("2560 × 1600 — WQXGA (16:10)")},
        {"3840x2400", QString::fromUtf8("3840 × 2400 — WQUXGA (16:10)")},
        {"1024x768", QString::fromUtf8("1024 × 768 — XGA (4:3)")},
        {"1600x1200", QString::fromUtf8("1600 × 1200 — UXGA (4:3)")},
        {"2048x1536", QString::fromUtf8("2048 × 1536 — QXGA (4:3)")}};
    return r;
}

bool isFxMode(const QString &m, QString *mask, QString *filter) {
    QString a, b;
    if (m == "invertText") { a = "text"; b = "invert"; }
    else if (m == "blurText") { a = "text"; b = "blur"; }
    else if (m == "invertBg") { a = "holes"; b = "invert"; }
    else if (m == "blurBg") { a = "holes"; b = "blur"; }
    else return false;
    if (mask) *mask = a;
    if (filter) *filter = b;
    return true;
}

}  // namespace Themes
