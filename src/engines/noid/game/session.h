// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The game from its title to the player leaving
// (docs/engines/noid/systems/screens.md).

#pragma once

#include "engines/noid/game/console.h"
#include "engines/noid/game/fade.h"
#include "engines/noid/game/game.h"

#include <cstdint>

namespace reluva::noid {

struct GameData;

/** Runs the game on a console. */
class Session {
public:
    /** Both have to outlast it. `seed` starts the game's random numbers, as the time of day did. */
    Session(Console &console, const GameData &data, uint16_t seed)
        : _console(console), _data(data), _random(seed), _game(data) {}

    /** Plays until the player leaves. */
    void run();

    /** The game in play; or the last one, at the title. */
    ///@{
    const Game &game() const { return _game; }
    bool playing() const { return _playing; }
    ///@}

private:
    void showTitle();
    void credits();
    bool title();
    bool laugh();
    void play();
    void pause();
    void showBox(const char *file);

    void fadeTo(const Picture &to, FadeKind kind);
    void fadeTo(const Picture &to);
    bool waitForKey(int seconds);

    Console &_console;
    const GameData &_data;
    uint32_t _random;
    Game _game;
    bool _playing = false;
};

} // namespace reluva::noid
