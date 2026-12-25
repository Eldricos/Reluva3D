// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "audio/sound.h"
#include "common/system.h"

#include <array>
#include <cstdint>
#include <memory>

namespace reluva::tilepuzzle {

/** The game's sounds: square waves made as it starts, as a PC's speaker had them. */
class Sounds {
public:
    /** Starts the output, `volume` as Mixer::setMasterVolume takes it; without one the game is silent. */
    Sounds(System &sys, int volume);
    /** Stops the output. */
    ~Sounds();
    Sounds(const Sounds &) = delete;
    Sounds &operator=(const Sounds &) = delete;

    /** Plays what goes with a tick's `happening` bits. */
    void play(uint32_t happened);
    /** A menu's tick, and a move taken back. */
    ///@{
    void tick();
    void rewind();
    ///@}

private:
    // The sounds, the first played of several at once first.
    enum class Effect {
        kDied,
        kWon,
        kBlast,
        kExit,
        kTeleport,
        kSplash,
        kFuse,
        kDoor,
        kGates,
        kGem,
        kKey,
        kCrumble,
        kSpit,
        kPush,
        kTick,
        kRewind,
        kCount
    };
    void play(Effect effect);

    System &_sys;
    audio::Mixer _mixer;
    std::array<std::shared_ptr<const audio::Sound>, size_t(Effect::kCount)> _effects;
    audio::SoundHandle _playing = audio::kNoSound;
};

} // namespace reluva::tilepuzzle
