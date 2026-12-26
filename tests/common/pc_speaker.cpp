// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The PC's speaker: its notes, when one takes over from another, and steps
// that come late or all at once.
//
//   reluva-tests common.unit.pc_speaker

#include "audio/pc_speaker.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <vector>

using namespace reluva;
using namespace reluva::audio;

namespace {

constexpr int kStepsPerSecond = 100;
// A sample is ten of the timer chip's clocks, but for a thousandth of one.
constexpr int kRate = PcSpeaker::kClock / 10;
constexpr int kPerStep = kRate / kStepsPerSecond;
constexpr int kLoud = 8000;

/** So many samples of one side, having seen that the other is the same. */
std::vector<int> listen(PcSpeaker &speaker, int frames, int rate = kRate) {
    std::vector<int16_t> both(size_t(frames) * 2);
    speaker.read(both.data(), frames, rate);
    std::vector<int> out;
    for (size_t i = 0; i < both.size(); i += 2) {
        CHECK(both[i] == both[i + 1]);
        out.push_back(both[i]);
    }
    return out;
}

/** How long each stretch of a wave is that stays on one side of 0. */
std::vector<int> halves(const std::vector<int> &wave) {
    std::vector<int> out;
    for (size_t i = 0; i < wave.size(); ++i) {
        if (i == 0 || (wave[i] > 0) != (wave[i - 1] > 0))
            out.push_back(0);
        out.back()++;
    }
    return out;
}

bool isNear(int value, int wanted, int within) {
    return std::abs(value - wanted) <= within;
}

void testNotes() {
    PcSpeaker speaker(kStepsPerSecond);
    CHECK(listen(speaker, kPerStep) == std::vector<int>(kPerStep, 0));
    // High for a hundred samples, then low for as many.
    speaker.step({true, 2000});
    std::vector<int> wave = listen(speaker, kPerStep);
    CHECK(wave.front() == kLoud && wave[50] == kLoud && wave[150] == -kLoud && wave[250] == kLoud);
    for (const int length : halves(wave))
        CHECK(isNear(length, 100, 1) || length < 100);
    CHECK(isNear(int(halves(wave).size()), kPerStep / 100, 1));
    // Off, it's silent.
    speaker.step({false, 2000});
    wave = listen(speaker, kPerStep);
    CHECK(std::count(wave.begin(), wave.end(), 0) >= kPerStep - 1);
    // One that's too high to be heard comes to nearly nothing.
    speaker.step({true, 2});
    wave = listen(speaker, kPerStep - 1);
    CHECK(std::all_of(wave.begin() + 1, wave.end(), [](int level) { return isNear(level, 0, 1); }));
}

// The steps' notes, whatever the output's rate and however much it asks for at once.
void testRates() {
    for (const int rate : {22050, 44100, 48000}) {
        for (const int atOnce : {1, 441, 1000}) {
            constexpr int kDivisor = 1140;
            PcSpeaker speaker(kStepsPerSecond);
            speaker.step({true, kDivisor});
            std::vector<int> wave;
            while (int(wave.size()) < rate) {
                // As the output asks for sound, the game goes on.
                for (int due = int(wave.size()) * kStepsPerSecond / rate;
                     due < int(wave.size() + size_t(atOnce)) * kStepsPerSecond / rate; ++due)
                    speaker.step({true, kDivisor});
                const std::vector<int> more = listen(speaker, atOnce, rate);
                wave.insert(wave.end(), more.begin(), more.end());
            }
            wave.resize(size_t(rate));
            CHECK(isNear(int(halves(wave).size()), 2 * PcSpeaker::kClock / kDivisor, 5));
        }
    }
}

// A new note waits for the half of the wave that's under way, unless the speaker was off between.
void testNextNote() {
    PcSpeaker speaker(kStepsPerSecond);
    listen(speaker, kPerStep * 4); // so that as many steps can wait
    speaker.step({true, 0});
    speaker.step({true, 2000});
    speaker.step({true, 2000});
    speaker.step({true, 2000});
    speaker.step({true, 2000});
    std::vector<int> found = halves(listen(speaker, kPerStep * 4));
    CHECK(isNear(found[0], 3277, 1) && isNear(found[1], 100, 1) && isNear(found[2], 100, 1));
    speaker.step({false, 0});
    speaker.step({true, 0});
    listen(speaker, kPerStep * 3);
    speaker.step({false, 0});
    speaker.step({true, 2000});
    const std::vector<int> wave = listen(speaker, kPerStep * 2);
    const auto start = std::find(wave.begin() + kPerStep / 2, wave.end(), kLoud);
    CHECK(isNear(int(start - wave.begin()), kPerStep, 2));
    CHECK(isNear(halves({start, wave.end()})[0], 100, 1));
}

void testUneven() {
    PcSpeaker speaker(kStepsPerSecond);
    // A step goes on while the next is late, but for a quarter of a second at the most.
    speaker.step({true, 2000});
    const std::vector<int> wave = listen(speaker, kRate);
    CHECK(wave[size_t(kPerStep) * 20] != 0 && wave[size_t(kPerStep) * 25] != 0 && wave[size_t(kPerStep) * 27] == 0);
    CHECK(wave.back() == 0);
    // Many that come at once aren't all heard: only as many as may be late.
    listen(speaker, 1);
    for (int i = 0; i < 100; ++i)
        speaker.step({true, 2000});
    speaker.step({false, 0});
    const std::vector<int> after = listen(speaker, kRate);
    const auto last = std::find(after.begin() + 1, after.end(), 0);
    CHECK(last - after.begin() > kPerStep * 3 && last - after.begin() < kPerStep * 6);
}

// Through a small speaker low notes are weak and all but their edges gone, and very high ones weaker too.
void testSmall() {
    const auto strength = [](int hertz, bool isSmall, int rate) {
        PcSpeaker speaker(kStepsPerSecond, isSmall);
        double sum = 0;
        for (int i = 0; i < kStepsPerSecond / 5; ++i) {
            speaker.step({true, uint16_t(PcSpeaker::kClock / hertz)});
            for (const int level : listen(speaker, rate / kStepsPerSecond, rate))
                sum += i < 2 ? 0 : double(level) * level;
        }
        return std::sqrt(sum / (rate * 0.18));
    };
    for (const int rate : {8000, 22050, 44100, 48000}) {
        CHECK(strength(25, true, rate) < strength(25, false, rate) / 3);
        CHECK(strength(1500, true, rate) > strength(1500, false, rate) * 0.8);
        CHECK(strength(100, true, rate) < strength(500, true, rate));
    }
    CHECK(strength(12000, true, 48000) < strength(12000, false, 48000) / 2);
    // Silent once it's off, and at first.
    PcSpeaker speaker(kStepsPerSecond, true);
    CHECK(listen(speaker, kPerStep) == std::vector<int>(kPerStep, 0));
    speaker.step({true, 2000});
    listen(speaker, kRate);
    CHECK(listen(speaker, kPerStep) == std::vector<int>(kPerStep, 0));
}

} // namespace

static const test::Suite kSuite("common.unit.pc_speaker",
                                {
                                    {"notes", [](const std::filesystem::path &) { testNotes(); }},
                                    {"small", [](const std::filesystem::path &) { testSmall(); }},
                                    {"rates", [](const std::filesystem::path &) { testRates(); }},
                                    {"the next note", [](const std::filesystem::path &) { testNextNote(); }},
                                    {"late and early steps", [](const std::filesystem::path &) { testUneven(); }},
                                });
