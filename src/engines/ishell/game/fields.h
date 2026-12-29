// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// How a field's text is set (docs/engines/ishell/games/crystalkey/systems/drawing.md):
// its face and size, and its lines as it wraps them, for drawing it and
// for measuring a translation against its box.

#include "graphics/standard_fonts.h"

#include <string>
#include <string_view>
#include <vector>

namespace reluva::ttf {
class Font;
}

namespace reluva::ishell {

struct Object;

/** The face a field's letters are drawn in: Windows gives Arial for Helvetica, and Times New Roman where none is named. */
ttf::StandardFont fieldTypeface(const Object &field);

/** A field's lines, as its FontSize and face make them. */
struct FieldSize {
    float size = 0; ///< the font's, as ttf::Font draws it
    int above = 0;  ///< pixels above the letters' line
    int lineHeight = 0;
};

/** The size `font` is drawn at in `field`. */
FieldSize fieldSize(const Object &field, ttf::Font &font);

/**
 * `utf8` as a field `width` pixels wide shows it: cut at each line end,
 * and before a word that would pass the edge (the spaces after a word may
 * pass it). Always one line at least.
 */
std::vector<std::string> fieldLines(ttf::Font &font, float size, int width, std::string_view utf8);

} // namespace reluva::ishell
