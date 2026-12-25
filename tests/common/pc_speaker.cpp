// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The PC speaker (audio/pc_speaker.h) and what BASIC's SOUND and PLAY play
// on it (audio/basic_sound.h).
//
//   reluva-tests common.unit.pc_speaker

#include "audio/basic_sound.h"
#include "audio/pc_speaker.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string_view>
#include <vector>

using namespace reluva;
using audio::BasicSound;
using audio::SpeakerNote;

namespace {

constexpr int kInterrupt = 2048; // clocks

std::vector<SpeakerNote> tune(std::string_view text, bool good = true) {
    BasicSound basic;
    std::vector<SpeakerNote> notes;
    CHECK(!basic.play(text, notes) == good);
    return notes;
}

void testRender() {
    // 100 Hz for a tenth of a second at 8,000 samples a second, then as long a silence.
    const int tenth = audio::kPcTimerClock / 10;
    const std::vector<SpeakerNote> notes{{audio::kPcTimerClock / 100, tenth}, {0, tenth}};
    const audio::Sound sound = audio::renderSpeaker(notes, 8000);
    CHECK(sound.rate == 8000 && sound.channels == 1);
    CHECK(sound.frames() >= 1599 && sound.frames() <= 1600);
    int rises = 0;
    for (size_t i = 1; i < 800; ++i)
        rises += sound.samples[i - 1] < 0 && sound.samples[i] > 0;
    CHECK(rises == 9); // the first cycle starts high
    CHECK(sound.samples[20] == 8192 && sound.samples[60] == -8192);
    CHECK(std::ranges::all_of(sound.samples.begin() + 800, sound.samples.end(), [](int16_t s) { return s == 0; }));

    // Far too high to hear, so next to nothing.
    const std::vector<SpeakerNote> high{{18, tenth}};
    for (const int16_t s : audio::renderSpeaker(high, 8000).samples)
        CHECK(std::abs(s) < 1000);
    CHECK(audio::renderSpeaker({}, 8000).samples.empty());
}

void testSound() {
    const BasicSound basic;
    std::vector<SpeakerNote> notes;
    CHECK(!basic.sound(1000, 1, notes) && !basic.sound(4000, 0.5f, notes) && !basic.sound(40, 0.05f, notes));
    CHECK((notes == std::vector<SpeakerNote>{{1193, 33 * kInterrupt}, {298, 16 * kInterrupt}, {29829, kInterrupt}}));
    notes.clear();
    CHECK((!basic.sound(0, 0.5f, notes) && notes == std::vector<SpeakerNote>{{0, 16 * kInterrupt}}));
    notes.clear();
    CHECK(!basic.sound(440, 0, notes) && !basic.sound(440, 0.01f, notes) && notes.empty());
    CHECK(basic.sound(36, 1, notes) && basic.sound(-1, 1, notes) && basic.sound(40000, 1, notes));
    CHECK(basic.sound(440, -1, notes) && basic.sound(440, 70000, notes) && notes.empty());
}

void testNotes() {
    // A quarter note at 120 a minute is 200 units, an eighth of them silent: 175 and 25, and a half more each.
    CHECK((tune("o2a") == std::vector<SpeakerNote>{{1193180 / 440, 262 * kInterrupt}, {0, 37 * kInterrupt}}));
    CHECK((tune("MS O2 A") == std::vector<SpeakerNote>{{1193180 / 440, 225 * kInterrupt}, {0, 75 * kInterrupt}}));
    CHECK((tune("mlo2a4") == std::vector<SpeakerNote>{{1193180 / 440, 300 * kInterrupt}}));
    // Middle C is octave 2's; the same by its number, by an octave's step, and as its neighbours' sharp and flat.
    const std::vector<SpeakerNote> middleC = tune("mlo2c");
    CHECK(middleC == tune("mln25") && middleC == tune("mlo3<c") && middleC == tune("mlo1>c"));
    CHECK(middleC.size() == 1 && middleC[0].divisor == 1193180 / 262);
    CHECK(tune("mlc#d+g-a#") == tune("mld-e-f+b-"));
    // Lengths, dots and rests.
    CHECK(tune("mll8a") == tune("mla8") && tune("mla8;b") == tune("mla8b"));
    CHECK(tune("mlt60l4a..")[0].clocks == (700 + 350) * kInterrupt);
    CHECK((tune("p4.") == std::vector<SpeakerNote>{{0, 450 * kInterrupt}}) && tune("n0") == tune("p4"));
    CHECK(tune("p0").empty() && tune("a0") == tune("a4"));
    // The octave stays within its seven.
    CHECK(tune("mlo6>>c") == tune("mlo6c") && tune("mlo0<<c") == tune("mlo0c"));
    CHECK(tune("mlo6c")[0].divisor == 1193180 / 4186);
}

void testState() {
    // What one tune sets holds for the next.
    BasicSound basic;
    std::vector<SpeakerNote> notes;
    CHECK(!basic.inBackground());
    CHECK(!basic.play("mbmll64t255o1", notes) && notes.empty() && basic.inBackground());
    CHECK(!basic.play("a", notes) && notes == tune("mll64t255o1a"));
    CHECK(!basic.play("mf", notes) && !basic.inBackground());
}

void testBadTunes() {
    for (const std::string_view text : {"h", "l0", "l65", "l", "t31", "t256", "o7", "n85", "a65", "p65", "m", "mx",
                                        "e#", "b+", "c-", "f-", "xa", "l=a", "3"})
        CHECK(tune(text, false).empty());
    CHECK(tune("mla h", false) == tune("mla")); // what came before it plays
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.pc_speaker",
                                        {
                                            {"samples", [](const std::filesystem::path &) { testRender(); }},
                                            {"SOUND", [](const std::filesystem::path &) { testSound(); }},
                                            {"PLAY", [](const std::filesystem::path &) { testNotes(); }},
                                            {"settings stay", [](const std::filesystem::path &) { testState(); }},
                                            {"bad tunes", [](const std::filesystem::path &) { testBadTunes(); }},
                                        });
