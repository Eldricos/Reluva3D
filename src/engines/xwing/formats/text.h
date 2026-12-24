// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace reluva::xwing {

/** A `.TXT` or `.LST`: the game's text and lists (docs/engines/xwing/games/xwa/formats/text.md). */
struct TextFile {
    /** One line: a string with its name (`!NAME!text`), or, its name empty, what a list holds. */
    struct Line {
        std::string name;
        std::string text;
    };
    /** In the file's order, comments (`//`) and empty lines left out. */
    std::vector<Line> lines;

    /** The string called `name`, or nullptr. */
    const std::string *find(const std::string &name) const;
};

/** Reads a text or a list; an error if a name isn't closed. */
Error parseText(const std::vector<uint8_t> &data, TextFile &out);

/** A movie's subtitle, from its `.SUB`. */
struct Subtitle {
    /** Where it goes on a 640x480 screen; below 0, centred that way. */
    int x = 0;
    int y = 0;
    Color colour;
    /** The frames it starts to fade in and out at. */
    int first = 0;
    int last = 0;
    /** The font's size: 10, 12, 15 or 20. */
    int size = 0;
    std::string text;
};

/** Reads a `.SUB`'s subtitles; an error if one isn't whole. */
Error parseSubtitles(const std::vector<uint8_t> &data, std::vector<Subtitle> &out);

} // namespace reluva::xwing
