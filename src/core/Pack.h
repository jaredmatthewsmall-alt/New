// Sharing with other Pillar users: a .pillarpack file holds songs, presentations and themes, plus
// what they need to look the same on another computer: the themes (layouts) they use, the pictures
// and videos they name (theme backgrounds, slide backgrounds, media slides, image fills) and fonts
// that were added to Pillar or installed for this user only. It's a zip file with pillar.json inside,
// and media/ and fonts/ folders.
#pragma once

#include "Common.h"

#include <QStringList>
#include <functional>

namespace Pack {

struct Selection {
    QStringList songs, presentations, themes;   // ids
    bool empty() const { return songs.isEmpty() && presentations.isEmpty() && themes.isEmpty(); }
};

struct WriteResult {
    bool ok = false;
    QString error;
    int songs = 0, presentations = 0, themes = 0, media = 0, fonts = 0;
    QStringList missing;   // media files named but not found (left out)
};

// fontFile(family) -> a font file that may travel with the pack, or ""
WriteResult write(const QString &file, const Json &store, const Selection &sel, const std::function<QString(const QString &)> &fontFile);

// Every file path named in a song, presentation or theme (absolute paths, "@media" lines)
QStringList mediaPaths(const Json &j);
// Every font family named ("font": "…") in a song, presentation or theme
QStringList fontFamilies(const Json &j);

struct ReadResult {
    bool ok = false;
    QString error;
    Json manifest;         // songs, presentations, libraries, themes, with paths pointing at the unpacked files
    QStringList fonts;     // unpacked font files
};
// Unpack into dir (a folder kept for the media, e.g. <data>/imported/<name>)
ReadResult read(const QString &file, const QString &dir);
bool isPack(const QString &file);

enum class Clash { KeepBoth, Replace, Skip };

struct MergeResult {
    int songs = 0, presentations = 0, themes = 0, replaced = 0, skipped = 0;
    QStringList songIds, presIds, themeIds;   // in the library, after merging
};
// Put the chosen parts of a pack into the library (store data). Something already there (same id,
// or a song/presentation with the same title, a theme with the same name) is kept alongside,
// replaced or left as it is.
MergeResult merge(Json &store, const Json &manifest, const Selection &sel, Clash clash);

}  // namespace Pack
