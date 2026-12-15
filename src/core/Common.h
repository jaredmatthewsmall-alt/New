// Shared helpers: the JSON type used for Pillar's data (library.json, playlists, themes)
// and small conversions between it and Qt types.
#pragma once

#include <nlohmann/json.hpp>
#include <QColor>
#include <QString>
#include <string>

// Pillar's data is JSON on disk (the same format the Electron version wrote).
// nlohmann::json keeps objects in a std::map, so references to members stay valid while other
// keys are added; that matters because the interface code holds references into the library.
using Json = nlohmann::json;

inline QString qs(const std::string &s) { return QString::fromStdString(s); }
inline std::string ss(const QString &s) { return s.toStdString(); }

namespace pj {

// A null that lives forever, so lookups can return a reference to it.
const Json &nullJson();

// j[key] if j is an object that has it, otherwise null (never throws, never inserts).
const Json &at(const Json &j, const char *key);
inline const Json &at(const Json &j, const std::string &key) { return at(j, key.c_str()); }

// JavaScript-style truthiness: null, false, 0, NaN and "" are false.
bool truthy(const Json &v);

// Typed reads with defaults. Numbers in strings are accepted ("12" -> 12), like JS's +x.
QString str(const Json &j, const char *key, const QString &def = QString());
double num(const Json &j, const char *key, double def = 0);
int integer(const Json &j, const char *key, int def = 0);
bool boolean(const Json &j, const char *key, bool def = false);
QString toQString(const Json &v, const QString &def = QString());
double toNumber(const Json &v, double def = 0);

// The value at a dotted path ("box.fill.color"), or null.
const Json &path(const Json &j, const std::string &dotted);
// Set the value at a dotted path, creating objects on the way.
void setPath(Json &j, const std::string &dotted, const Json &value);

// Pillar's theme merge: objects merge key by key, everything else (arrays, values) is replaced.
// If `over` isn't an object, `base` is kept (same as the original renderer's merge()).
Json merge(const Json &base, const Json &over);

// Ensure j[key] is an array / object and return it.
Json &arr(Json &j, const char *key);
Json &obj(Json &j, const char *key);

// Find the element of an array whose "id" equals id.
Json *findById(Json &array, const std::string &id);
const Json *findById(const Json &array, const std::string &id);

}  // namespace pj

// A short random id, like the original's Math.random().toString(36).slice(2, 10)
std::string uid();
// Today's date as YYYY-MM-DD
QString todayString();
// Current time in milliseconds since the epoch (the unit timers use)
qint64 nowMs();

// "#rrggbb" + alpha (0..1) -> QColor
QColor hexColor(const QString &hex, double alpha = 1.0);
inline QColor hexColor(const Json &v, double alpha = 1.0) { return hexColor(pj::toQString(v, "#000000"), alpha); }

// File-name helpers
QString baseName(const QString &path);                  // "C:/a/b.mp4" -> "b.mp4"
QString stripExtension(const QString &name);            // "b.mp4" -> "b"
bool isVideoPath(const QString &path);
bool isMediaPath(const QString &path);
