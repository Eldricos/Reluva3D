// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/director/formats/field.h"
#include "engines/director/formats/score.h"
#include "graphics/truetype.h"

#include <map>
#include <string>

namespace reluva::director {

/** Draws fields' text, with the fonts Reluva has for Windows' own. */
class TextPainter {
public:
    /** The names of the movie's fonts, by their numbers. */
    void setFonts(std::map<int, std::string> names) { _names = std::move(names); }

    /** How high the text's lines are together at a width. */
    int height(const Field &field, int width);
    /**
     * Draws the text from the top left of `at`, in lines no wider than it is.
     * @return What of it can't be drawn as it was; empty when nothing.
     */
    std::string draw(const Field &field, const LoopArea &at, Surface &out);

private:
    ttf::Font &font(const TextStyle &style);

    std::map<int, std::string> _names;
    ttf::Font _regular;
    ttf::Font _bold;
};

} // namespace reluva::director
