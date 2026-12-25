// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Carmen Sandiego's tunes on AdLib's chip: what the driver writes for each
// message, when the sequencer sends them, and the card they're heard on.

#include "engines/carmen/audio/adlib.h"
#include "engines/carmen/audio/tune_player.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::carmen;

namespace {

using Writes = std::vector<std::pair<int, int>>;

// Each with a feedback of twice its number; the first's modulator is heard too.
AdLib::Instruments makeInstruments() {
    AdLib::Instruments all{};
    for (size_t i = 0; i < all.size(); ++i)
        all[i] = {{0x21, 0x50, 0xf1, 0x72, 1}, {0x22, 0x84, 0xf3, 0x74, 2}, uint8_t(i * 2), 0};
    all[0].feedback = 1;
    return all;
}

audio::MidiEvent message(int status, int data1, int data2 = 0, uint32_t tick = 0, uint16_t track = 0) {
    audio::MidiEvent event;
    event.tick = tick;
    event.status = uint8_t(status);
    event.data1 = uint8_t(data1);
    event.data2 = uint8_t(data2);
    event.track = track;
    return event;
}

// The driver, and what it has written since last asked.
struct Driver {
    Writes writes;
    AdLib adlib{makeInstruments(), [this](uint8_t reg, uint8_t value) { writes.emplace_back(reg, value); }};

    Writes after(const audio::MidiEvent &event) {
        writes.clear();
        adlib.message(event);
        return writes;
    }
    // Which voice a note goes to, or -1 if to none.
    int voiceOf(int channel, int key) {
        const Writes made = after(message(0x90 | channel, key, 100));
        return made.empty() ? -1 : made.back().first - 0xb0;
    }
};

void testNotes() {
    Driver d;
    CHECK(d.writes.size() == 3 + 18 && d.writes[0] == std::pair(0x01, 0) && d.writes[2] == std::pair(0x01, 0x20));

    // Channel 1 has instrument 1 till it's told otherwise. Key 60 is the 6th of the third octave from 31. At this
    // velocity the carrier's level is (4 + 64) x 225 / 261 - 64, or 0 at least.
    CHECK((d.after(message(0x91, 60, 100)) == Writes{{0xc0, 2},
                                                     {0x20, 0x21},
                                                     {0x40, 0x50},
                                                     {0x60, 0xf1},
                                                     {0x80, 0x72},
                                                     {0xe0, 1},
                                                     {0x23, 0x22},
                                                     {0x43, 0x80},
                                                     {0x63, 0xf3},
                                                     {0x83, 0x74},
                                                     {0xe3, 2},
                                                     {0xa0, 0xab},
                                                     {0xb0, 0x20 | 2 << 2 | 2}}));
    // Quieter: (4 + 64) x 225 / 171 - 64 for the carrier, and so for the modulator if it's heard.
    d.after(message(0xc1, 0));
    const Writes soft = d.after(message(0x91, 31, 10));
    CHECK(soft.size() == 13 && soft[2] == std::pair(0x41, 0x40 | ((0x10 + 64) * 225 / 171 - 64)));
    CHECK(soft[7] == std::pair(0x44, 0x80 | (68 * 225 / 171 - 64)));
    CHECK(soft[11] == std::pair(0xa1, 0x00) && soft[12] == std::pair(0xb1, 0x20 | 2));
    // Below the first octave it has, a key is brought up into it.
    CHECK(d.after(message(0x91, 7, 100)).back() == std::pair(0xb2, 0x20 | 2));

    // Let go of, by either message; and what the driver doesn't know.
    CHECK((d.after(message(0x81, 60)) == Writes{{0xb0, 2 << 2 | 2}}));
    CHECK((d.after(message(0x91, 31, 0)) == Writes{{0xb1, 2}}));
    CHECK(d.after(message(0x81, 60)).empty() && d.after(message(0x82, 7)).empty());
    for (const int status : {0xa0, 0xb0, 0xd0, 0xe0})
        CHECK(d.after(message(status, 7, 100)).empty());
    d.after(message(0xc1, 12)); // there's none, so it keeps the one it has
    CHECK(d.after(message(0x91, 60, 100)).front() == std::pair(0xc3, 1));
}

void testVoices() {
    Driver d;
    for (int i = 0; i < 9; ++i)
        CHECK(d.voiceOf(0, 40 + i) == i);
    CHECK(d.voiceOf(0, 60) == -1);
    // The one that was refused has moved the search on by one, from the first to the second.
    d.after(message(0x80, 40));
    d.after(message(0x80, 41));
    CHECK(d.voiceOf(0, 60) == 1 && d.voiceOf(0, 61) == 0);
    // Of two voices with one key, the first is let go of; and it starts over from where it was, after a reset too.
    d.adlib.reset();
    CHECK(d.voiceOf(0, 60) == 3 && d.voiceOf(0, 60) == 4);
    CHECK(d.after(message(0x80, 60)).front().first == 0xb3);
}

void testExclusive() {
    Driver d;
    const auto tell = [&](std::vector<uint8_t> data) { d.adlib.message(audio::MidiExclusive{0, 0, std::move(data)}); };
    tell({0, 0, 0x34, 1, 0, 12, 0xf7}); // an octave up
    CHECK(d.after(message(0x90, 60, 100)).back().second == (0x20 | 3 << 2 | 2));
    tell({0, 0, 0x34, 1, 1, 5, 0xf7}); // channel 5 off
    CHECK(d.voiceOf(5, 60) == -1 && d.voiceOf(4, 60) >= 0);
    tell({0, 0, 0x34, 1, 2, 5, 0xf7});
    CHECK(d.voiceOf(5, 60) >= 0);
    tell({0, 0, 0x34, 2, 1, 5, 0xf7}); // for another card
    tell({0, 0, 0x34, 1});
    CHECK(d.voiceOf(5, 60) >= 0);
    d.adlib.reset();
    CHECK(d.after(message(0x90, 60, 100)).back().second == (0x20 | 2 << 2 | 2));
}

void testVolume() {
    Driver d;
    d.after(message(0x90, 60, 100)); // whose modulator is heard
    d.after(message(0x91, 60, 100)); // whose isn't
    d.writes.clear();
    d.adlib.setVolume(0);
    for (const auto &[reg, level] : Writes{{0x43, 0x80 | 0x3f}, {0x40, 0x40 | 0x3f}, {0x44, 0x80 | 0x3f}})
        CHECK(std::ranges::count(d.writes, std::pair(reg, level)) == 1);
    CHECK(std::ranges::none_of(d.writes, [](const auto &write) { return write.first == 0x41; }));
    CHECK(d.voiceOf(0, 62) == -1); // new notes aren't played, but those there can be let go of
    CHECK(!d.after(message(0x80, 60)).empty());
    d.writes.clear();
    d.adlib.setVolume(AdLib::kLoudest);
    CHECK(d.writes.empty() && d.voiceOf(0, 62) >= 0);
}

audio::MidiFile makeFile(std::vector<audio::MidiEvent> events, uint32_t ticks, uint32_t tempo) {
    audio::MidiFile file;
    file.ticksPerQuarter = 480;
    file.tempos = {{0, 0, tempo / 1e6 / 480}};
    file.events = std::move(events);
    file.ticks = ticks;
    file.seconds = file.secondsAt(ticks);
    return file;
}

// What a tune writes, and when in milliseconds.
std::vector<std::pair<double, int>> play(const audio::MidiFile &tune, double seconds, bool repeats = false) {
    std::vector<std::pair<double, int>> writes;
    constexpr int kStep = 100;
    int64_t counts = 0;
    TunePlayer player(makeInstruments(), [&](uint8_t reg, uint8_t) {
        writes.emplace_back(double(counts) * 1000 / TunePlayer::kTimer, int(reg));
    });
    player.run(TunePlayer::kTimer);
    writes.clear();
    player.play(tune, repeats);
    for (; double(counts) < seconds * TunePlayer::kTimer; counts += kStep)
        player.run(kStep);
    return writes;
}

void testTempo() {
    // 480,000 microseconds are 07 53 00 in the file, and the original takes them for 07 00 53: 458,835.
    CHECK(std::abs(TunePlayer::length(makeFile({}, 4800, 480000)) - 4.588) < 0.02);
    CHECK(std::abs(TunePlayer::length(makeFile({}, 4800, 0x070707)) - 4.606) < 0.02);
    // To its end, and over again if it repeats.
    const audio::MidiFile tune = makeFile({message(0x90, 60, 100), message(0x80, 60, 0, 240)}, 480, 0x070707);
    const auto count = [](const auto &writes, int reg) {
        return std::ranges::count(writes, reg, [](const auto &write) { return write.second; });
    };
    // Once through takes 0.46 s, and each time the note goes to the next voice.
    CHECK(count(play(tune, 0.9), 0xc0) == 1 && count(play(tune, 0.9), 0xc1) == 0);
    CHECK(count(play(tune, 0.9, true), 0xc0) == 1 && count(play(tune, 0.9, true), 0xc1) == 1);
}

void testTiming() {
    // Each write takes the driver 252 of the timer's counts, or 0.21 ms: a chord isn't quite at once.
    std::vector<audio::MidiEvent> chord;
    for (int i = 0; i < 9; ++i)
        chord.push_back(message(0x90, 40 + i, 100));
    const auto writes = play(makeFile(chord, 480, 0x070707), 0.4);
    CHECK(writes.size() == 18 + 9 * 13);
    CHECK(std::abs(writes.back().first - 134 * 252 * 1000.0 / TunePlayer::kTimer) < 0.2);

    // While it's at one the timer's interrupts are lost, all but the last, so the tune falls behind.
    const auto last = [](std::vector<audio::MidiEvent> events) {
        events.push_back(message(0x90, 90, 100, 240));
        events.push_back(message(0x80, 90, 0, 250));
        return play(makeFile(std::move(events), 480, 0x070707), 0.45).back().first;
    };
    std::vector<audio::MidiEvent> later;
    for (int i = 0; i < 8; ++i)
        later.push_back(message(0x90, 40 + i, 100, 48));
    const double behind = last(later) - last({});
    CHECK(behind > 14 && behind < 24);

    // By the first interrupt four ticks have gone by, and the first track's are all sent before the second's.
    const auto order =
        play(makeFile({message(0x81, 1, 0, 1, 1), message(0x91, 60, 100, 2, 1), message(0x90, 60, 100, 4, 0)}, 480,
                      0x070707),
             0.1);
    CHECK(order.size() == 18 + 26 && order[18].second == 0xc0 && order[18 + 13].second == 0xc1);
}

void testCard() {
    constexpr int kRate = 22050;
    FMCard card(makeInstruments(), kRate);
    const auto loudest = [&](double seconds) {
        std::vector<int16_t> out(size_t(seconds * kRate) * 2);
        card.read(out.data(), int(out.size() / 2), kRate);
        int most = 0;
        for (const int16_t sample : out)
            most = std::max(most, std::abs(int(sample)));
        return most;
    };
    CHECK(loudest(0.1) == 0);
    const audio::MidiFile tune = makeFile({message(0x90, 60, 100)}, 480, 0x070707);
    card.play(tune, true);
    CHECK(loudest(0.2) > 1000);
    CHECK(loudest(3) > 1000 && loudest(0.4) > 1000);
    // It fades once it's stopped, and is silent in the end.
    card.stop();
    loudest(6);
    CHECK(loudest(1) == 0);
    card.play(tune, false);
    card.setVolume(0);
    loudest(0.05);
    CHECK(loudest(0.2) < 100);
}

} // namespace

static const test::Suite kSuite("carmen.unit.tunes",
                                {{"notes", [](const std::filesystem::path &) { testNotes(); }},
                                 {"voices", [](const std::filesystem::path &) { testVoices(); }},
                                 {"exclusive messages", [](const std::filesystem::path &) { testExclusive(); }},
                                 {"volume", [](const std::filesystem::path &) { testVolume(); }},
                                 {"tempo", [](const std::filesystem::path &) { testTempo(); }},
                                 {"timing", [](const std::filesystem::path &) { testTiming(); }},
                                 {"card", [](const std::filesystem::path &) { testCard(); }}});
