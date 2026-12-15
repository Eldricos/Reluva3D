// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "image/bmp.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::sparkal {

/** Where a character is in its font's bitmap: right and bottom one past its last pixel. */
struct FontGlyph {
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;
    int width() const { return right - left; }
    int height() const { return bottom - top; }
};

/**
 * One of the game's bitmap fonts: a `.DEF` file, read as an INI file is,
 * naming a Windows bitmap of its characters and the rectangle of each
 * (docs/engines/sparkal/games/streets/formats/fonts.md).
 */
class BitmapFont {
public:
    /** Reads a `.DEF` file and the bitmap it names, from the same folder in any case. */
    Error open(const std::filesystem::path &def);
    /** Reads a `.DEF` file's text, without its bitmap. */
    Error read(std::string_view text);
    /** Takes the font's bitmap, checking every character is inside it. */
    Error setBitmap(image::Bitmap bitmap);

    /** Its name in `[Header]`, as SansMediumBlack3. */
    const std::string &name() const { return _name; }
    /** `Pitch` in `[Header]`: 1 in the sans fonts, 0 in the digits'. */
    int pitch() const { return _pitch; }
    /** `Height` in `[Detail 1]`: how far apart its lines are. */
    int height() const { return _height; }
    /** The code of its first character, in Windows's Western code page. */
    int first() const { return _first; }
    /** `FontImageFileName`, as it's written. */
    const std::string &bitmapName() const { return _bitmapName; }
    /** Each character's rectangle, from first(). */
    const std::vector<FontGlyph> &glyphs() const { return _glyphs; }
    /** Its bitmap, once open() or setBitmap() has it; empty before. */
    const image::Bitmap &bitmap() const { return _bitmap; }

    /** The character `c`'s rectangle, or null if the font hasn't it. */
    const FontGlyph *glyph(unsigned char c) const;
    /** How wide `text` is drawn, each character after the last, those it hasn't left out. */
    int width(std::string_view text) const;

private:
    std::string _name;
    int _pitch = 0;
    int _height = 0;
    int _first = 0;
    std::string _bitmapName;
    std::vector<FontGlyph> _glyphs;
    image::Bitmap _bitmap;
};

} // namespace reluva::sparkal
