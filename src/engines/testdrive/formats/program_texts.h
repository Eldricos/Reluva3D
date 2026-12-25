// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the program says on its screens: docs/engines/testdrive/formats/tdega-exe.md.

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::testdrive {

/** A line in the middle of the screen. */
struct CentredLine {
    int y = 0;
    std::string text;
};

/** The program's words, by what they're for. withNumbers fills in those that have a number in them. */
struct ProgramTexts {
    static constexpr size_t kPaces = 5;
    static constexpr size_t kRemarks = 3;

    CentredLine leave; ///< The question before the game's left.
    CentredLine sameCar;
    CentredLine newCar;
    CentredLine joystickKeys; ///< Under the title.
    std::array<CentredLine, 2> qualified;
    std::string enterName;
    CentredLine bestScores;
    std::string yourScore;
    std::vector<CentredLine> creditHeadings;
    std::vector<CentredLine> credits;
    std::string toGasStation; ///< What's said at the end of every stage but the last.
    std::string toDealership; ///< And of that.

    /** What's said of an average speed, in one line or two, from the fastest to one that ends the game. */
    std::array<std::array<std::array<std::string, 2>, kRemarks>, kPaces> remarks;
    std::string average;
    std::string minutes; ///< The time that took: its minutes and seconds.
    std::string oneMinute;
    std::string seconds;
    std::string worth;
    std::string points;
    std::array<std::string, kRemarks> warnings;
    std::string pressKey;
};

/** Finds them in the program's `image`, whose data segment is `data`; false if one of them isn't there. */
bool findTexts(std::span<const uint8_t> image, std::span<const uint8_t> data, ProgramTexts &out);

/** A text with its numbers in place: C's "%d", with a width, zeros before it and "l" or without. */
std::string withNumbers(std::string_view text, std::initializer_list<int> numbers);

} // namespace reluva::testdrive
