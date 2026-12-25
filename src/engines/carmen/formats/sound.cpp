// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/formats/sound.h"

#include "audio/wav.h"
#include "common/bytes.h"

#include <cmath>
#include <utility>

namespace reluva::carmen {

namespace {

// A sound's first byte (0857:8912): what kind it is, and whether it repeats.
constexpr uint8_t kKind = 3;
constexpr uint8_t kSpeaker = 0;
constexpr uint8_t kDigitised = 1;
constexpr uint8_t kMidi = 2;
constexpr uint8_t kRepeats = 0x80;

bool isKind(std::span<const uint8_t> data, uint8_t kind) {
    return !data.empty() && (data[0] & kKind) == kind;
}

} // namespace

Error readSpeakerSound(std::span<const uint8_t> data, SpeakerSound &out) {
    constexpr size_t kHeader = 3;
    constexpr size_t kNote = 3;
    constexpr int kLowest = 19; // Hz, by the program's own check (0857:8de1); below, but for 0, are its commands
    constexpr int kEnd = 18;
    // Seconds: the game's longest is half a minute, and a damaged sound could ask for days.
    constexpr int kLongest = 600;
    if (data.size() < kHeader + 2 || !isKind(data, kSpeaker))
        return Error::fail("It isn't a sound for the speaker");
    SpeakerSound sound;
    sound.repeats = data[0] & kRepeats;
    sound.ticksPerSecond = readLE16(data.data() + 1);
    size_t at = kHeader;
    int64_t length = 0;
    for (; at + kNote <= data.size(); at += kNote) {
        const int frequency = readLE16(data.data() + at);
        if (frequency && frequency < kLowest)
            return Error::fail("The sound has a command that no known one uses");
        // The program counts them down in a byte, so 0 is the most.
        const int ticks = data[at + 2] ? data[at + 2] : 256;
        sound.notes.push_back({frequency, ticks});
        length += ticks;
    }
    if (!sound.ticksPerSecond || length > int64_t(kLongest) * sound.ticksPerSecond || data.size() - at != 2 ||
        readLE16(data.data() + at) != kEnd)
        return Error::fail("The sound is damaged");
    out = std::move(sound);
    return Error::success();
}

audio::Sound playOnSpeaker(const SpeakerSound &sound, int rate) {
    constexpr double kLoudness = 6000;
    audio::Sound out;
    out.rate = rate;
    out.channels = 1;
    int64_t ticks = 0;
    double phase = 0; // of a wave, 0 to 1
    // The part of a wave up to `at` that's high, less the part that's low.
    const auto area = [](double at) { return at < 0.5 ? at : 1 - at; };
    for (const SpeakerSound::Note &note : sound.notes) {
        ticks += note.ticks;
        const auto end = size_t(ticks * rate / sound.ticksPerSecond);
        const double step = double(note.frequency) / rate;
        while (out.samples.size() < end) {
            if (!note.frequency) {
                out.samples.push_back(0);
                continue;
            }
            // Each sample is the wave's mean over its time, as a plain on or off would whistle.
            const double next = phase + step - std::floor(phase + step);
            out.samples.push_back(int16_t(kLoudness * (area(next) - area(phase)) / step));
            phase = next;
        }
    }
    return out;
}

Error readDigitisedSound(std::span<const uint8_t> data, DigitisedSound &out) {
    constexpr size_t kHeader = 8;
    if (data.size() < kHeader || !isKind(data, kDigitised))
        return Error::fail("It isn't a digitised sound");
    if (data[7] != 8 || readLE32(data.data() + 3) != data.size() - kHeader)
        return Error::fail("The sound is damaged");
    out.repeats = data[0] & kRepeats;
    out.sound = {};
    out.sound.rate = readLE16(data.data() + 1);
    out.sound.channels = 1;
    out.sound.format = audio::kWavePCM;
    out.sound.sourceBits = 8;
    out.sound.samples.reserve(data.size() - kHeader);
    for (const uint8_t sample : data.subspan(kHeader))
        out.sound.samples.push_back(int16_t((sample - 128) * 256));
    return Error::success();
}

Error readTune(std::span<const uint8_t> data, audio::MidiFile &out) {
    if (!isKind(data, kMidi))
        return Error::fail("It isn't a tune for a sound card");
    return audio::readMidi(data.subspan(1), out);
}

Error readFmInstruments(std::span<const uint8_t> data, std::array<audio::FMInstrument, kInstruments> &out) {
    constexpr size_t kSize = 16;
    if (data.size() != 1 + kInstruments * kSize || data[0] != kInstruments)
        return Error::fail("The instruments are damaged");
    for (size_t i = 0; i < kInstruments; ++i) {
        // The first two bytes and the last three aren't these registers' (0857:8332).
        const uint8_t *at = data.data() + 1 + i * kSize + 2;
        const auto side = [](const uint8_t *p) { return audio::FMOperator{p[0], p[1], p[2], p[3], p[4]}; };
        out[i] = {side(at + 1), side(at + 6), at[0], 0};
    }
    return Error::success();
}

} // namespace reluva::carmen
