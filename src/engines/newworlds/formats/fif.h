// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "graphics/bitmap_letters.h"
#include "engines/newworlds/render/model_textures.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::newworlds {

// One of the game's fonts: a .fif (chunk tag 0x26, the glyph table) and the
// .fbp image of the same name next to it (tag 0x16, a texture). See
// docs/engines/newworlds/formats/fif.md.
struct GameFont {
    struct Glyph {
        // in the image; height 0: none
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
    };
    std::string name;    // "fnt/final12"
    std::string archive; // the file it came from, e.g. "glblgui.cat"
    uint32_t first = 0;  // the code of glyphs[0] (32); codes are Latin-1
    int size = 0;        // lineHeight - 2 in every font seen; use unknown
    int lineHeight = 0;
    std::vector<Glyph> glyphs;
    // The image's brightness, used as each pixel's coverage (the glyphs are
    // white, edges grey, on black).
    int imageWidth = 0;
    int imageHeight = 0;
    std::vector<uint8_t> coverage;

    // Letters a translation needs that the font lacks (addLetters), by
    // code point, in rows of the image below its own.
    std::map<uint32_t, Glyph> added;

    // The glyph a code point is drawn with: its own, else one added, else
    // (for a code beyond Latin-1) its plain form, else '?'; nullptr if the
    // font has none.
    const Glyph *glyph(uint32_t codePoint) const;
    // Its own glyphs by code point, for letters built of them (BitmapLetters);
    // their pixels the image's coverage, clear its cells' commonest value.
    std::shared_ptr<const BitmapLetters> letters() const;
    // Adds `letters` it hasn't a glyph of its own or added for, each as
    // wide as it is drawn: in rows of their own below the image, a pixel
    // apart, the image as wide as it was.
    void addLetters(const std::map<uint32_t, BitmapGlyph> &letters);
    int textWidth(std::string_view utf8) const;
    // Blends UTF-8 text in the colour into an RGBA32 surface with its
    // top-left corner at (x, y); returns the x after the last character.
    int drawText(Surface &surface, int x, int y, std::string_view utf8, Color color, int scale = 1) const;
};

// Word-wraps UTF-8 text at its spaces into lines at most `width` pixels
// wide in `font`, as the HUD draws its words; a word wider than that has
// a line of its own. Without a font, nothing is too wide.
std::vector<std::string> wrapText(const GameFont *font, std::string_view text, int width);

// Reads a .fif glyph table.
Error parseFif(const std::vector<uint8_t> &data, GameFont &out);
// Adds the image from a .fbp.
Error setFontImage(const std::vector<uint8_t> &fbp, GameFont &font);

// Every font in the archives, once per name (fedgui.cat stores fe5pt four
// times). Fonts that don't read are left out.
std::vector<GameFont> loadGameFonts(const Archives &archives);
// What loadGameFonts does to each font it reads: a translation's letters
// added (addPackLetters). Set once, before play; none by default.
void setFontLettering(std::function<void(GameFont &)> lettering);

} // namespace reluva::newworlds
