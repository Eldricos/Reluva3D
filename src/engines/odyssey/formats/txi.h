// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::odyssey {

/**
 * A texture's settings (TXI), a TXI file's or the text after a TPC's
 * pixels, as docs/engines/odyssey/games/kotor/formats/txi.md describes:
 * a line to a keyword and its values. Read as the files show it; what the
 * program does with each keyword isn't traced.
 */
class TXI {
public:
    /** One keyword's line, and the lines of numbers that follow it. */
    struct Line {
        std::string keyword;             // in lower case
        std::vector<std::string> values; // as written
        std::vector<std::vector<float>> numbers;
    };

    /** A font's character: its box, as fractions of the texture, y 1 at the top. */
    struct Glyph {
        float left = 0;
        float top = 0;
        float right = 0;
        float bottom = 0;
    };

    /**
     * Reads the text. Never fails: a line that isn't a keyword is passed
     * over, and a block's lines of numbers end at the first that isn't one.
     */
    explicit TXI(std::string_view text = {});

    /** Every keyword's line, in the text's order. */
    const std::vector<Line> &lines() const { return _lines; }

    /**
     * A keyword's line, the last if it comes twice, or nullptr. Which of
     * two the program takes isn't traced.
     */
    const Line *find(std::string_view keyword) const;
    /** A keyword's first value as a number, or `otherwise` without one. */
    float number(std::string_view keyword, float otherwise = 0) const;
    /** A keyword's first value as written, or "". */
    std::string value(std::string_view keyword) const;

    /** Whether it says `cube 1`: a cube map's six faces. */
    bool cube() const { return number("cube") == 1; }
    /** The frames of an animated sheet, `numx` across and `numy` down; 1 by 1 unless `proceduretype cycle`. */
    std::array<int, 2> frames() const;
    /** A font's characters, from its `upperleftcoords` and `lowerrightcoords`; empty if not a font. */
    std::vector<Glyph> glyphs() const;

private:
    std::vector<Line> _lines;
};

} // namespace reluva::odyssey
