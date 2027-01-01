// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// PC-speaker sounds (audio/speaker.h): the steps as text, each tick's tone,
// the square wave rendered tick for tick, and the one voice's priorities.
//
//   reluva-tests common.unit.speaker

#include "audio/mixer.h"
#include "audio/speaker.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::audio;

namespace {

void testText() {
    std::vector<SpeakerStep> steps;
    CHECK(!parseSpeakerSteps("  440x4 300-900x12\t0x2 ", steps));
    CHECK((steps == std::vector<SpeakerStep>{{440, 440, 4}, {300, 900, 12}, {0, 0, 2}}));
    CHECK(formatSpeakerSteps(steps) == "440x4 300-900x12 0x2");
    std::vector<SpeakerStep> back;
    CHECK(!parseSpeakerSteps(formatSpeakerSteps(steps), back) && back == steps);
    // What's wrong names the step; `steps` is left as it was.
    for (const char *bad : {"440", "x4", "440x", "440x0", "a440x4", "440-x3", "18x4", "20001x2", "0-300x2", "300-0x2",
                            "-5x2", "440x1001", "", "   "}) {
        const Error e = parseSpeakerSteps(bad, steps);
        CHECK(e);
        if (*bad && *bad != ' ')
            CHECK(e.message.find(bad) != std::string::npos);
    }
    CHECK(steps.size() == 3);
    CHECK(parseSpeakerSteps("440x1000 440x1000 440x1000 440x1000 440x1", steps));
    CHECK(!parseSpeakerSteps("440x1000 440x1000 440x1000 440x1000", steps));
}

void testTones() {
    // A sweep goes by whole hertz and ends at its `to`; one tick is its `from`.
    CHECK((speakerTones({{100, 400, 4}, {0, 0, 2}, {900, 100, 1}, {500, 600, 3}}) ==
           std::vector<int>{100, 200, 300, 400, 0, 0, 900, 500, 550, 600}));
}

void testRender() {
    // 14000 frames a second, 140 ticks: 100 frames a tick.
    const Sound s = renderSpeaker({{1000, 1000, 2}, {0, 0, 1}, {500, 500, 1}}, 14000);
    CHECK(s.rate == 14000 && s.channels == 1 && s.samples.size() == 400);
    // 1000 Hz is the clock over 1193: a period of 14.0 frames, high while in its first half.
    for (int i = 0; i < 7; ++i)
        CHECK(s.samples[size_t(i)] == 5000);
    CHECK(s.samples[7] == -5000);
    int highs = 0;
    bool levels = true;
    for (size_t i = 0; i < 200; ++i) {
        highs += s.samples[i] > 0 ? 1 : 0;
        levels = levels && (s.samples[i] == 5000 || s.samples[i] == -5000);
    }
    // 14.3 periods, each 7 frames high, and 4 of the 15th's.
    CHECK(levels && highs == 102);
    // Off for the tick between, then on with the wave where it was.
    bool off = true;
    for (size_t i = 200; i < 300; ++i)
        off = off && s.samples[i] == 0;
    CHECK(off && (s.samples[300] == 5000 || s.samples[300] == -5000));

    // Frames by ticks at rates that don't divide: tick n starts at frame n * rate / 140.
    CHECK(renderSpeaker({{440, 440, 1}}, 48000).samples.size() == 342);
    CHECK(renderSpeaker({{440, 440, 7}}, 48000).samples.size() == 2400);
    CHECK(renderSpeaker({{440, 440, 3}, {0, 0, 4}}, 44100).samples.size() == 7 * 315);
    SpeakerVoicing slower;
    slower.tickRate = 100;
    slower.amplitude = 1200;
    const Sound t = renderSpeaker({{300, 300, 3}}, 22050, slower);
    CHECK(t.samples.size() == 661 && t.samples[0] == 1200);
    // The same each time.
    CHECK(renderSpeaker({{200, 2000, 30}, {70, 70, 5}}, 44100).samples ==
          renderSpeaker({{200, 2000, 30}, {70, 70, 5}}, 44100).samples);

    // The low-pass softens each edge and never passes the amplitude; a long half-period settles at it.
    SpeakerVoicing soft;
    soft.lowPassHz = 6000;
    const Sound l = renderSpeaker({{50, 50, 10}}, 44100, soft);
    CHECK(l.samples.size() == 3150);
    CHECK(l.samples[0] > 0 && l.samples[0] < 5000 && l.samples[1] > l.samples[0]);
    bool within = true;
    for (const int16_t v : l.samples)
        within = within && v <= 5000 && v >= -5000;
    CHECK(within && l.samples[200] >= 4990);
}

void testVoice() {
    Mixer mixer(14000);
    SpeakerVoice voice(&mixer);
    const auto made = [](int ticks) { return std::make_shared<Sound>(renderSpeaker({{800, 800, ticks}}, 14000)); };
    const auto big = made(10);
    const auto small = made(2);
    CHECK(!voice.sounding());
    CHECK(voice.play(big, 2) && voice.sounding() && voice.priority() == 2);
    // A lesser sound doesn't cut it; an equal or greater one does.
    CHECK(!voice.play(small, 1) && voice.priority() == 2);
    CHECK(voice.play(made(10), 2));
    CHECK(voice.play(big, 3) && voice.priority() == 3);
    std::vector<int16_t> out(2 * 500);
    mixer.mix(out.data(), 500);
    CHECK(voice.sounding() && !voice.play(small, 0));
    // Once it's done, anything plays.
    for (int i = 0; i < 3; ++i)
        mixer.mix(out.data(), 500);
    CHECK(!voice.sounding() && voice.play(small, 0) && voice.priority() == 0);
    voice.stop();
    CHECK(!voice.sounding());
    CHECK(!voice.play(std::make_shared<Sound>(), 3));
    SpeakerVoice none(nullptr);
    CHECK(!none.play(big, 3) && !none.sounding());
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.speaker",
                                        {
                                            {"steps as text", [](const std::filesystem::path &) { testText(); }},
                                            {"tones", [](const std::filesystem::path &) { testTones(); }},
                                            {"render", [](const std::filesystem::path &) { testRender(); }},
                                            {"one voice", [](const std::filesystem::path &) { testVoice(); }},
                                        });
