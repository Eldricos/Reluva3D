// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/paganitzu/formats/messages.h"
#include "engines/paganitzu/formats/pictures.h"
#include "graphics/draw.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace reluva::paganitzu {

/**
 * A straight line, both ends drawn, with the pixels BASIC's has: it goes
 * from left to right, and is in the next row (or column, when it's steep)
 * from a quarter of the way there. Only what's on the surface is drawn.
 */
void drawLine(Surface &out, Point from, Point to, uint8_t color);

/**
 * Draws what BASIC's DRAW statement would on a CLUT8 surface, as the game
 * does its letters and frames
 * (docs/engines/paganitzu/formats/font.md). Knows the moves and the colour,
 * all the game uses: not turning or scaling.
 * @param pen Where it starts, and then where it ends.
 */
Error drawString(Surface &out, std::string_view commands, Point &pen, uint8_t &color);

/** The game's letters: a string for DRAW each, which leaves the pen where the next begins. */
class Font {
public:
    /** Fails unless the file has every string, each of which draws. */
    Error read(std::span<const uint8_t> file);
    /** The string for a character of the game's text; empty for one the game has none for. */
    const std::string &glyph(char character) const;
    /** The string for a letter's or digit's outline, as the file has it; empty for anything else. */
    const std::string &outlineGlyph(char character) const;
    /** Writes the text, with its first letter's lower left corner at `pen`; leaves `pen` after it. */
    void write(Surface &out, std::string_view text, Point &pen, uint8_t color) const;
    /** Draws only the pixels round where write() would have the text. */
    void outline(Surface &out, std::string_view text, Point pen, uint8_t color) const;

private:
    static constexpr size_t kLetters = 26;
    static constexpr size_t kGlyphs = kLetters + 10;
    std::array<std::string, kGlyphs * 2> _strings;
};

/** The lines where the game writes them, on an empty screen of 320x200. */
Surface drawMessage(const Font &font, std::span<const MessageLine> lines, Display display);

} // namespace reluva::paganitzu
