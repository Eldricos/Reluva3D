// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/fm_instruments.h"
#include "audio/midi_file.h"
#include "audio/sound.h"
#include "common/types.h"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

// The game's sounds and tunes (docs/engines/carmen/formats/sounds.md).
// Each reader takes a whole resource.

namespace reluva::carmen {

/** A sound or a tune for the PC speaker: one note at a time. */
struct SpeakerSound {
    struct Note {
        int frequency = 0; // in Hz; 0 for a rest
        int ticks = 0;
    };
    bool repeats = false; // until it's stopped
    int ticksPerSecond = 0;
    std::vector<Note> notes;
};
Error readSpeakerSound(std::span<const uint8_t> data, SpeakerSound &out);
/** The sound as the speaker's square wave, once through, at `rate` samples a second. */
audio::Sound playOnSpeaker(const SpeakerSound &sound, int rate);

/** A digitised sound. */
struct DigitisedSound {
    bool repeats = false; // until it's stopped
    audio::Sound sound;   // its rate is 0 in one sound of the game's, which says none
};
Error readDigitisedSound(std::span<const uint8_t> data, DigitisedSound &out);

/** A tune for a sound card. Its programs are the game's own instruments, not General MIDI's. */
Error readTune(std::span<const uint8_t> data, audio::MidiFile &out);

/** How many instruments the tunes are played on, for each kind of sound card. */
constexpr size_t kInstruments = 12;
/** Reads the instruments for a card with an FM chip, such as AdLib's. */
Error readFmInstruments(std::span<const uint8_t> data, std::array<audio::FMInstrument, kInstruments> &out);

} // namespace reluva::carmen
