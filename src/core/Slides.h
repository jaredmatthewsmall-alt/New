// Turning songs, presentations, text items, Bible passages and media into slides.
#pragma once

#include "Common.h"

#include <functional>
#include <memory>
#include <vector>

struct Bible;

struct SlidePart {
    int n = 0;          // verse number
    QString text;
};

struct Slide {
    QString label, text, notes;
    QString tag;                // slide label (Repeat, Key change, …) shown on the thumbnail beside the group
    int src = -1;               // index of the slide in its song's/presentation's own text (before the arrangement)
    QString reference;          // scripture reference or copyright line shown with the slide
    bool ownRef = false;        // reference written into the slide (@ref), kept when editing
    QString liveLabel;          // what the live label says (Bible slides)
    QString lang;
    std::vector<SlidePart> parts;   // Bible verses (for verse numbers)
    bool showNumbers = false;
    int v1 = 0, v2 = 0;         // Bible: first and last verse on the slide
    Json media;                 // null, or { id, path, type, name, mode, loop, props, inSlide }
    Json boxes;                 // text boxes laid on this slide (Advanced Edit ▸ Objects), like a theme's text objects
    bool canvas = false;        // the slide has its own objects (Edit): drawn even with no words on it

    bool hasMedia() const { return media.is_object() && pj::truthy(pj::at(media, "path")); }
    // The payload the renderer and stage display read (text, parts, reference, …)
    Json renderPayload(int idx) const;
};

using BibleLookup = std::function<std::shared_ptr<Bible>(const QString &id)>;

namespace Slides {

// A picture or video placed on a presentation slide. With words on the slide it plays behind them.
Json mediaForPath(const QString &path, bool behindText);

// Song lyrics / presentation text -> slides. A blank line starts a new slide; [Label] names a group;
// "@media <path>" adds a picture/video; "@ref <text>" a scripture reference; "// note" a stage note;
// "@blank" is an empty slide; "@label <text>" a slide label (Repeat, Key change, …).
std::vector<Slide> parse(const QString &text);
// An empty slide (no words, media, label or notes): what a new song or presentation starts with
bool isBlank(const Slide &s);
// The reverse: slides -> text (for slide editing)
QString toText(const std::vector<Slide> &slides);

// A song's slides in its arrangement, with the CCLI/copyright line (Settings ▸ Song copyright)
std::vector<Slide> forSong(const Json &song);
// Verses of a chapter: verses per slide, verse numbers, split long verses (from settings)
std::vector<Slide> forBible(const Bible &bible, int book, int chapter, int start, int end, bool oneSlide);
// Any playlist/library item
std::vector<Slide> forItem(const Json &item, const BibleLookup &bibles);

// Spread long text over several slides, breaking at a full stop (or comma) near each even split point
QStringList splitEvenly(const QString &text, int max);

// Arrangement token -> group key ("V1" -> "verse1", "C" -> "chorus")
QString arrKey(const QString &t);
// Labels of the groups in a song's lyrics, in order
QStringList groupLabels(const QString &lyrics);
// Caption colour of a group label: the colour chosen for that name (settings "groupColors"), else
// Verse blue, Chorus red, …; invalid if none
QColor groupColor(const QString &label);

// ChordPro or plain text -> { title, author, copyright, ccli, lyrics }
Json parseChordPro(const QString &text, const QString &fileName);

}  // namespace Slides
