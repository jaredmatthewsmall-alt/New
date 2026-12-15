// Pillar's library: songs, presentations, playlists, media folders, themes, timers, macros and settings,
// kept in <AppData>/Pillar/library.json (the same file and format as the Electron version).
#pragma once

#include "Common.h"

#include <QObject>
#include <QTimer>

class Store : public QObject {
    Q_OBJECT
public:
    static Store &instance();

    static QString dataDir();      // %APPDATA%\Pillar on Windows
    static QString storeFile();    // <dataDir>/library.json
    static QString prefsFile();    // <dataDir>/prefs.json

    Json data;                     // the whole library
    Json &settings() { return pj::obj(data, "settings"); }
    const Json &settings() const { return pj::at(data, "settings"); }

    void load();
    void saveSoon();               // debounced (300 ms), like the original
    bool saveNow();

    // First run, and upgrading data saved by earlier versions
    void migrate();
    // Carry data over from PulpitShow (Pillar's old name) once
    static void migrateOldData();

    // Small per-machine preferences (shortcut prompts)
    static Json readPrefs();
    static void writePrefs(const Json &p);

    // Lookups
    Json *song(const std::string &id) { return pj::findById(pj::arr(data, "songs"), id); }
    Json *presentation(const std::string &id) { return pj::findById(pj::arr(data, "presentations"), id); }
    Json *playlist(const std::string &id) { return pj::findById(pj::arr(data, "playlists"), id); }
    Json *mediaFolder(const std::string &id) { return pj::findById(pj::arr(data, "media"), id); }
    // A media file in any folder: returns the file, and its folder in *folder
    Json *mediaFile(const std::string &id, Json **folder = nullptr);

    static Json defaultSettings();
    static Json defaultScreens(const Json &settings);
    static Json defaultTimers();
    static Json defaultMacros();
    static Json starterSongs();

signals:
    void saved();

private:
    Store();
    QTimer saveTimer_;
};

inline Store &store() { return Store::instance(); }
inline Json &S() { return Store::instance().settings(); }
