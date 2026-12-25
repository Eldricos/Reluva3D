// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The PC speaker (audio/pc_speaker.h).
//
//   reluva-tests common.unit.pc_speaker

#include "audio/pc_speaker.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

using namespace reluva;

namespace {

// Clocks to a step, and samples a second, that make a sample some 16 clocks long.
constexpr uint32_t kStep = 1600;
constexpr int kRate = int(audio::kPcTimerClock / 16);

// How often a sound goes from below nothing to above it.
size_t rises(const audio::Sound &sound, size_t from, size_t to) {
    size_t count = 0;
    for (size_t i = std::max<size_t>(from, 1); i < std::min(to, sound.samples.size()); ++i)
        count += sound.samples[i - 1] <= 0 && sound.samples[i] > 0;
    return count;
}

void testNotes() {
    const audio::Sound sound = audio::speakerSound(std::vector<uint16_t>{160, 0, 320}, {kStep, true}, kRate);
    CHECK(sound.rate == kRate && sound.channels == 1);
    CHECK(sound.samples.size() == 299); // a sample is a little more than 16 clocks
    CHECK(rises(sound, 0, 100) >= 9 && rises(sound, 0, 100) <= 10);
    CHECK(std::all_of(sound.samples.begin() + 101, sound.samples.begin() + 199, [](int16_t s) { return s == 0; }));
    CHECK(rises(sound, 195, 300) >= 5 && rises(sound, 195, 300) <= 6);
    CHECK(sound.samples[2] > 0 && sound.samples[7] == -sound.samples[2]);
}

void testRestarts() {
    // A note longer than its step: it goes on, or never gets past its first half.
    const std::vector<uint16_t> low(8, uint16_t(kStep * 2 + 400));
    const audio::Sound on = audio::speakerSound(low, {kStep, false}, kRate);
    const audio::Sound over = audio::speakerSound(low, {kStep, true}, kRate);
    const auto below = [](int16_t s) { return s < 0; };
    CHECK(std::any_of(on.samples.begin(), on.samples.end(), below));
    CHECK(std::none_of(over.samples.begin(), over.samples.end(), below));
}

void testHighNotes() {
    // One too high for the samples is nearly nothing, not a lower one.
    const audio::Sound high = audio::speakerSound(std::vector<uint16_t>(10, 2), {kStep, true}, 8000);
    CHECK(!high.samples.empty());
    CHECK(std::all_of(high.samples.begin(), high.samples.end(), [](int16_t s) { return s > -200 && s < 200; }));
    CHECK(audio::speakerSound({}, {kStep, true}, 8000).samples.empty());
    CHECK(audio::speakerSound(std::vector<uint16_t>{100}, {0, true}, 8000).samples.empty());
    CHECK(audio::speakerSound(std::vector<uint16_t>{100}, {kStep, true}, 0).samples.empty());
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.pc_speaker",
                                        {
                                            {"notes", [](const std::filesystem::path &) { testNotes(); }},
                                            {"restarts", [](const std::filesystem::path &) { testRestarts(); }},
                                            {"high notes", [](const std::filesystem::path &) { testHighNotes(); }},
                                        });
