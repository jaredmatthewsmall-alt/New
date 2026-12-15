#include "Store.h"

#include "Themes.h"

#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QStandardPaths>
#include <QDebug>

Store &Store::instance() {
    static Store s;
    return s;
}

Store::Store() {
    saveTimer_.setSingleShot(true);
    saveTimer_.setInterval(300);
    connect(&saveTimer_, &QTimer::timeout, this, [this] { saveNow(); });
}

QString Store::dataDir() {
    // %APPDATA%\Pillar on Windows (the folder the Electron version used), ~/.local/share/Pillar elsewhere.
    // PILLAR_DATA_DIR overrides it (handy for testing with a separate library).
    if (qEnvironmentVariableIsSet("PILLAR_DATA_DIR")) return qEnvironmentVariable("PILLAR_DATA_DIR");
    QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
#ifdef Q_OS_WIN
    base = qEnvironmentVariable("APPDATA", base);
#endif
    return QDir(base).filePath("Pillar");
}

QString Store::storeFile() { return dataDir() + "/library.json"; }
QString Store::prefsFile() { return dataDir() + "/prefs.json"; }

Json Store::defaultSettings() {
    return {
        {"outputDisplay", nullptr}, {"fontFamily", "Segoe UI"}, {"fontWeight", 600}, {"textColor", "#ffffff"},
        {"maxFontSize", 110}, {"textAlign", "center"}, {"textShadow", true},
        {"background", {{"type", "color"}, {"color", "#000000"}, {"file", nullptr}, {"dim", 0.35}}},
        {"transition", 400}, {"showReference", true}, {"referencePosition", "bottom"}, {"lowerThird", false},
        {"defaultBible", "KJV"}, {"resolution", "1920x1080"}, {"stageDisplay", nullptr}, {"stageLayout", "standard"},
        {"clock24", false}, {"logo", nullptr}, {"versesPerSlide", 1}};
}

void Store::load() {
    Json s;
    QFile f(storeFile());
    bool ok = false;
    if (f.open(QIODevice::ReadOnly)) {
        QByteArray bytes = f.readAll();
        try { s = Json::parse(bytes.constData(), bytes.constData() + bytes.size()); ok = s.is_object(); } catch (...) { ok = false; }
    }
    Json def = {{"songs", Json::array()}, {"schedule", Json::array()}, {"settings", defaultSettings()}};
    if (!ok) { data = def; return; }
    // { ...DEFAULT_STORE, ...s, settings: { ...DEFAULT_STORE.settings, ...s.settings } }
    Json out = def;
    for (auto it = s.begin(); it != s.end(); ++it) out[it.key()] = it.value();
    Json st = defaultSettings();
    for (auto it = pj::at(s, "settings").begin(); pj::at(s, "settings").is_object() && it != pj::at(s, "settings").end(); ++it)
        st[it.key()] = it.value();
    out["settings"] = st;
    data = out;
}

void Store::saveSoon() { saveTimer_.start(); }

bool Store::saveNow() {
    saveTimer_.stop();
    QDir().mkpath(dataDir());
    QSaveFile f(storeFile());   // written to a temp file, then renamed: never half-written
    if (!f.open(QIODevice::WriteOnly)) { qWarning() << "Could not save library:" << f.errorString(); return false; }
    f.write(QByteArray::fromStdString(data.dump(2)));
    bool ok = f.commit();
    if (ok) emit saved();
    return ok;
}

void Store::migrateOldData() {
    QDir data(dataDir());
    QDir old(QDir(dataDir()).absoluteFilePath("../PulpitShow"));
    if (QFile::exists(storeFile()) || !QFile::exists(old.filePath("library.json"))) return;
    QDir().mkpath(dataDir());
    QFile::copy(old.filePath("library.json"), storeFile());
    if (old.exists("bibles")) {
        QDir().mkpath(data.filePath("bibles"));
        QDir ob(old.filePath("bibles"));
        for (const QString &f : ob.entryList(QDir::Files)) QFile::copy(ob.filePath(f), data.filePath("bibles/" + f));
    }
}

Json Store::readPrefs() {
    QFile f(prefsFile());
    if (!f.open(QIODevice::ReadOnly)) return Json::object();
    try { return Json::parse(f.readAll().toStdString()); } catch (...) { return Json::object(); }
}

void Store::writePrefs(const Json &p) {
    QDir().mkpath(dataDir());
    QSaveFile f(prefsFile());
    if (!f.open(QIODevice::WriteOnly)) return;
    f.write(QByteArray::fromStdString(p.dump(2)));
    f.commit();
}

Json *Store::mediaFile(const std::string &id, Json **folder) {
    for (auto &f : pj::arr(data, "media")) {
        if (Json *m = pj::findById(pj::arr(f, "files"), id)) {
            if (folder) *folder = &f;
            return m;
        }
    }
    return nullptr;
}

Json Store::defaultScreens(const Json &s) {
    Json outDisp = pj::at(s, "outputDisplay"), stgDisp = pj::at(s, "stageDisplay");
    return {{"audience", Json::array({{{"id", "aud1"}, {"name", "Main Projector"}, {"display", outDisp}, {"resolution", ss(pj::str(s, "resolution", "auto"))}}})},
            {"stage", Json::array({{{"id", "stg1"}, {"name", "Stage Screen 1"}, {"display", stgDisp}, {"layout", ss(pj::str(s, "stageLayout", "standard"))}}})}};
}

Json Store::defaultTimers() {
    auto t = [](const char *id, const char *name, const char *mode, int dur, const char *target, bool overrun) {
        return Json{{"id", id}, {"name", name}, {"mode", mode}, {"duration", dur}, {"base", dur}, {"running", false},
                    {"startedAt", 0}, {"target", target}, {"overrun", overrun}};
    };
    return Json::array({t("tm1", "Countdown 1", "countdown", 1800, "19:00", true), t("tm2", "Countdown to service", "totime", 0, "10:30", false),
                        t("tm3", "Elapsed Time", "countup", 0, "00:00", true), t("tm4", "Sermon", "countdown", 35 * 60, "00:00", true),
                        t("tm5", "Wrap Up", "countdown", 300, "00:00", true)});
}

Json Store::defaultMacros() {
    auto m = [](const char *name, const char *color, Json actions) {
        return Json{{"id", uid()}, {"name", name}, {"color", color}, {"actions", actions}};
    };
    auto layout = [](const char *l) { return Json{{"type", "stageLayout"}, {"screen", "all"}, {"layout", l}}; };
    return Json::array({
        m("Stage Display – Vocals", "#c0392b", Json::array({layout("lyrics")})),
        m("Stage Display – Band / Video", "#2e7d4f", Json::array({layout("slides")})),
        m("Stage Display – Current + Next", "#0b3275", Json::array({layout("standard")})),
        m("Stage Display – Teaching Countdown", "#fdc906",
          Json::array({layout("speaker"), {{"type", "timerRestart"}, {"timer", "tm4"}}, {{"type", "stageTimer"}, {"timer", "tm4"}}})),
        m("Wrap Up", "#c3c7ce",
          Json::array({{{"type", "timerRestart"}, {"timer", "tm5"}}, {{"type", "stageTimer"}, {"timer", "tm5"}},
                       {{"type", "message"}, {"text", "Please wrap up"}, {"flash", true}}})),
        m("End of service", "#555a62", Json::array({{{"type", "clearAll"}}, {{"type", "messageHide"}}, {{"type", "logo"}}}))});
}

Json Store::starterSongs() {
    return Json::array({
        {{"title", "Amazing Grace"}, {"author", "John Newton (public domain)"},
         {"lyrics", "[Verse 1]\nAmazing grace! How sweet the sound\nThat saved a wretch like me!\nI once was lost, but now am found;\nWas blind, but now I see.\n\n"
                    "[Verse 2]\n'Twas grace that taught my heart to fear,\nAnd grace my fears relieved;\nHow precious did that grace appear\nThe hour I first believed.\n\n"
                    "[Verse 3]\nThrough many dangers, toils and snares,\nI have already come;\n'Tis grace hath brought me safe thus far,\nAnd grace will lead me home.\n\n"
                    "[Verse 4]\nWhen we've been there ten thousand years,\nBright shining as the sun,\nWe've no less days to sing God's praise\nThan when we'd first begun."}},
        {{"title", "Holy, Holy, Holy"}, {"author", "Reginald Heber (public domain)"},
         {"lyrics", "[Verse 1]\nHoly, holy, holy! Lord God Almighty!\nEarly in the morning our song shall rise to Thee;\nHoly, holy, holy, merciful and mighty!\nGod in three Persons, blessèd Trinity!\n\n"
                    "[Verse 2]\nHoly, holy, holy! All the saints adore Thee,\nCasting down their golden crowns around the glassy sea;\nCherubim and seraphim falling down before Thee,\nWhich wert, and art, and evermore shalt be.\n\n"
                    "[Verse 3]\nHoly, holy, holy! Though the darkness hide Thee,\nThough the eye of sinful man Thy glory may not see;\nOnly Thou art holy; there is none beside Thee,\nPerfect in power, in love, and purity.\n\n"
                    "[Verse 4]\nHoly, holy, holy! Lord God Almighty!\nAll Thy works shall praise Thy name, in earth, and sky, and sea;\nHoly, holy, holy; merciful and mighty!\nGod in three Persons, blessèd Trinity!"}}});
}

void Store::migrate() {
    Json &st = data;
    Json &s = settings();
    if (!pj::at(st, "playlists").is_array()) {
        Json pls = Json::array();
        const Json &sched = pj::at(st, "schedule");
        if (sched.is_array() && !sched.empty()) {
            Json items = Json::array();
            for (auto i : sched) { if (!pj::truthy(pj::at(i, "id"))) i["id"] = uid(); items.push_back(i); }
            pls.push_back({{"id", uid()}, {"name", "Service"}, {"items", items}});
        }
        pls.push_back({{"id", uid()}, {"name", ss(todayString())}, {"items", Json::array()}});
        pls.push_back({{"id", uid()}, {"name", "Practice"}, {"items", Json::array()}});
        st["playlists"] = pls;
    }
    st.erase("schedule");
    if (!pj::at(st, "media").is_array()) {
        st["media"] = Json::array({
            {{"id", uid()}, {"name", "Backgrounds"}, {"mode", "background"}, {"loop", true}, {"files", Json::array()}},
            {{"id", uid()}, {"name", "Announcements"}, {"mode", "foreground"}, {"loop", false}, {"files", Json::array()}},
            {{"id", uid()}, {"name", "Countdowns"}, {"mode", "foreground"}, {"loop", false}, {"files", Json::array()}}});
    }
    if (!pj::truthy(pj::at(s, "theme"))) s["theme"] = Themes::fromLegacy(s);
    if (!pj::truthy(pj::at(s, "screens"))) s["screens"] = defaultScreens(s);
    if (!pj::at(st, "timers").is_array()) { st["timers"] = defaultTimers(); st["stageTimerId"] = nullptr; }
    if (!pj::at(st, "macros").is_array()) st["macros"] = defaultMacros();
    if (!pj::at(st, "libraries").is_array())
        st["libraries"] = Json::array({{{"id", "lib-sermons"}, {"name", "Sermons"}}, {{"id", "lib-announcements"}, {"name", "Announcements"}}});
    if (!pj::at(st, "presentations").is_array()) st["presentations"] = Json::array();
    if (!pj::at(st, "themes").is_array()) st["themes"] = Themes::starterThemes();
    if (!pj::at(s, "clearGroups").is_array())
        s["clearGroups"] = Json::array({{{"id", "cg-mm"}, {"name", "Media & Messages"}, {"layers", Json::array({"media", "messages"})}},
                                        {{"id", "cg-tm"}, {"name", "Text & Messages"}, {"layers", Json::array({"slide", "messages"})}}});
    if (!pj::truthy(pj::at(s, "themeFor"))) s["themeFor"] = {{"song", ""}, {"bible", ""}, {"pres", ""}};
    if (!pj::truthy(pj::at(st, "seeded"))) {
        st["seeded"] = true;
        if (!pj::at(st, "songs").is_array() || st["songs"].empty()) {
            Json songs = Json::array();
            for (auto s2 : starterSongs()) { Json x = {{"id", uid()}}; for (auto it = s2.begin(); it != s2.end(); ++it) x[it.key()] = it.value(); songs.push_back(x); }
            st["songs"] = songs;
        }
    }
    pj::arr(st, "songs");
}
