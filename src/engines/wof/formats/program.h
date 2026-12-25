// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the engine takes from the game's program, MENU.EXE: its text, the
// wheel's values, the hostess's sizes, the tunes
// (docs/engines/wof/formats/menu-exe.md).

#include "audio/pc_speaker.h"
#include "common/types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace reluva::wof {

constexpr int kRounds = 3;
constexpr int kWedges = 24;
constexpr int kBoardRows = 4;
constexpr int kBoardColumns = 13;
constexpr int kCategories = 10;

/** The timer's counts in one of the game's ticks, 64 to a second. */
constexpr uint32_t kTickCounts = 18643;

/** A wedge that isn't a sum of money. */
enum SpecialWedge { kBankrupt = 1, kLoseATurn = 2, kFreeSpin = 3 };

/** The tunes and effects, in the order they're in the program. */
enum class TuneId : size_t {
    kTick,
    kDing,
    kTurnLost,
    kSolved,
    kUnused, // never played by the game
    kTitle,
};
constexpr size_t kTuneCount = 6;

/** A tune, ready for the speaker. */
struct Tune {
    std::vector<audio::PCSpeaker::Note> notes;
    bool repeat = false;
};

/** One of the hostess's pictures in GIRL.DAT. */
struct HostessShape {
    int width = 0; // in pixels
    int height = 0;
    size_t offset = 0; // counting the pictures alone, not their masks
};

/** The program's tables. Its words are as it draws them, with the spaces that place them. */
struct Program {
    std::array<uint8_t, kBoardRows> rowKeys = {}; // what each row of a puzzle is XORed with
    std::array<std::string, kCategories> categories;
    std::array<std::string, 14> computerNames;
    std::array<std::string, kBoardRows> titleBoard;
    std::array<HostessShape, 20> hostess;
    /** Each round's wedges: a sum in dollars, or a SpecialWedge. */
    std::array<std::array<int, kWedges>, kRounds> wheels = {};
    /** The letters in the order the computer's players try them. */
    ///@{
    std::string vowels;
    std::string consonants;
    ///@}
    std::array<Tune, kTuneCount> tunes;
    std::vector<uint8_t> data; // its data segment, as the program starts

    /** The tune of that name. */
    const Tune &tune(TuneId id) const { return tunes[size_t(id)]; }
    /** The text at an offset in `data`, up to its 0; empty outside it. */
    std::string text(size_t offset) const;
    /** The same with `values` where it has a %c, %d, %ld or %s, in order. */
    std::string text(size_t offset, std::initializer_list<std::string> values) const;
    /** Every text of the game's in `data`, with its offset. */
    std::vector<std::pair<size_t, std::string>> texts() const;
};

/**
 * Reads the 1987 release's program, packed as it is or not.
 * @return An error if it's damaged, or another release's, whose tables are
 *         elsewhere.
 */
Error readProgram(std::span<const uint8_t> file, Program &out);

} // namespace reluva::wof
