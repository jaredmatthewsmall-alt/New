// Slide themes: the text box and style of a slide, plus extra objects (shapes, text, images).
// Box position/size are percentages of the output; sizes, padding and blur are in 1080p units.
#pragma once

#include "Common.h"

#include <vector>

namespace Themes {

const Json &defaultTheme();
// Presets offered in the Shape & Text editor: id -> partial theme (with "label")
const std::vector<std::pair<std::string, Json>> &presets();

// A complete theme: defaults merged with t
Json normTheme(const Json &t);
// A complete extra object (text, shape or image) with its own box and text style
Json normObject(const Json &o);
// Older versions kept style as flat settings; turn those into a theme
Json fromLegacy(const Json &settings);

// The starter theme library: Pillar Navy, Black, White, Lyric Styles
Json starterThemes();
// Sample text shown on theme previews, by layout kind (title, point, scripture, quote, text, lyrics)
Json sampleFor(const std::string &kind);

// Resolutions offered for audience screens: id -> label
const std::vector<std::pair<QString, QString>> &resolutions();

// Text fill modes that filter what's behind the box: mode -> {mask, filter}
bool isFxMode(const QString &fillMode, QString *mask = nullptr, QString *filter = nullptr);

}  // namespace Themes
