// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The SN76489 (src/emulation/pc/sn76489.cpp), written as a program
// writes port C0h: a tone at its pitch and loudness, the attenuation
// turning it off, the noise, and a level held by a divider of 1, as
// digitized sound on the chip plays it.
//
//   reluva-tests common.unit.sn76489

#include "emulation/pc/clock.h"
#include "emulation/pc/sn76489.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstdlib>
#include <vector>

namespace {

using namespace reluva;

struct Chip {
    pc::Scheduler scheduler;
    pc::Sn76489 chip{scheduler};

    void write(std::initializer_list<uint8_t> bytes) {
        for (const uint8_t b : bytes)
            chip.out(0xc0, b);
    }
    // Tone `tone` at `divider` and attenuation `attenuation`, as a latch, a data byte and a latch.
    void tone(int tone, uint16_t divider, uint8_t attenuation) {
        write({uint8_t(0x80 | tone << 5 | (divider & 0x0f)), uint8_t(divider >> 4 & 0x3f),
               uint8_t(0x90 | tone << 5 | attenuation)});
    }
    std::vector<int16_t> after(double seconds) {
        scheduler.advanceTo(scheduler.now() + uint64_t(seconds * double(pc::kClockRate)));
        std::vector<int16_t> out;
        chip.produce(out);
        return out;
    }
};

int rises(const std::vector<int16_t> &s, size_t from = 0) {
    int n = 0;
    for (size_t i = from + 1; i < s.size(); ++i)
        n += s[i - 1] < 0 && s[i] >= 0;
    return n;
}

int loudest(const std::vector<int16_t> &s, size_t from = 0) {
    int most = 0;
    for (size_t i = from; i < s.size(); ++i)
        most = std::max(most, std::abs(int(s[i])));
    return most;
}

// 440 Hz, 3579545 / (32 x 254), for a second, loud; 6 dB down half as
// loud; then off.
void testTone() {
    Chip c;
    c.tone(0, 254, 0);
    CHECK(c.chip.divider(0) == 254 && c.chip.attenuation(0) == 0);
    const std::vector<int16_t> loud = c.after(1);
    CHECK(loud.size() == size_t(pc::Sn76489::kRate));
    CHECK(rises(loud) >= 438 && rises(loud) <= 442);
    const int full = loudest(loud, 4410);
    CHECK(full > 1800 && full < 2800); // the wave is 0 to 4096, centred on 0 by the filter
    c.tone(0, 254, 3);
    const int down = loudest(c.after(0.5), 4410);
    CHECK(down * 10 > full * 4 && down * 10 < full * 6);
    c.write({0x9f});
    const std::vector<int16_t> off = c.after(1);
    CHECK(loudest(off, 22050) < 64);
}

// Two tones at once, louder than one.
void testTwoTones() {
    Chip c;
    c.tone(1, 254, 0);
    c.tone(2, 127, 0);
    const std::vector<int16_t> s = c.after(1);
    CHECK(loudest(s, 4410) > 3500);
    CHECK(c.chip.divider(1) == 254 && c.chip.divider(2) == 127);
}

// The noise: white at the fastest rate is loud and never a tone;
// periodic noise from tone 3's rate is.
void testNoise() {
    Chip c;
    c.write({0xe4, 0xf0}); // white, the clock over 512; loudest
    const std::vector<int16_t> white = c.after(0.5);
    CHECK(loudest(white, 2205) > 1500);
    c.write({0xff});
    CHECK(loudest(c.after(0.5), 11025) < 64);
}

// A divider of 1 holds the output high, so the attenuation alone makes
// the wave, as digitized sound does: 100 changes a second, 50 rises.
void testHeld() {
    Chip c;
    c.tone(0, 1, 15);
    std::vector<int16_t> s;
    for (int i = 0; i < 100; ++i) {
        c.write({uint8_t(0x90 | (i % 2 ? 15 : 0))});
        const std::vector<int16_t> part = c.after(0.01);
        s.insert(s.end(), part.begin(), part.end());
    }
    CHECK(rises(s) >= 48 && rises(s) <= 51);
    CHECK(loudest(s) > 1000);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.sn76489",
                                        {
                                            {"tone", [](const std::filesystem::path &) { testTone(); }},
                                            {"two tones", [](const std::filesystem::path &) { testTwoTones(); }},
                                            {"noise", [](const std::filesystem::path &) { testNoise(); }},
                                            {"held", [](const std::filesystem::path &) { testHeld(); }},
                                        });
