// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// iMUSE's way of playing music (src/audio/imuse.h): tracks, jumps and
// hooks, lasting notes, volumes and fades, on files built here. Run with
//   reluva-tests common.unit.imuse

#include "audio/imuse.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

using namespace reluva::audio;

namespace {

using Bytes = std::vector<uint8_t>;
using Event = MidiTrack::Event;

constexpr uint32_t kQuarter = 480;
constexpr uint32_t kMeasure = 4 * kQuarter;
constexpr double kTick = 0.5 / kQuarter; // seconds, at the tempo without one

struct Message {
    double time = 0;
    int status = 0;
    int data1 = 0;
    int data2 = 0;
    bool operator==(const Message &) const = default;
};

Event note(uint32_t tick, int key, int velocity, int channel = 0) {
    return {tick, uint8_t(0x90 | channel), uint8_t(key), uint8_t(velocity), {}};
}

Event control(uint32_t tick, int number, int value, int channel = 0) {
    return {tick, uint8_t(0xb0 | channel), uint8_t(number), uint8_t(value), {}};
}

Event program(uint32_t tick, int number, int channel = 0) {
    return {tick, uint8_t(0xc0 | channel), uint8_t(number), 0, {}};
}

Event jumpTo(uint32_t tick, int id, int track, int measure, int beat = 1, int beatTick = 0, bool sustain = false) {
    return {tick,
            MidiTrack::kSystemExclusive,
            0,
            0,
            {0x7d, 1, uint8_t(id), uint8_t(track), uint8_t(measure >> 7), uint8_t(measure & 127), uint8_t(beat),
             uint8_t(beatTick >> 7), uint8_t(beatTick & 127), uint8_t(sustain), 0xf7}};
}

Event marker(uint32_t tick, const std::string &text) {
    Event out{tick, MidiTrack::kSystemExclusive, 0, 0, {0x7d, 3}};
    out.body.insert(out.body.end(), text.begin(), text.end());
    out.body.insert(out.body.end(), {0, 0xf7});
    return out;
}

std::shared_ptr<MidiTracks> music(std::vector<std::vector<Event>> tracks, uint32_t ticks) {
    auto out = std::make_shared<MidiTracks>();
    out->format = 2;
    out->division = kQuarter;
    for (auto &events : tracks)
        out->tracks.push_back({std::move(events), ticks, false});
    return out;
}

// A sequencer with what it has sent, and when.
struct Player {
    double now = 0;
    std::vector<Message> sent;
    ImuseSequencer sequencer{
        [this](uint8_t status, uint8_t data1, uint8_t data2) { sent.push_back({now, status, data1, data2}); }};

    void pass(double seconds) {
        for (const double end = now + seconds; now < end - 1e-9;) {
            const double step = std::min(end - now, std::max(sequencer.untilNext(), 1e-7));
            now += step;
            sequencer.advance(step);
        }
    }
    void passTicks(double ticks) { pass(ticks * kTick); }
    // The messages since the last call, all or of a kind, their times in ticks.
    std::vector<Message> take(int kind = 0) {
        std::vector<Message> out;
        for (Message m : sent)
            if (!kind || (m.status & 0xf0) == kind) {
                m.time = std::round(m.time / kTick);
                out.push_back(m);
            }
        sent.clear();
        return out;
    }
};

void testNotes() {
    // The first part has no program, so it's the drums; the second has the
    // first channel that's free.
    Player p;
    p.sequencer.start(music({{note(0, 36, 127), control(0, 10, 0), program(0, 5, 1), control(0, 10, 32, 1),
                              note(0, 60, 1, 1), note(240, 60, 0, 1), note(480, 36, 0)}},
                            960));
    p.pass(0.001);
    const std::vector<Message> sent = p.take();
    CHECK(sent.size() == 9);
    CHECK((sent[0] == Message{0, 0xb9, 7, 127} && sent[1] == Message{0, 0x99, 36, 126}));
    CHECK((sent[2] == Message{0, 0xb0, 7, 127} && sent[3] == Message{0, 0xc0, 5, 0}));
    CHECK((sent[7] == Message{0, 0xb0, 10, 32} && sent[8] == Message{0, 0x90, 60, 17}));
    p.passTicks(960);
    CHECK((p.take(0x80) == std::vector<Message>{{240, 0x80, 60, 0}, {480, 0x89, 36, 0}}));
    CHECK(!p.sequencer.playing() && p.sequencer.place().track == 0);
}

void testPedalAndBend() {
    Player p;
    p.sequencer.start(music({{program(0, 5),
                              control(0, 64, 127),
                              note(0, 60, 100),
                              note(100, 60, 0),
                              note(200, 60, 100),
                              note(300, 60, 0),
                              control(400, 64, 0),
                              {500, 0xe0, 0, 0x60, {}},
                              control(600, 16, 12),
                              {650, 0xe0, 0, 0x60, {}},
                              control(700, 16, 13)}},
                            960));
    p.passTicks(450);
    // Held by the pedal, struck again, and let go of with it.
    CHECK((p.take(0x80) == std::vector<Message>{{200, 0x80, 60, 0}, {400, 0x80, 60, 0}}));
    p.passTicks(300);
    // Half way up of 2 semitones, then of 12, on a wheel that reaches 16;
    // another range puts it back, one that's too large changes nothing.
    CHECK((p.take(0xe0) == std::vector<Message>{{500, 0xe0, 0, 0x44}, {600, 0xe0, 0, 0x40}, {650, 0xe0, 0, 0x58}}));

    // With no range at all, it's the volume that's bent: half way to the loudest, and to silence.
    Player q;
    q.sequencer.start(music(
        {{program(0, 5), control(0, 7, 63), control(100, 16, 0), {200, 0xe0, 0, 0x60, {}}, {300, 0xe0, 0, 0x20, {}}}},
        960));
    q.passTicks(10);
    q.sent.clear();
    q.passTicks(400);
    CHECK((q.take(0xb0) == std::vector<Message>{{100, 0xb0, 7, 63}, {200, 0xb0, 7, 95}, {300, 0xb0, 7, 31}}));
    CHECK(q.take(0xe0).empty());
}

void testJumps() {
    // Round the first measure until the hook is set, then to the second track.
    const auto file = music(
        {{program(0, 1), note(0, 60, 100), note(100, 60, 0), jumpTo(kMeasure - 80, 1, 2, 2), jumpTo(kMeasure, 0, 1, 1)},
         {note(0, 70, 100), note(kMeasure, 72, 100), note(kMeasure + 100, 72, 0)}},
        2 * kMeasure);
    Player p;
    p.sequencer.start(file);
    p.passTicks(2 * kMeasure + 50);
    CHECK((p.take(0x90) == std::vector<Message>{{0, 0x90, 60, 102}, {1920, 0x90, 60, 102}, {3840, 0x90, 60, 102}}));
    CHECK(p.sequencer.place().track == 1 && p.sequencer.place().measure == 1 && p.sequencer.place().tick == 50);
    p.sequencer.setHook(1);
    p.passTicks(kMeasure);
    CHECK((p.take(0x90) == std::vector<Message>{{5680, 0x90, 72, 102}}));
    const auto place = p.sequencer.place();
    CHECK(place.track == 2 && place.measure == 2 && place.beat == 1 && place.tick == 130);

    // The hook that keeps a jump from being taken, once.
    p.sequencer.start(file);
    p.sequencer.setHook(0x80);
    p.passTicks(kMeasure + 10);
    CHECK(p.sequencer.place().measure == 2);

    // Places there aren't; and one ahead, past which the track goes on.
    p.sequencer.start(file);
    p.passTicks(10);
    CHECK(!p.sequencer.jump({3, 1, 1, 0}, false) && !p.sequencer.jump({1, 9, 1, 0}, false));
    CHECK(!p.sequencer.jump({1, 0, 1, 0}, false) && !p.sequencer.jump({1, 1, 1, 480}, false));
    CHECK(p.sequencer.place().tick == 10);
    CHECK(p.sequencer.jump({1, 1, 3, 20}, false) && p.sequencer.place().beat == 3 && p.sequencer.place().tick == 20);

    // Two jumps to each other come to an end.
    p.sequencer.start(music({{jumpTo(0, 0, 1, 1)}}, kMeasure));
    p.passTicks(10.5);
    CHECK(p.sequencer.place().tick == 10);
}

void testTempoAndMeasures() {
    // Twice as fast from the second measure, which is of 3 eighths.
    const Event tempo{kMeasure, MidiTrack::kMeta, MidiTrack::kTempo, 0, {0x03, 0xd0, 0x90}};
    const Event signature{kMeasure, MidiTrack::kMeta, MidiTrack::kTimeSignature, 0, {3, 3, 24, 8}};
    Player p;
    p.sequencer.start(music({{tempo, signature}}, 4 * kMeasure));
    p.passTicks(kMeasure + 500);
    auto place = p.sequencer.place();
    CHECK(place.measure == 3 && place.beat == 2 && std::abs(place.tick - 40) <= 1);
    // Both are found on the way to a place ahead, and stay on the way back.
    p.sequencer.start(music({{tempo, signature}}, 4 * kMeasure));
    CHECK(p.sequencer.jump({1, 3, 1, 0}, false));
    p.passTicks(100);
    place = p.sequencer.place();
    CHECK(place.measure == 3 && place.beat == 1 && std::abs(place.tick - 200) <= 1);
    CHECK(p.sequencer.jump({1, 1, 3, 0}, false));
    p.passTicks(130);
    place = p.sequencer.place();
    CHECK(place.measure == 2 && place.beat == 1 && std::abs(place.tick - 20) <= 1);
}

void testLastingNotes() {
    // One ends 400 after the jump, one isn't ended, and one is struck again
    // 100 after it.
    const auto file = music({{program(0, 1), note(0, 60, 100), note(0, 62, 100), note(0, 64, 100),
                              jumpTo(100, 0, 2, 1, 1, 0, true), note(500, 60, 0), note(700, 64, 0)},
                             {note(50, 60, 0), note(100, 64, 100), note(200, 64, 0)}},
                            kMeasure);
    Player p;
    p.sequencer.start(file);
    p.passTicks(kMeasure);
    const std::vector<Message> ends = p.take(0x80);
    CHECK(
        (ends == std::vector<Message>{{100, 0x80, 62, 0}, {190, 0x80, 64, 0}, {300, 0x80, 64, 0}, {500, 0x80, 60, 0}}));
    // Without, all end at once.
    p.sequencer.start(file);
    p.passTicks(50);
    p.take();
    CHECK(p.sequencer.jump({2, 1, 1, 60}, false) && p.take(0x80).size() == 3);
}

// However time is cut up, a loop with a note over its end goes on and on,
// even where what's left of the note is less than the clock can add.
// Twelve notes sound at once. Which one a further note takes the place of.
void testCrowding() {
    std::vector<Event> events = {program(0, 0, 0),     program(0, 0, 1),     program(0, 0, 2),
                                 control(0, 18, 5, 0), control(0, 18, 9, 2), note(0, 100, 1, 0)};
    for (int key = 40; key < 51; ++key)
        events.push_back(note(0, key, 1, 1));
    events.push_back(note(10, 51, 1, 1));  // its own part's oldest
    events.push_back(note(20, 101, 1, 0)); // the oldest of the part with more than one
    events.push_back(note(30, 102, 1, 2)); // of two such parts, the less important one's
    events.push_back(note(40, 40, 0, 1));  // it has given way already
    Player p;
    p.sequencer.start(music({events}, 100));
    p.passTicks(5);
    CHECK(p.take(0x90).size() == 12);
    p.passTicks(50);
    CHECK((p.take(0x80) == std::vector<Message>{{10, 0x81, 40, 0}, {20, 0x81, 41, 0}, {30, 0x81, 42, 0}}));
    p.passTicks(50);
    CHECK(p.take(0x80).size() == 12);

    // Parts with one note each keep it from a less important part.
    events.clear();
    for (int channel = 0; channel < 13; ++channel) {
        const int part = channel < 9 ? channel : channel + 1;
        events.push_back(program(0, 0, part));
        events.push_back(control(0, 18, channel < 12 ? 5 : 4, part));
        events.push_back(note(0, 60, 1, part));
    }
    events.push_back(note(10, 60, 0, 13));
    p.sequencer.start(music({events}, 100));
    p.passTicks(5);
    CHECK(p.take(0x90).size() == 12);
    p.passTicks(10);
    CHECK(p.take(0x80).empty());
}

void testUnevenTime() {
    for (const double step : {0.0011, 0.00737, 0.0229}) {
        Player player;
        player.sequencer.setSpeed(1.0114);
        player.sequencer.start(music({{{0, MidiTrack::kMeta, MidiTrack::kTempo, 0, {0x07, 0xd1, 0x57}},
                                       program(0, 1),
                                       note(kMeasure - 7, 60, 100),
                                       jumpTo(kMeasure, 0, 1, 1, 1, 0, true),
                                       note(kMeasure + 101, 60, 0)}},
                                     2 * kMeasure));
        for (double time = 0; time < 200; time += step)
            player.sequencer.advance(step);
        const auto count = [&](int status) { return std::ranges::count(player.sent, status, &Message::status); };
        CHECK(player.sequencer.place().track == 1);
        CHECK(count(0x90) >= 98 && count(0x90) - count(0x80) <= 1);
    }
}

void testVolumes() {
    Player p;
    p.sequencer.start(music({{program(0, 1), control(0, 7, 63), note(0, 60, 100)}}, 100 * kMeasure));
    p.pass(0.001);
    CHECK((p.take(0xb0)[3] == Message{0, 0xb0, 7, 63}));
    // A fade is heard ten times a second, and stops the music at nothing.
    p.sequencer.fade(0, 60);
    p.pass(1.05);
    std::vector<Message> steps = p.take(0xb0);
    CHECK(steps.size() == 9 && steps.front().data2 == 57 && steps.back().data2 == 6);
    CHECK(!p.sequencer.playing());
    // The volume of all music is heard at once, and by what starts later.
    p.sequencer.setVolume(100);
    p.sequencer.start(music({{program(0, 1), note(0, 60, 100)}}, 100 * kMeasure));
    p.pass(0.001);
    steps = p.take(0xb0);
    const auto volume = std::ranges::find(steps, 7, &Message::data1);
    CHECK(volume != steps.end() && volume->data2 == 100);
    p.sequencer.setVolume(64);
    steps = p.take(0xb0);
    CHECK(steps.size() == 1 && steps[0].data1 == 7 && steps[0].data2 == 64);
    // A volume of nothing lets go of the notes.
    p.sequencer.fade(0, 0);
    CHECK(!p.sequencer.playing() && p.take(0x80).size() == 1);
}

void testFade() {
    ImuseFade fade(64);
    CHECK(!fade.running() && fade.value() == 64 && !fade.step());
    fade.start(34, 12);
    int changes = 0;
    for (int i = 0; i < 6; ++i)
        changes += fade.step();
    CHECK(changes == 1 && fade.value() == 49 && fade.running());
    // Another starts from there.
    fade.start(127, 0);
    CHECK(!fade.running() && fade.value() == 127);
}

// A synthesizer that says 1 while a note sounds.
class NoteSynth : public MidiSynth {
public:
    using MidiSynth::MidiSynth;
    void render(float *out, size_t frames, float gain) override {
        for (size_t i = 0; i < frames * 2; ++i)
            out[i] += _notes ? gain : 0;
    }

private:
    void noteOn(int, int, int) override { ++_notes; }
    void noteOff(int, int) override { --_notes; }
    void channelChanged(int) override {}
    void releaseNotes(int) override {}
    void cutNotes(int) override {}
    int _notes = 0;
};

void testHandOver() {
    // One piece strikes a note each quarter; at its marker the other starts, on the same channel.
    const auto first =
        music({{program(0, 5), note(0, 60, 100), marker(kQuarter, "go on"), note(kQuarter, 62, 100),
                marker(kQuarter + 10, "too late"), program(kQuarter + 10, 7, 1), note(2 * kQuarter, 64, 100)}},
              kMeasure);
    const auto second =
        music({{program(0, 6), note(0, 70, 100), program(20, 8, 1), marker(30, "there"), marker(40, "back")},
               {note(5, 72, 100)}},
              kMeasure);
    Player p;
    std::vector<std::string> told;
    p.sequencer.onMarker([&](const std::string &text) {
        told.push_back(text);
        if (text == "go on")
            p.sequencer.handOver(second, 15);
        else if (text == "back")
            CHECK(p.sequencer.jump({2, 1, 1, 0}, true));
    });
    p.sequencer.start(first);
    p.passTicks(kQuarter + 200);
    CHECK((told == std::vector<std::string>{"go on", "there", "back"}));
    CHECK(p.sequencer.place().track == 2);
    const std::vector<Message> sent = p.take();
    const auto sentOf = [&](int kind) {
        std::vector<Message> out;
        std::ranges::copy_if(sent, std::back_inserter(out),
                             [kind](const Message &m) { return (m.status & 0xf0) == kind; });
        return out;
    };
    // The old one's part got a channel of its own, which is the new one's part's too.
    CHECK((sentOf(0xc0) ==
           std::vector<Message>{{0, 0xc0, 5, 0}, {480, 0xc0, 6, 0}, {490, 0xc1, 7, 0}, {500, 0xc1, 8, 0}}));
    CHECK((sentOf(0x90) ==
           std::vector<Message>{{0, 0x90, 60, 102}, {480, 0x90, 62, 102}, {480, 0x90, 70, 102}, {525, 0x90, 72, 102}}));
    // A quarter of a second is 240 of these ticks: the first ends then, before its next note.
    p.passTicks(300);
    CHECK((p.take() == std::vector<Message>{{720, 0x80, 60, 0}, {720, 0x80, 62, 0}}));
    CHECK(p.sequencer.playing());
    p.sequencer.stop();
    CHECK((p.take(0x80) == std::vector<Message>{{980, 0x80, 72, 0}}) && !p.sequencer.playing());
}

void testPlayer() {
    ImusePlayer player([](int rate) { return std::make_unique<NoteSynth>(rate); });
    std::vector<int16_t> out(2000);
    player.read(out.data(), 1000, 1000);
    CHECK(std::ranges::count(out, 0) == 2000);
    // At twice the speed, 480 ticks are a quarter of a second.
    player.setSpeed(2);
    player.start(music({{program(0, 1), note(480, 60, 100), note(960, 60, 0)}}, kMeasure));
    player.read(out.data(), 1000, 1000);
    CHECK(std::ranges::count(out, 32767) == 500 && out[498] == 0 && out[502] == 32767);
    CHECK(!player.playing());
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.imuse",
           {
               {"notes", [](const std::filesystem::path &) { testNotes(); }},
               {"pedal and bend", [](const std::filesystem::path &) { testPedalAndBend(); }},
               {"jumps", [](const std::filesystem::path &) { testJumps(); }},
               {"tempo and measures", [](const std::filesystem::path &) { testTempoAndMeasures(); }},
               {"lasting notes", [](const std::filesystem::path &) { testLastingNotes(); }},
               {"crowding", [](const std::filesystem::path &) { testCrowding(); }},
               {"uneven time", [](const std::filesystem::path &) { testUnevenTime(); }},
               {"volumes", [](const std::filesystem::path &) { testVolumes(); }},
               {"fade", [](const std::filesystem::path &) { testFade(); }},
               {"hand over", [](const std::filesystem::path &) { testHandOver(); }},
               {"player", [](const std::filesystem::path &) { testPlayer(); }},
           });
