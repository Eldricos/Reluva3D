// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "engines/paganitzu/game/part_show.h"
#include "engines/paganitzu/game/sounds.h"

#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <span>

namespace reluva::paganitzu {

/**
 * A part's sounds as BASIC plays them: one after another, waiting their
 * turn (docs/common/audio/pc-speaker.md). Times are in the PC timer's
 * clocks (audio::kPcTimerClock a second), and pass the same unheard.
 */
class Speaker {
public:
    explicit Speaker(int part) : _part(part) {}

    /** Has the sounds heard, through a mixer that outlives it. */
    void playThrough(audio::Mixer &mixer);

    bool isOn() const { return _on; }
    /** Turned off, it plays nothing, and nothing waits for it. */
    void setOn(bool on) { _on = on; }
    /**
     * Another of the game's programs starts: from now on beeps are played
     * in the background, or, until the first tune, each waits for the one before.
     */
    void startProgram(bool inBackground) { _inBackground = inBackground; }
    /**
     * Has a sound played after those that wait.
     * @return When the game goes on: later than `now` for a beep that waits
     *     for the one before, or a sound that has no room yet.
     */
    ///@{
    uint64_t play(SoundEffect effect, uint64_t now);
    uint64_t play(std::span<const Beep> beeps, uint64_t now);
    ///@}

private:
    uint64_t queue(const Notes &made, uint64_t now);

    int _part;
    bool _on = true;
    bool _inBackground = false; // from the first tune on; till then each beep waits for the one before
    std::deque<uint64_t> _ends; // of the note playing and of those that wait
    std::shared_ptr<audio::SoundQueue> _queue;
    std::map<SoundEffect, std::shared_ptr<const audio::Sound>> _sounds;
};

} // namespace reluva::paganitzu
