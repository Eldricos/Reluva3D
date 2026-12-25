// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/carmen/formats/animation.h"
#include "engines/carmen/formats/font.h"
#include "engines/carmen/formats/picture.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>

namespace reluva::carmen {

/** A text that's in the program; each is added with the part of the game that shows it. */
enum class Text {
    kAbout,        ///< The game's title and version, a line each, lines ended by '\r'.
    kCopyright,    ///< Along the title screen's foot, after a (c) that's drawn apart.
    kWhere,        ///< Over the building.
    kLeave,        ///< Asks whether to leave the building.
    kYes,          ///< A question's two buttons.
    kNo,           ///< @copydoc kYes
    kPressAnyKey,  ///< In a box of its own.
    kMouseMode,    ///< Says what the pointer is moved by now.
    kKeyboardMode, ///< @copydoc kMouseMode
    kSoundOn,      ///< Says whether there's sound from now on.
    kSoundOff,     ///< @copydoc kSoundOn
};

/** The mouse pointer: 16 rows of 16 pixels, a bit each, the leftmost the highest. */
struct Pointer {
    static constexpr int kSize = 16;
    int hotX = 0; // the point in it that points
    int hotY = 0;
    std::array<uint16_t, kSize> around{}; // 0 where it's drawn, in black
    std::array<uint16_t, kSize> inside{}; // 1 where it's drawn in colour, over that
};

/** Colours that go round and round. */
using Glow = std::array<Color, 26>;

/** Where a release's program holds what the game needs of it: offsets in its data segment, but for the segments. */
struct ProgramLayout {
    uint16_t dataSegment = 0;
    uint16_t pointerSegment = 0; // which starts with the mouse pointer
    uint16_t font = 0;
    uint16_t palette = 0;
    uint16_t titleGlow = 0;
    uint16_t titleAnimation = 0;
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
    const Pointer &pointer() const { return _pointer; }
    /** The colours that run through the title's letters. */
    const Glow &titleGlow() const { return _titleGlow; }
    /** The title's letters growing. */
    const Animation &titleAnimation() const { return _titleAnimation; }
    /** The text's bytes, or none if the release's layout doesn't have it. */
    const std::string &text(Text id) const;

private:
    Font _font;
    Colors _colors{};
    Pointer _pointer;
    Glow _titleGlow{};
    Animation _titleAnimation;
    std::map<Text, std::string> _texts;
};

} // namespace reluva::carmen
