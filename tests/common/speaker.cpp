// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The PC speaker (src/emulation/pc/speaker.cpp) on the timer's counter 2,
// written as a program writes its ports: a tone at its pitch, a tone the
// speaker's bit keeps off, and a wave made by port 61h's bit alone.
//
//   reluva-tests common.unit.speaker

#include "emulation/pc/clock.h"
#include "emulation/pc/pit.h"
#include "emulation/pc/speaker.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstdlib>
#include <vector>

namespace {

using namespace reluva;

struct Speaker {
    pc::Scheduler scheduler;
    pc::Pit pit{scheduler};
    pc::Speaker speaker{scheduler, pit};

    void tone(uint16_t count, uint8_t portB) {
        pit.out(0x43, 0xb6); // counter 2, low then high, mode 3
        pit.out(0x42, uint8_t(count));
        pit.out(0x42, uint8_t(count >> 8));
        pit.out(0x61, portB);
    }
    std::vector<int16_t> after(double seconds) {
        scheduler.advanceTo(scheduler.now() + uint64_t(seconds * double(pc::kClockRate)));
        std::vector<int16_t> out;
        speaker.produce(out);
        return out;
    }
};

// Times the sound crosses from below 0 to above it.
int rises(const std::vector<int16_t> &s) {
    int n = 0;
    for (size_t i = 1; i < s.size(); ++i)
        n += s[i - 1] < 0 && s[i] >= 0;
    return n;
}

int loudest(const std::vector<int16_t> &s, size_t from = 0) {
    int most = 0;
    for (size_t i = from; i < s.size(); ++i)
        most = std::max(most, std::abs(int(s[i])));
    return most;
}

// 440 Hz as a program sets it, 1193182 / 2712, for a second: 440 rises
// and as many frames as the rate.
void testTone() {
    Speaker s;
    s.tone(2712, 0x03);
    const std::vector<int16_t> a = s.after(1.0);
    CHECK(a.size() >= pc::Speaker::kRate - 1 && a.size() <= pc::Speaker::kRate + 1);
    CHECK(rises(a) >= 438 && rises(a) <= 441);
    CHECK(loudest(a) > 4000);
    // Off: the level falls to nothing.
    s.pit.out(0x61, 0x00);
    const std::vector<int16_t> b = s.after(0.5);
    CHECK(loudest(b, b.size() / 2) < 64);
}

// The gate on but the speaker's bit off, or neither: silent.
void testSilent() {
    Speaker s;
    s.tone(1193, 0x01);
    CHECK(loudest(s.after(0.5)) == 0);
    s.pit.out(0x61, 0x00);
    CHECK(loudest(s.after(0.5)) == 0);
}

// The gate off, counter 2's output held high, a program toggling the
// speaker's bit itself 200 times a second: 100 rises.
void testToggled() {
    Speaker s;
    s.tone(2, 0x00);
    std::vector<int16_t> all;
    for (int i = 0; i < 200; ++i) {
        s.pit.out(0x61, i & 1 ? 0x00 : 0x02);
        const std::vector<int16_t> part = s.after(0.005);
        all.insert(all.end(), part.begin(), part.end());
    }
    CHECK(rises(all) >= 99 && rises(all) <= 100);
}

// A tone far above what the rate holds comes out as its average, but for
// the part of a period at a frame's end: under a sixteenth of a heard one.
void testAboveTheRate() {
    Speaker s;
    s.tone(4, 0x03); // 298 kHz
    const std::vector<int16_t> a = s.after(0.5);
    CHECK(loudest(a, a.size() / 2) < 512);
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.speaker", {
                                      {"tone", [](const std::filesystem::path &) { testTone(); }},
                                      {"silent", [](const std::filesystem::path &) { testSilent(); }},
                                      {"toggled", [](const std::filesystem::path &) { testToggled(); }},
                                      {"above the rate", [](const std::filesystem::path &) { testAboveTheRate(); }},
                                  });
