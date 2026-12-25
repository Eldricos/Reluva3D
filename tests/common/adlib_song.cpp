// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AdLib songs: reading them, what they write to the card's chip, and how
// they sound on the emulated one. The songs are made up here.
//
//   reluva-tests common.unit.adlib_song

#include "audio/adlib_song.h"
#include "common/bytes.h"
#include "common/maths.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::audio;

namespace {

using Write = AdLibSequencer::Write;

constexpr int kRate = 44100;

std::vector<uint8_t> makeSong(const std::vector<uint8_t> &events, bool percussion = false, int bendRange = 1) {
    std::vector<uint8_t> data(70);
    data[0] = 1;
    std::ranges::copy(std::string("Scales"), data.begin() + 6);
    data[36] = 240;
    data[37] = 4;
    writeLE32(&data[42], uint32_t(events.size()));
    data[58] = percussion;
    data[59] = uint8_t(bendRange);
    writeLE16(&data[60], 120);
    data.insert(data.end(), events.begin(), events.end());
    return data;
}

AdLibSong song(const std::vector<uint8_t> &events, bool percussion = false, int bendRange = 1) {
    AdLibSong out;
    CHECK(!readAdLibSong(makeSong(events, percussion, bendRange), out));
    return out;
}

// One whose carrier is a plain sine wave, held at its loudest.
std::vector<AdLibInstrument> plainInstruments() {
    AdLibInstrument sine{};
    sine[8] = 63;      // the modulator silent
    sine[12] = 1;      // and modulating
    sine[13 + 1] = 1;  // multiple
    sine[13 + 3] = 15; // attack
    sine[13 + 5] = 1;  // sustained
    sine[13 + 7] = 15; // release
    return {AdLibInstrument{}, sine};
}

// The last value written to a register; -1 if none was.
int last(const std::vector<Write> &writes, int reg) {
    int value = -1;
    for (const Write &w : writes)
        if (w.reg == reg)
            value = w.value;
    return value;
}

double pitch(const std::vector<int16_t> &sound) {
    int first = -1;
    int end = 0;
    int waves = -1;
    for (int i = 1; i < int(sound.size()); ++i)
        if (sound[size_t(i - 1)] < 0 && sound[size_t(i)] >= 0) {
            first = first < 0 ? i : first;
            end = i;
            ++waves;
        }
    return waves > 0 ? double(waves) * kRate / (end - first) : 0;
}

void testRead(const std::filesystem::path &) {
    const std::vector<uint8_t> data = makeSong({0, 0x90, 60, 100, 0xf8, 10, 62, 0, 5, 0xfc}, true, 2);
    AdLibSong out;
    CHECK(!readAdLibSong(data, out));
    CHECK(out.name == "Scales" && out.ticksPerBeat == 240 && out.beatsPerMeasure == 4 && out.beatsPerMinute == 120);
    CHECK(out.percussion && out.bendRange == 2 && out.ticks == 255);
    // Each shorter one is refused, and leaves `out` be.
    out.name = "kept";
    for (size_t size = 0; size < data.size(); ++size)
        CHECK(readAdLibSong(std::span(data).first(size), out) && out.name == "kept");
    CHECK(readAdLibSong(makeSong({0, 60, 100, 0, 0xfc}), out)); // no status before it
    CHECK(readAdLibSong(makeSong({0, 0xf5, 0, 0xfc}), out));
    CHECK(readAdLibSong(makeSong({0, 0xf0, 0x7f, 0, 0xfc}), out)); // no 0xf7
    CHECK(readAdLibSong(makeSong({0, 0x90, 60, 100, 5}), out));    // no end
    CHECK(readAdLibSong(makeSong({0, 0x90, 60, 0}), out));
    std::vector<uint8_t> other = data;
    other[0] = 2;
    CHECK(readAdLibSong(other, out).message == "not an AdLib song of version 1.0");

    std::vector<uint8_t> bank(2 * 56 + 3);
    writeLE16(&bank[56], 0x1203);
    writeLE16(&bank[56 + 2 * 27], 2);
    const auto instruments = readAdLibInstruments(bank);
    CHECK(instruments.size() == 2 && instruments[1][0] == 3 && instruments[1][27] == 2);
}

void testNotes(const std::filesystem::path &) {
    // A program change; A, softly; the same again by running status; let go by a volume of 0.
    AdLibSequencer sequencer(song({3, 0xc1, 1, 0, 0x91, 69, 64, 20, 69, 127, 10, 69, 0, 7, 0xfc}), plainInstruments());
    std::vector<Write> writes;
    CHECK(sequencer.step(writes) == 3);
    CHECK(last(writes, 0x01) == 0x20 && last(writes, 0xbd) == 0);
    CHECK(last(writes, 0x43) == 0 && last(writes, 0x40) == 0x4f); // the piano it starts with

    writes.clear();
    CHECK(sequencer.step(writes) == 20);
    CHECK(last(writes, 0x24) == 0x21 && last(writes, 0x64) == 0xf0 && last(writes, 0x84) == 0x0f);
    CHECK(last(writes, 0x41) == 63 && last(writes, 0xc1) == 0);
    CHECK(last(writes, 0x44) == 63 - (2 * 63 * 64 + 127) / 254);
    // A below middle C to the driver: the chip's block 4, its number for A.
    CHECK(last(writes, 0xb1) >> 2 == (0x20 >> 2 | 4));
    const double number = (last(writes, 0xb1) & 3) << 8 | last(writes, 0xa1);
    CHECK(std::abs(number * 49716 / 65536 - 440) < 4);

    writes.clear();
    CHECK(sequencer.step(writes) == 10);
    CHECK(last(writes, 0x44) == 0);
    writes.clear();
    CHECK(sequencer.step(writes) == 7);
    CHECK(writes.size() == 2 && last(writes, 0xb1) >> 2 == 4);

    // Again from the first event, a tick later and without its delay.
    writes.clear();
    CHECK(sequencer.step(writes) == 1 && sequencer.timesPlayed() == 1 && writes.empty());
    CHECK(sequencer.step(writes) == 20 && last(writes, 0x44) >= 0);
}

void testBends(const std::filesystem::path &) {
    const auto heard = [](int bend, int range) {
        AdLibSequencer sequencer(
            song({0, 0x90, 60, 127, 0, 0xe0, uint8_t(bend & 127), uint8_t(bend >> 7), 1, 0xfc}, false, range),
            plainInstruments());
        std::vector<Write> writes;
        sequencer.step(writes);
        return ((last(writes, 0xb0) & 3) << 8 | last(writes, 0xa0)) * maths::exp2(last(writes, 0xb0) >> 2 & 7);
    };
    const auto semitones = [&](int bend, int range) {
        return 12 * maths::log2(heard(bend, range) / heard(0x2000, range));
    };
    CHECK(heard(0x2000, 1) == 343 * 16);
    CHECK(std::abs(semitones(0x3fff, 1) - 1) < 0.06);
    CHECK(std::abs(semitones(0x3000, 2) - 1) < 0.06);
    // Eleven semitones of 6% leave B too near the next C.
    CHECK(std::abs(semitones(0, 1) + 0.93) < 0.02);
    CHECK(std::abs(semitones(0x1000, 1) + 0.38) < 0.02);
}

void testDrums(const std::filesystem::path &) {
    // The bass drum and the hi-hat; a tom-tom, which the snare drum's pitch
    // follows; the bass drum let go; and a channel there isn't.
    AdLibSequencer sequencer(
        song({0, 0x96, 48, 127, 0, 0x9a, 60, 90, 1, 0x98, 48, 127, 1, 0x86, 48, 0, 1, 0x9b, 60, 100, 1, 0xfc}, true),
        plainInstruments());
    std::vector<Write> writes;
    CHECK(sequencer.step(writes) == 1);
    CHECK(last(writes, 0xbd) == (0x20 | 0x10 | 0x01));
    CHECK(last(writes, 0xb6) >> 2 == 3); // pitched, but not keyed on
    CHECK(last(writes, 0x51) == 63 - (2 * 63 * 90 + 127) / 254);
    writes.clear();
    sequencer.step(writes);
    CHECK(last(writes, 0xbd) == (0x20 | 0x10 | 0x04 | 0x01));
    CHECK(last(writes, 0xa8) == (343 & 0xff) && last(writes, 0xb7) >> 2 == 3);
    writes.clear();
    sequencer.step(writes);
    CHECK(writes == (std::vector<Write>{{0xbd, 0x20 | 0x04 | 0x01}}));
    writes.clear();
    sequencer.step(writes);
    CHECK(writes.empty());
    sequencer.silence(writes);
    CHECK(last(writes, 0xbd) == 0x20);
}

void testTempo(const std::filesystem::path &) {
    // Half as fast again; then a message that isn't a tempo.
    AdLibSequencer sequencer(song({1, 0xf0, 0x7f, 0, 1, 64, 0xf7, 1, 0xf0, 0x43, 9, 9, 9, 0xf7, 0xf8, 0xf8, 2, 0xfc}),
                             {});
    std::vector<Write> writes;
    CHECK(std::abs(sequencer.tickRate() - 480) < 0.3);
    sequencer.step(writes);
    CHECK(sequencer.step(writes) == 1 && std::abs(sequencer.tickRate() - 720) < 0.3);
    CHECK(sequencer.step(writes) == 482 && std::abs(sequencer.tickRate() - 720) < 0.3);

    // A second at 480 ticks a second, then as many in half of one.
    const std::vector<uint8_t> twice = {0xf8, 0xf8, 0, 0xf0, 0x7f, 0, 2, 0, 0xf7, 0xf8, 0xf8, 0, 0xfc};
    CHECK(std::abs(adLibSongSeconds(song(twice)) - 1.5) < 0.01);
}

void testSound(const std::filesystem::path &) {
    // A second of A, and a half of nothing; twice.
    const std::vector<uint8_t> events = {0, 0xc0, 1, 0, 0x90, 69, 127, 0xf8, 0xf8, 0, 0x80, 69, 0, 0xf8, 0, 0xfc};
    AdLibPlayer player(song(events), plainInstruments(), kRate, 2);
    std::vector<int16_t> sound(size_t(kRate) * 4);
    const int samples = player.read(sound.data(), int(sound.size()));
    CHECK(player.ended() && std::abs(samples - 3 * kRate) < kRate / 100);
    const auto part = [&](double from, double to) {
        return std::vector<int16_t>(sound.begin() + int(from * kRate), sound.begin() + int(to * kRate));
    };
    const auto loudest = [](const std::vector<int16_t> &s) {
        return std::max(std::abs(int(*std::ranges::max_element(s))), std::abs(int(*std::ranges::min_element(s))));
    };
    CHECK(std::abs(pitch(part(0.1, 0.9)) - 440) < 5 && loudest(part(0.1, 0.9)) > 1000);
    CHECK(loudest(part(1.2, 1.4)) < 50);
    CHECK(std::abs(pitch(part(1.6, 2.4)) - 440) < 5);
    CHECK(player.read(sound.data(), 100) == 0);

    // Held, its notes are let go of, and no more come until it goes on.
    AdLibPlayer held(song(events), plainInstruments(), kRate, 0);
    held.read(sound.data(), kRate / 2);
    held.setHeld(true);
    CHECK(held.read(sound.data(), kRate) == kRate && loudest(part(0.2, 0.9)) < 50);
    held.read(sound.data(), 3 * kRate);
    CHECK(loudest(part(0.1, 2.9)) < 50);
    held.setHeld(false);
    held.read(sound.data(), 3 * kRate);
    CHECK(loudest(part(0.1, 0.9)) < 50 && std::abs(pitch(part(1.1, 1.9)) - 440) < 5);

    // One with no length can still be asked for a part, and played on for ever.
    AdLibPlayer empty(song({0, 0xfc}), {}, kRate, 0);
    CHECK(empty.read(sound.data(), 1000) == 1000 && !empty.ended());
}

} // namespace

static const test::Suite kSuite("common.unit.adlib_song", {{"read", testRead},
                                                           {"notes", testNotes},
                                                           {"bends", testBends},
                                                           {"drums", testDrums},
                                                           {"tempo", testTempo},
                                                           {"sound", testSound}});
