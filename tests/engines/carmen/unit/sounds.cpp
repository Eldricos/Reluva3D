// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Carmen Sandiego's sounds: the speaker's, digitised ones, the tunes and
// their instruments.

#include "engines/carmen/formats/sound.h"
#include "tests/engines/carmen/install.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>

using namespace reluva;
using namespace reluva::carmen;

namespace {

void testSpeaker() {
    // 100 ticks a second: 100 Hz for 10, a rest of 5, then 400 Hz.
    const std::vector<uint8_t> data = {0x80, 100, 0, 100, 0, 10, 0, 0, 5, 0x90, 0x01, 5, 0x12, 0};
    SpeakerSound sound;
    CHECK(!readSpeakerSound(data, sound) && sound.repeats && sound.ticksPerSecond == 100 && sound.notes.size() == 3);
    CHECK(sound.notes[0].frequency == 100 && sound.notes[0].ticks == 10 && sound.notes[1].frequency == 0);
    const audio::Sound played = playOnSpeaker(sound, 8000);
    CHECK(played.rate == 8000 && played.channels == 1 && played.samples.size() == 1600);
    // How often the wave rises is its frequency.
    const auto rises = [&](size_t from, size_t to) {
        int count = 0;
        for (size_t i = from + 1; i < to; ++i)
            count += played.samples[i - 1] <= 0 && played.samples[i] > 0;
        return count;
    };
    CHECK(rises(0, 800) >= 9 && rises(0, 800) <= 10);
    CHECK(std::all_of(played.samples.begin() + 800, played.samples.begin() + 1200, [](int16_t v) { return v == 0; }));
    CHECK(rises(1200, 1600) >= 19 && rises(1200, 1600) <= 20);

    CHECK(std::abs(lengthOf(sound) - 0.2) < 1e-4);

    // A length of 0 is the longest.
    CHECK(!readSpeakerSound(std::vector<uint8_t>{0, 72, 0, 19, 0, 0, 0x12, 0}, sound) && !sound.repeats &&
          sound.notes[0].ticks == 256);
    for (size_t size = 0; size < data.size(); ++size)
        CHECK(readSpeakerSound(std::span(data).first(size), sound));
    for (const auto &[at, value] : {std::pair(0, 1), {1, 0}, {3, 1}, {12, 0x13}}) {
        std::vector<uint8_t> bad = data; // digitised, no ticks, a command, no end
        bad[size_t(at)] = uint8_t(value);
        CHECK(readSpeakerSound(bad, sound));
    }
    std::vector<uint8_t> days = {0, 1, 0};
    for (int i = 0; i < 1000; ++i)
        days.insert(days.end(), {100, 0, 0});
    days.insert(days.end(), {0x12, 0});
    CHECK(readSpeakerSound(days, sound));
}

void testDigitised() {
    const std::vector<uint8_t> data = {1, 0xf8, 0x2a, 3, 0, 0, 0, 8, 0x80, 0xff, 0};
    DigitisedSound sound;
    CHECK(!readDigitisedSound(data, sound) && !sound.repeats && sound.sound.rate == 11000);
    CHECK(sound.sound.samples == std::vector<int16_t>({0, 127 * 256, -32768}));
    std::vector<uint8_t> other = data;
    other[0] = 0x81;
    CHECK(!readDigitisedSound(other, sound) && sound.repeats);
    for (size_t size = 0; size < data.size(); ++size)
        CHECK(readDigitisedSound(std::span(data).first(size), sound));
    other[7] = 16;
    CHECK(readDigitisedSound(other, sound));

    // A Sound Blaster takes a sample's length in whole microseconds.
    CHECK(soundBlasterRate(8000) == 8000 && soundBlasterRate(5500) == 5525 && soundBlasterRate(11000) == 11111);
    CHECK(soundBlasterRate(0) == 0);
}

void testTunes() {
    Tune tune;
    CHECK(!readTune(test::makeTune(), tune) && !tune.repeats);
    CHECK(tune.midi.events.size() == 2 && tune.midi.ticksPerQuarter == 480);
    std::vector<uint8_t> bad = test::makeTune();
    bad[0] = 0;
    CHECK(readTune(bad, tune) && readTune({}, tune));
    bad[0] = 0x82;
    CHECK(!readTune(bad, tune) && tune.repeats);
    bad[13] = 0xe7; // time in a film's frames, which the program doesn't take
    CHECK(readTune(bad, tune));

    std::vector<uint8_t> data(1 + 12 * 16);
    data[0] = 12;
    for (size_t i = 0; i < 16; ++i)
        data[1 + 16 + i] = uint8_t(i + 1);
    std::array<audio::FMInstrument, kInstruments> instruments{};
    CHECK(!readFmInstruments(data, instruments));
    const audio::FMInstrument &second = instruments[1];
    CHECK(second.feedback == 3 && second.modulator.flags == 4 && second.modulator.wave == 8 &&
          second.carrier.flags == 9 && second.carrier.level == 10 && second.carrier.wave == 13);
    data.push_back(0);
    CHECK(readFmInstruments(data, instruments));
}

void testDamage() {
    test::eachDamaged({0x80, 100, 0, 100, 0, 10, 0, 0, 5, 0x90, 0x01, 5, 0x12, 0}, 2000,
                      [](const std::vector<uint8_t> &damaged) {
                          SpeakerSound speaker;
                          if (!readSpeakerSound(damaged, speaker))
                              playOnSpeaker(speaker, 8000);
                          DigitisedSound digitised;
                          (void)readDigitisedSound(damaged, digitised); // either will do, as long as it ends
                      });
}

} // namespace

static const test::Suite kSuite("carmen.unit.sounds",
                                {{"speaker", [](const std::filesystem::path &) { testSpeaker(); }},
                                 {"digitised", [](const std::filesystem::path &) { testDigitised(); }},
                                 {"tunes", [](const std::filesystem::path &) { testTunes(); }},
                                 {"damage", [](const std::filesystem::path &) { testDamage(); }}});
