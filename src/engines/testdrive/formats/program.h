// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the game keeps in its program (TDEGA.EXE) rather than in files: the
// roads, the letters, the colours, the notes and the random numbers. See
// docs/engines/testdrive/formats/tdega-exe.md.

#include "common/types.h"
#include "graphics/draw.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::testdrive {

/** One of the kinds of stretch the roads are made of. */
struct RoadKind {
    int special = 0; ///< -1 for most; not worked out.
    int curve = 0;   ///< Below 0 one way, above it the other.
    int slope = 0;
    int object = 0; ///< What stands, lies or drives there, or 0.
};

/** What grows, lies or runs along the cliff beside a stretch. */
struct CliffMark {
    static constexpr int kKinds = 6;
    int kind = 0; ///< Below kKinds, or there's nothing.
    int up = 0;   ///< How far up the cliff it is, in halves of what's a size there.
};

/** A line between two points on the screen. */
struct Line {
    Point from;
    Point to;
};

/** The program's tables. */
struct Program {
    static constexpr size_t kStages = 5;
    static constexpr size_t kRoadKinds = 110;
    static constexpr size_t kCracks = 7;

    /** Each stage's road: the kind of each stretch in turn, all below kRoadKinds. */
    std::array<std::vector<uint8_t>, kStages> roads;
    std::array<RoadKind, kRoadKinds> roadKinds;
    /** The letters by ASCII, a byte for each of their eight rows, leftmost pixel highest. Blank where there's none. */
    std::array<std::array<uint8_t, 8>, 128> letters{};
    /** What each of the 16 colours is on an EGA screen (egaColor). */
    std::array<uint8_t, 16> palette{};
    /** The timer chip's divisor for each note, up by semitones from 1; 0 is silence. */
    std::vector<uint16_t> noteDivisors;
    /** The driving's random numbers, as they are before any is used (Driving::nextRandom). */
    std::array<uint8_t, 256> randoms{};
    /** The marks on the cliff, over and over: one for each stretch. */
    std::array<CliffMark, 16> cliffMarks;
    /** How the windscreen breaks: the cracks that come at each moment. */
    std::array<std::vector<Line>, kCracks> cracks;
    std::string toGasStation; ///< What's said at the end of every stage but the last.
    std::string toDealership; ///< And of that.
};

/**
 * Reads the tables, found by what's in them and not by where they are, so
 * that a release whose program differs elsewhere reads too.
 * @return An error if it isn't the program, or one of them isn't found whole.
 */
Error readProgram(std::span<const uint8_t> file, Program &out);

/** A colour as the EGA sends it to a screen of 200 lines: red, green and blue, and 16 for brighter. */
Color egaColor(uint8_t bits);

} // namespace reluva::testdrive
