// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Where episode 1's own words are among its program's data: Reluva has none
// of them. See docs/engines/keen/formats/vorticons-program.md.

#include <array>
#include <cstdint>

namespace reluva::keen::vorticons::words {

// Lines that follow one another are given by their first.
constexpr uint16_t kQuit = 0x1d5b;
constexpr uint16_t kQuitTo = 0x1d68;
constexpr uint16_t kSound = 0x1d91;
constexpr uint16_t kCheating = 0x1d9e;
constexpr uint16_t kGodOn = 0x1ea6;
constexpr uint16_t kGodOff = 0x1eb7;
constexpr uint16_t kPressEnter = 0x240f;
constexpr uint16_t kOops = 0x2444;
constexpr uint16_t kKeyLetters = 0x244e; ///< A letter for each key, by its scan code.
constexpr uint16_t kFunctionKey = 0x263f;
constexpr uint16_t kKeyboard = 0x2688;
constexpr uint16_t kPressNewKey = 0x274f;
constexpr uint16_t kNoNewKey = 0x2764;
constexpr uint16_t kNoKeyName = 0x2778;
constexpr uint16_t kFirstNames = 0x28ef;
constexpr uint16_t kPlaces = 0x2ac3; ///< "first" and so on, 7 bytes apart.
constexpr uint16_t kReturns = 0x2bd4;
constexpr uint16_t kHome = 0x2c6d;
constexpr uint16_t kParentsLook = 0x2cab;
constexpr uint16_t kParentsFind = 0x2ce0;
constexpr uint16_t kParentsShout = 0x2cf7;
constexpr uint16_t kKeep = 0x2d30;
constexpr uint16_t kTalkLater = 0x2d4c;
constexpr uint16_t kGoodnight = 0x2d92;
constexpr uint16_t kGoodnightToo = 0x2da6;
constexpr uint16_t kNoSleep = 0x2db7;
constexpr uint16_t kToBeContinued = 0x2e22;
constexpr uint16_t kYourScore = 0x2e36;
constexpr uint16_t kCongratulations = 0x2e46;
constexpr uint16_t kYouGot = 0x2e5f;
constexpr uint16_t kEnterName = 0x2e6d;
constexpr uint16_t kLivesLeft = 0x2e88;
constexpr uint16_t kMenu = 0x2e96;
constexpr uint16_t kUseThe = 0x2f11;
constexpr uint16_t kUseKeys = 0x2f1a;
constexpr uint16_t kAbout = 0x2f30; ///< 11 lines, 40 bytes apart.
constexpr uint16_t kSaveOnMap = 0x3130;
constexpr uint16_t kWhichSave = 0x3170;
constexpr uint16_t kOverwrite = 0x31ab;
constexpr uint16_t kSaved = 0x31df;
constexpr uint16_t kContinueWhich = 0x3230;
constexpr uint16_t kNoSuchSave = 0x325b;
constexpr uint16_t kStrangeSave = 0x3282;
constexpr uint16_t kReadingKeys = 0x32b5;
constexpr uint16_t kOrdering = 0x32dc;
constexpr uint16_t kMissingParts = 0x354b;
constexpr uint16_t kGetThem = 0x3572;
constexpr uint16_t kKey = 0x3590;

/** A key that has a name instead of a letter, by its scan code. */
struct KeyName {
    uint8_t scanCode;
    uint16_t at;
};
constexpr std::array<KeyName, 21> kKeyNames = {
    {{0x01, 0x2619}, {0x0e, 0x261d}, {0x0f, 0x2622}, {0x1d, 0x2626}, {0x2a, 0x262b}, {0x39, 0x2632}, {0x3a, 0x2638},
     {0x57, 0x2641}, {0x59, 0x2645}, {0x46, 0x2649}, {0x1c, 0x2650}, {0x36, 0x2656}, {0x37, 0x265d}, {0x38, 0x2663},
     {0x47, 0x2667}, {0x49, 0x266c}, {0x4f, 0x2671}, {0x51, 0x2675}, {0x52, 0x267a}, {0x53, 0x267e}, {0x45, 0x2682}}};

/** A piece of the status window: at a column, or, below 0, that many after the piece before it. */
struct StatusPart {
    uint16_t at;
    int column;
};
constexpr std::array<StatusPart, 18> kStatus = {{{0x1e02, 0},
                                                 {0x1e20, 12},
                                                 {0x1e23, 0},
                                                 {0x1e41, 14},
                                                 {0x1e44, 14},
                                                 {0x1e47, 14},
                                                 {0x1e4a, 0},
                                                 {0x1e68, 8},
                                                 {0x1e6a, -6},
                                                 {0x1e6d, 8},
                                                 {0x1e6f, -6},
                                                 {0x1e72, 8},
                                                 {0x1e74, -6},
                                                 {0x1e77, 0},
                                                 {0x1e81, -6},
                                                 {0x1e84, 8},
                                                 {0x1e86, -6},
                                                 {0x1e89, 0}}};

/** What a level's statue says: lines one after another. */
struct Message {
    int level;
    uint16_t at;
    int lines;
};
constexpr std::array<Message, 7> kMessages = {{{2, 0x2030, 7},
                                               {6, 0x20ca, 7},
                                               {9, 0x2164, 7},
                                               {10, 0x21fe, 7},
                                               {11, 0x2298, 4},
                                               {12, 0x22f0, 7},
                                               {15, 0x238b, 7}}};

} // namespace reluva::keen::vorticons::words
