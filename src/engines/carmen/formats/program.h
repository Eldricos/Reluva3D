// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/carmen/formats/font.h"
#include "engines/carmen/formats/picture.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>

namespace reluva::carmen {

/** A text that's in the program; each is added with the part of the game that shows it. */
enum class Text {
    kAbout, ///< The game's title and version, a line each, lines ended by '\r'.
};

/** Where a release's program holds what the game needs of it: offsets in its data segment. */
struct ProgramLayout {
    uint16_t dataSegment = 0;
    uint16_t font = 0;
    uint16_t palette = 0;
    std::map<Text, uint16_t> texts;
};

/**
 * The parts of the game's data that are in its program, CARMEN.EXE, read
 * from the player's own copy (docs/engines/carmen/formats/program.md).
 */
class Program {
public:
    /** Reads them from the program's file, packed as it comes. */
    Error open(const std::filesystem::path &file, const ProgramLayout &layout);

    const Font &font() const { return _font; }
    /** The program's own colours, for the pictures that come with none. */
    const Colors &colors() const { return _colors; }
    /** The text's bytes, or none if the release's layout doesn't have it. */
    const std::string &text(Text id) const;

private:
    Font _font;
    Colors _colors{};
    std::map<Text, std::string> _texts;
};

} // namespace reluva::carmen
