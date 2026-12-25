// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Tunes, played a tick at a time: docs/engines/testdrive/systems/sound.md.

#include "audio/pc_speaker.h"
#include "engines/testdrive/formats/tunes.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace reluva::testdrive {

/**
 * The speaker plays one tune, or one that comes round again and again, and
 * is behind the other: it's heard from its start once that is over. What a
 * tune is stopped by waits for the end of the note that's playing, and so
 * does the next one's start. The tunes have to outlive this.
 */
class TunePlayer {
public:
    /** `divisors` are the notes', from 1 on. */
    explicit TunePlayer(std::vector<uint16_t> divisors) : _divisors(std::move(divisors)) {}

    /** Changes a note, or adds one, from the next time it's played. */
    void setNote(int note, uint16_t divisor);

    void play(const Tune &tune);
    void playBehind(const Tune &tune);
    /** The one, but not what's behind it. */
    void stop() { _isWanted = false; }
    void stopBoth();
    /** Silence at once. */
    void cut();
    /** The rest of the note is silent. */
    void mute() { _tone.isOn = false; }
    /**
     * Off, the next note isn't played, and with it goes the one tune. On
     * again, what's behind goes on.
     */
    void setOn(bool isOn);

    /** The next tick, a hundredth of a second. */
    void tick();
    const audio::SpeakerTone &tone() const { return _tone; }

private:
    enum class Playing : uint8_t { kNothing, kTune, kBehind };

    void startNote();
    bool findNote();
    void take(const TuneStep &step);

    std::vector<uint16_t> _divisors;
    bool _isOn = true;
    Playing _playing = Playing::kNothing;
    bool _isWanted = false;        ///< The one tune, by who had it played.
    const Tune *_behind = nullptr; ///< If there's one.
    const Tune *_tune = nullptr;   ///< Where it's got to: whose step,
    size_t _at = 0;                ///< and which is next.
    std::array<size_t, 3> _repeatStart{};
    std::array<int, 3> _timesLeft{};
    int _shift = 3; ///< TuneStep's, the last there was.
    int _ticksLeft = 0;
    int _gap = 0; ///< For how many ticks at its end the note is silent.
    audio::SpeakerTone _tone;
};

} // namespace reluva::testdrive
