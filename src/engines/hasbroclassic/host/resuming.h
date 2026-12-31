// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "engines/hasbroclassic/formats/saves.h"

#include <cstdint>

namespace reluva::hasbroclassic {

/**
 * Takes ClassicCard.exe to a saved game, for Continue Game: the program
 * loads one only from its ? menu, with a game of the same kind being
 * played. So its player is signed in, their game chosen and started, and
 * the save loaded once that has been dealt and its first decision made, by
 * calling what the program's own buttons call, a step to a turn of its
 * main loop.
 * See docs/engines/hasbroclassic/games/classiccard/systems/running.md.
 */
class Resuming {
public:
    /** @param player Whose save it is: their number in Player_Card9.dat (findPlayer). */
    Resuming(SavedGame save, int player) : _save(std::move(save)), _player(player) {}

    /**
     * To be called on the program's thread each time it looks for a
     * message and finds none, until loaded().
     * @param ms The program's clock, to give up by.
     * @return Why it can't be loaded; the program is then to be stopped.
     */
    Error turn(x86::Cpu &cpu, uint32_t ms);
    /** Whether the saved game is loaded, and the program the player's. */
    bool loaded() const { return _step == Step::kLoaded; }

private:
    enum class Step { kSignIn, kChooseGame, kStartGame, kDeal, kLoad, kLoaded };

    Error act(x86::Cpu &cpu);
    // Whether the game just started has come to where its Load may be pressed.
    Error settle(x86::Cpu &cpu, uint32_t game, bool &settled);

    SavedGame _save;
    int _player;
    Step _step = Step::kSignIn;
    bool _acting = false; // the program can look for messages from within what's called
    int _turnsOfGame = 0; // since it was started, or its first decision made
    int _turnsOfMenu = 0; // since it was opened
    bool _begun = false;
    uint32_t _begunAt = 0;
};

} // namespace reluva::hasbroclassic
