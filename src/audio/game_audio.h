// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/system.h"

#include <map>
#include <string>

namespace reluva::audio {

/**
 * A game's sound, as every engine starts it: a mixer at the system's rate
 * with the player's master, music, speech and effects volumes and surround
 * (the launcher's rows every game has, settings.h), its output started,
 * and stopped again before the mixer goes. Without an audio device the
 * game still plays, unheard.
 */
class GameAudio {
public:
    /** `settings`: the game's, as the launcher gives them. */
    GameAudio(System &sys, const std::map<std::string, std::string> &settings);
    ~GameAudio();
    GameAudio(const GameAudio &) = delete;
    GameAudio &operator=(const GameAudio &) = delete;

    /** The mixer, whether or not it's heard. */
    Mixer &mixer() { return _mixer; }
    /** The mixer where its output started, else null: what an engine gives a game to play to. */
    Mixer *heard() { return _heard ? &_mixer : nullptr; }
    /** Stops the output before the game's done with the mixer; heard() is null after. */
    void stop();
    /** Why the output didn't start; success where it did. */
    const Error &error() const { return _error; }

private:
    System &_sys;
    Mixer _mixer;
    Error _error;
    bool _heard = false;
};

} // namespace reluva::audio
