// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/hasbroclassic/formats/pictures.h"
#include "image/image.h"

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::hasbroclassic {

/** What a .fnt file says: docs/engines/hasbroclassic/games/classiccard/formats/fnt.md. */
struct FontMap {
    std::string pictures;           // the .spr file its letters are in
    std::array<int, 256> letters{}; // each character's picture in it; -1 for none
};
Error readFontMap(std::string_view text, FontMap &out);

/** A font ready to draw with. */
class Font {
public:
    /** Unpacks the letters `map` names from `file`. */
    Error open(const FontMap &map, const PictureFile &file, const Palette &palette);
    /** How wide `text`, a byte to a character, is drawn, and how tall its letters are. */
    ///@{
    int measure(std::string_view text) const;
    int height() const { return _height; }
    ///@}
    /** Draws `text` with its top left at (x, y), in its own colours or, if given, all in `color`. */
    void draw(Surface &surface, int x, int y, std::string_view text, std::optional<Color> color = {}) const;

private:
    std::array<int, 256> _letters{}; // into _pictures; -1 for none
    std::vector<image::Image> _pictures;
    int _height = 0;
};

} // namespace reluva::hasbroclassic
