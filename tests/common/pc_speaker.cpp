// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The PC speaker: tunes by the timer chip, and sounds sampled in bits.
//
//   reluva-tests common.unit.pc_speaker

#include "audio/pc_speaker.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

using namespace reluva;
using namespace reluva::audio;

namespace {

constexpr int kRate = 44100;

int rises(const std::vector<int16_t> &sound, size_t from, size_t to) {
    int n = 0;
    for (size_t i = from + 1; i < to; ++i)
        n += sound[i - 1] < 0 && sound[i] >= 0;
    return n;
}

int loudest(const std::vector<int16_t> &sound, size_t from, size_t to) {
    int most = 0;
    for (size_t i = from; i < to; ++i)
        most = std::max(most, std::abs(int(sound[i])));
    return most;
}

void testTune(const std::filesystem::path &) {
    // 1000 Hz, silence, 2000 Hz, each about a second; one with no length is passed over.
    const std::vector<SpeakerNote> notes = {{1193, 18}, {0, 18}, {500, 0}, {597, 18}};
    const size_t note = size_t(18 / kPcTickRate * kRate);
    SpeakerTune tune(notes, kRate);
    std::vector<int16_t> sound(note * 4);
    // In pieces, as a mixer asks for it.
    int samples = 0;
    while (!tune.ended())
        samples += tune.read(&sound[size_t(samples)], 777);
    CHECK(std::abs(samples - int(3 * note)) <= 3);
    CHECK(std::abs(rises(sound, 0, note) - 989) <= 2);
    CHECK(loudest(sound, note + 5000, 2 * note - 10) < 200); // the cone has settled
    CHECK(std::abs(rises(sound, 2 * note, 3 * note - 10) - 1975) <= 3);
    CHECK(loudest(sound, 0, sound.size()) < 32767 && loudest(sound, 100, note) > 10000);
    CHECK(tune.read(sound.data(), 100) == 0);

    SpeakerTune twice(notes, kRate, 2);
    std::vector<int16_t> both(note * 7);
    const int length = twice.read(both.data(), int(both.size()));
    CHECK(std::abs(length - int(6 * note)) <= 6);
    SpeakerTune forever(notes, kRate, 0);
    CHECK(forever.read(sound.data(), int(sound.size())) == int(sound.size()) && !forever.ended());
    // Nothing in it, which must end even if it's to be played for ever.
    SpeakerTune nothing({{500, 0}}, kRate, 0);
    CHECK(nothing.ended() && nothing.read(sound.data(), 100) == 0);
    // A pitch nobody hears leaves only a little of a false one.
    SpeakerTune high({{20, 18}}, kRate);
    high.read(sound.data(), int(note));
    CHECK(loudest(sound, 5000, note - 10) < 5000);
}

void testSample(const std::filesystem::path &) {
    // 500 Hz: at 16,000 bits a second, 16 pushed out and 16 let back.
    std::vector<uint8_t> bits;
    for (int i = 0; i < 500; ++i)
        bits.insert(bits.end(), {0xff, 0xff, 0, 0});
    const Sound sound = speakerSample(bits, 16000, kRate);
    CHECK(sound.rate == kRate && sound.channels == 1 && std::abs(int(sound.frames()) - kRate) <= 1);
    CHECK(std::abs(rises(sound.samples, 0, sound.samples.size()) - 500) <= 1);
    CHECK(sound.samples[5] > 10000 && sound.samples[60] < 0);
    // The highest bit of a byte comes first.
    const Sound first = speakerSample(std::vector<uint8_t>{0xf0}, 80, 10000);
    CHECK(first.frames() == 1000 && first.samples[10] > 0 && first.samples[510] < 0);
    CHECK(speakerSample({}, 16000, kRate).samples.empty() && speakerSample(bits, 0, kRate).samples.empty());
}

} // namespace

static const test::Suite kSuite("common.unit.pc_speaker", {{"tune", testTune}, {"sample", testSample}});
