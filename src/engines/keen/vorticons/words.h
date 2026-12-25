// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Where the words of an episode are among its program's data: Reluva has none
// of them. See docs/engines/keen/formats/vorticons-program.md.

#include <array>
#include <cstdint>

namespace reluva::keen::vorticons {

/** The words that all three episodes have. Lines that follow one another are given by their first. */
struct Words {
    uint16_t quit;
    uint16_t quitTo;
    uint16_t sound;
    uint16_t cheating;
    uint16_t godOn;
    uint16_t godOff;
    uint16_t pressEnter; ///< 0 in episode 3, where no statue speaks.
    uint16_t oops;
    uint16_t keyLetters; ///< A letter for each key, by its scan code; then what's in KeyWords.
    uint16_t firstNames;
    uint16_t places; ///< "first" and so on, 7 bytes apart.
    uint16_t yourScore;
    uint16_t congratulations;
    uint16_t youGot;
    uint16_t enterName;
    uint16_t livesLeft;
    uint16_t menu;
    uint16_t useThe;
    uint16_t useKeys;
    uint16_t about; ///< 11 lines, 40 bytes apart.
    uint16_t saveOnMap;
    uint16_t whichSave;
    uint16_t overwrite;
    uint16_t saved;
    uint16_t continueWhich;
    uint16_t noSuchSave;
    uint16_t strangeSave;
    uint16_t readingKeys;
};

/** The keyboard window's words, which are as far after Words::keyLetters in each episode. */
namespace key_words {
constexpr uint16_t kFunctionKey = 0x1f1;
constexpr uint16_t kKeyboard = 0x23a;
constexpr uint16_t kPressNewKey = 0x301;
constexpr uint16_t kNoNewKey = 0x316;
constexpr uint16_t kNoKeyName = 0x32a;

/** A key that has a name instead of a letter, by its scan code. */
struct KeyName {
    uint8_t scanCode;
    uint16_t at;
};
constexpr std::array<KeyName, 21> kKeyNames = {
    {{0x01, 0x1cb}, {0x0e, 0x1cf}, {0x0f, 0x1d4}, {0x1d, 0x1d8}, {0x2a, 0x1dd}, {0x39, 0x1e4}, {0x3a, 0x1ea},
     {0x57, 0x1f3}, {0x59, 0x1f7}, {0x46, 0x1fb}, {0x1c, 0x202}, {0x36, 0x208}, {0x37, 0x20f}, {0x38, 0x215},
     {0x47, 0x219}, {0x49, 0x21e}, {0x4f, 0x223}, {0x51, 0x227}, {0x52, 0x22c}, {0x53, 0x230}, {0x45, 0x234}}};
} // namespace key_words

} // namespace reluva::keen::vorticons
