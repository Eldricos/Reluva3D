// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "audio/pc_speaker.h"
#include "audio/sn76496.h"
#include "engines/agi/game/sound_player.h"

#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

namespace reluva::agi {

/**
 * The game's sounds as they're heard, for the mixer to play (Mixer::playOutput).
 * It keeps its own time, by the samples asked of it, so music stays even
 * however the game's frames come. Thread-safe.
 */
class SoundOutput : public audio::OutputStream, private SoundPorts {
public:
    /** Silent, until a sound is played. */
    explicit SoundOutput(SoundDevice device) : _player(device) {}

    /** Plays a sound from its start, in place of any that's playing. */
    void play(std::shared_ptr<const Sound> sound);
    /** Cuts the sound short. */
    void stop();
    /** Turns it down by so many of the chip's steps; the speaker has none. */
    void setQuieter(uint8_t steps);
    /** Whether a sound is playing. */
    bool playing() const;
    /** How many sixtieths of a second of the sound have been played. */
    uint32_t played() const;

    void read(int16_t *out, int frames, int rate) override;

private:
    void chip(uint8_t value) override { _chip.write(value); }
    void speaker(uint16_t divisor) override { _speaker.play(divisor); }
    void speakerOff() override { _speaker.stop(); }

    mutable std::mutex _mutex;
    SoundPlayer _player;
    audio::SN76496 _chip;
    audio::PcSpeaker _speaker;
    uint8_t _quieter = 0;
    uint32_t _played = 0;
    int64_t _untilStep = 0; // in the timer's ticks times the rate
    std::vector<int16_t> _mono;
};

/** A sound from its start to its end, as it's heard. */
audio::Sound renderSound(std::shared_ptr<const Sound> sound, SoundDevice device, int rate);

} // namespace reluva::agi
