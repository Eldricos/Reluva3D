// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The game from its title to the player leaving
// (docs/engines/noid/systems/screens.md).

#pragma once

#include "engines/noid/formats/speaker_sounds.h"
#include "engines/noid/game/console.h"
#include "engines/noid/game/fade.h"
#include "engines/noid/game/game.h"
#include "engines/noid/game/game_sound.h"
#include "engines/noid/game/host.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace reluva::noid {

struct GameData;

/** Runs the game on a console. */
class Session : private Host {
public:
    /**
     * All have to outlast it. `seed` starts the game's random numbers, as
     * the time of day did. Without a mixer there's no sound.
     */
    Session(Console &console, const GameData &data, uint16_t seed, audio::Mixer *mixer = nullptr,
            MusicDevice music = MusicDevice::kAdLib);
    ~Session() override;
    Session(const Session &) = delete;
    Session &operator=(const Session &) = delete;

    /** Plays until the player leaves; if `floor` is given, without a title, from there. */
    void run(std::optional<int> floor = std::nullopt);

    /** The game in play; or the last one, at the title. */
    const Game &game() const { return _game; }
    bool playing() const { return _playing; }

private:
    void showTitle();
    void credits();
    bool title();
    void laugh();
    void play(int floor);

    std::optional<Command> key() override;
    Stick stick() override { return _console.stick(); }
    void refresh() override;
    void dropKeys() override { _console.dropKeys(); }
    void pause() override;
    void tone(int pitch) override { _sound.tone(pitch); }
    void quiet() override { _sound.quiet(); }
    void effect(int n) override;
    void box(const Picture &picture) override;
    std::optional<int> accessCode(const Picture &picture) override;
    void bomb(int x, int y, int rounds) override;
    void avoider() override;
    bool lostPizza() override;
    void arrive(const Picture &floor, std::optional<int> song) override;
    void deliver(const Picture &scene) override;
    void count() override;
    void gameOver(bool won) override;

    void hear(const std::vector<SpeakerSound> &sounds, size_t n);
    void fadeTo(const Picture &to, FadeKind kind);
    void fadeTo(const Picture &to);
    template<typename Wait>
    void showBox(const Picture &picture, int x, int y, Wait wait);
    std::optional<int> typeCode();
    bool waitForKey(int seconds);

    Console &_console;
    const GameData &_data;
    Game _game;
    GameSound _sound;
    bool _playing = false;
    int _counted = 0; ///< How many of the seconds left at the end.
};

} // namespace reluva::noid
