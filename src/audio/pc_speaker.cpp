// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/pc_speaker.h"

#include <algorithm>
#include <cmath>

namespace reluva::audio {

namespace {

// Loud, but no louder than other sounds: a square wave is all peak.
constexpr double kLevel = 16000;
// How fast the cone settles back; low enough to leave every tone be.
constexpr double kSettlesHz = 20;
constexpr double kTwoPi = 6.283185307179586;
constexpr double kClocksPerTick = 65536;

// How long the timer has held the speaker out by `time`, both in clocks:
// it does for the first half of each `period`.
double heldOut(double time, double period) {
    const double whole = std::floor(time / period);
    return whole * period / 2 + std::min(time - whole * period, period / 2);
}

} // namespace

SpeakerCone::SpeakerCone(int rate) : _settle(std::min(1.0, kTwoPi * kSettlesHz / std::max(rate, 1))) {
}

int16_t SpeakerCone::move(double pushed) {
    const double at = pushed - _rest;
    _rest += at * _settle;
    return int16_t(std::lround(at * 2 * kLevel));
}

SpeakerTune::SpeakerTune(std::vector<SpeakerNote> notes, int rate, int loops)
    : _notes(std::move(notes)), _cone(rate), _rate(std::max(rate, 1)), _loops(loops) {
    std::erase_if(_notes, [](const SpeakerNote &n) { return n.ticks == 0; });
}

void SpeakerTune::next() {
    _time -= _notes[_note].ticks * kClocksPerTick;
    if (++_note < _notes.size())
        return;
    if (_loops != 1)
        _note = 0;
    if (_loops > 1)
        --_loops;
}

int SpeakerTune::read(int16_t *out, int samples) {
    const double step = kPcTimerRate / _rate;
    int written = 0;
    while (written < samples && !ended()) {
        // The average over the sample's time, which may take in several
        // notes' ends, rather than the level at one moment: a square wave
        // has more high harmonics than any rate can hold.
        double left = step;
        double pushed = 0;
        while (!ended()) {
            const SpeakerNote &note = _notes[_note];
            const double end = note.ticks * kClocksPerTick;
            const bool last = _time + left < end; // the sample ends within the note
            const double until = last ? _time + left : end;
            if (note.divisor)
                pushed += heldOut(until, note.divisor) - heldOut(_time, note.divisor);
            left -= until - _time;
            _time = until;
            if (last)
                break;
            next();
        }
        out[written++] = _cone.move(pushed / step);
    }
    return written;
}

Sound speakerSample(std::span<const uint8_t> bits, double bitsPerSecond, int rate) {
    Sound sound;
    sound.rate = rate;
    sound.channels = 1;
    sound.sourceBits = 1;
    if (rate <= 0 || bitsPerSecond <= 0)
        return sound;
    const size_t count = bits.size() * 8;
    const auto bit = [&](size_t i) { return i < count && (bits[i / 8] >> (7 - i % 8) & 1); };
    const double step = bitsPerSecond / rate;
    SpeakerCone cone(rate);
    sound.samples.reserve(size_t(double(count) / step) + 1);
    for (size_t i = 0; double(i) * step < double(count); ++i) {
        // Averaged over the sample's time, as the tones are.
        const double from = double(i) * step;
        const double to = from + step;
        double pushed = 0;
        for (size_t b = size_t(from); double(b) < to; ++b)
            if (bit(b))
                pushed += std::min(to, double(b + 1)) - std::max(from, double(b));
        sound.samples.push_back(cone.move(pushed / step));
    }
    return sound;
}

} // namespace reluva::audio
