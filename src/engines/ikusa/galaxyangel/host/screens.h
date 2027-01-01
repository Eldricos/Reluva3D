// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"

#include <cstdint>
#include <vector>

// What Galaxy Angel's program shows, read from its memory
// (docs/engines/ikusa/games/galaxyangel/systems/running.md#what-it-keeps-in-its-memory).

namespace reluva::ikusa::galaxyangel {

/** The screens by the numbers they're made by (0x405bd0). */
enum ScreenKind : uint32_t {
    kStory = 1,
    kBattle = 2,
    kResults = 3,
    kQuestion = 4,
    kMap = 5,
    kBetweenParts = 6,
    kChapterTitle = 7,
    kTitle = 8,
    kMovie = 9,
    kReport = 10,
    kStoryBegun = 11,
    kSavedGames = 12,
    kSaving = 13,
    kSettings = 14,
    kAlbum = 15,
    kMenu = 16,
    kGameOver = 17,
};

/** The screen on top: the one that gets the player's input. */
struct ShownScreen {
    uint32_t kind = 0;   ///< a ScreenKind; 0 before the first
    uint32_t object = 0; ///< where the program has it
    uint32_t scene = 0;  ///< the scene the story is at
};
ShownScreen shownScreen(const x86::Cpu &cpu);

/** A button that can be clicked. */
struct ShownButton {
    uint32_t number = 0; ///< in its row
    int x = 0;           ///< its middle, in the game's picture
    int y = 0;
};
/** The buttons of the row at `row`; none while it doesn't wait for the mouse. */
std::vector<ShownButton> shownButtons(const x86::Cpu &cpu, uint32_t row);

/** What's at `address`, or 0 if that isn't the program's. */
uint32_t readOr0(const x86::Cpu &cpu, uint32_t address);

} // namespace reluva::ikusa::galaxyangel
