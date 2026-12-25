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

// By a program that works the port and the timer itself.
void testDriven(const std::filesystem::path &) {
    PcSpeaker speaker(kRate);
    std::vector<int16_t> sound;
    const auto pass = [&](double seconds) {
        sound.clear();
        speaker.pass(seconds * kPcTimerRate, sound);
        return rises(sound, 0, sound.size());
    };
    CHECK(!speaker.on() && pass(0.5) == 0 && loudest(sound, 0, sound.size()) == 0);
    CHECK(std::abs(int(sound.size()) - kRate / 2) <= 1);
    speaker.setDivisor(1193);
    speaker.setPort(true, true);
    CHECK(speaker.on() && std::abs(pass(1) - 1000) <= 2 && loudest(sound, 0, sound.size()) > 10000);
    // Another pitch at once, however short each stretch of time is.
    speaker.setDivisor(597);
    int periods = 0;
    size_t samples = 0;
    std::vector<int16_t> all;
    for (int i = 0; i < 1000; ++i)
        speaker.pass(kPcTimerRate / 1000, all);
    periods = rises(all, 0, all.size());
    samples = all.size();
    CHECK(std::abs(periods - 1999) <= 2 && std::abs(int(samples) - kRate) <= 1);
    // The counter alone isn't heard, nor is one that stands, but for the push.
    speaker.setPort(true, false);
    pass(0.2);
    CHECK(speaker.on() && pass(0.2) == 0);
    speaker.setPort(false, true);
    CHECK(speaker.on() && pass(0.2) == 0 && sound[2] > 10000 && loudest(sound, sound.size() / 2, sound.size()) < 100);
    speaker.setPort(false, false);
    pass(0.2);
    CHECK(!speaker.on() && loudest(sound, sound.size() / 2, sound.size()) < 100);
    // Held out and let back by the program, 500 times a second.
    sound.clear();
    for (int i = 0; i < 1000; ++i)
        speaker.hold(i % 2 == 0, kPcTimerRate / 1000, sound);
    CHECK(std::abs(rises(sound, 0, sound.size()) - 500) <= 1);
}

} // namespace

static const test::Suite kSuite("common.unit.pc_speaker",
                                {{"tune", testTune}, {"sample", testSample}, {"driven", testDriven}});
