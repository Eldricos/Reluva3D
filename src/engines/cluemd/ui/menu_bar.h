// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/cluemd/formats/program_data.h"
#include "engines/cluemd/render/canvas.h"

#include <array>
#include <cstdint>
#include <vector>

// The bar of four menus along the top of every screen
// (docs/engines/cluemd/systems/interface.md).

namespace reluva::cluemd {

class Stage;

/** The menus' items, each its menu's number and its own, from 1. */
enum class Command : uint16_t {
    kNone = 0,
    kAbout = 101,
    kNewGame = 201,
    kSaveGame,
    kLoadGame,
    kQuit = 205,
    kPrintNote = 301,
    kPrintGame,
    kComments, ///< Ticked while computer players say what they think.
    kSounds,   ///< Ticked while there's sound.
    kPointer,  ///< The pointer's other shape.
    kFastGame, ///< Ticked while the game doesn't wait to be watched.
    kAccuse = 401,
    kShowNotes,
    kShowCards,
    kAutoReply, ///< Ticked while the player's cards are shown for them.
};

/** The menus, and which of their items are ticked or can't be chosen. */
class MenuBar {
public:
    /** `menus` are GameText's, and have to outlive it. */
    explicit MenuBar(const std::vector<Menu> &menus);

    void draw(Canvas &canvas) const;
    /** The number of the menu whose title is at a pixel, from 1; 0 if none's is. */
    int menuAt(Point pixel) const;
    /** Opens a menu until something is chosen from it: kNone if nothing is, or on leaving. */
    Command choose(Stage &stage, int menu) const;

    /** Whether an item is ticked. */
    ///@{
    bool ticked(Command command) const { return state(command).ticked; }
    void setTicked(Command command, bool ticked) { state(command).ticked = ticked; }
    ///@}
    /** Whether an item can be chosen: all can, until told otherwise. */
    void setEnabled(Command command, bool enabled) { state(command).disabled = !enabled; }
    bool enabled(Command command) const { return !state(command).disabled; }

private:
    struct State {
        bool ticked = false;
        bool disabled = false;
    };
    static constexpr int kMenus = 4;
    static constexpr int kMostItems = 6;

    State &state(Command command) { return _states[size_t(command) / 100 - 1][size_t(command) % 100 - 1]; }
    const State &state(Command command) const { return _states[size_t(command) / 100 - 1][size_t(command) % 100 - 1]; }
    int firstColumn(int menu) const;
    bool canChoose(int menu, int item) const;
    void drawMenu(Canvas &canvas, int menu, const Cells &box, int chosen) const;

    const std::vector<Menu> &_menus;
    std::array<std::array<State, kMostItems>, kMenus> _states;
};

} // namespace reluva::cluemd
