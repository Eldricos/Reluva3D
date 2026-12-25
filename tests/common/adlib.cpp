// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// An AdLib's chip, by its registers (audio/adlib.h).
//
//   reluva-tests common.unit.adlib

#include "audio/adlib.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

constexpr int kRate = 22050;

std::vector<int16_t> listen(audio::AdLib &chip, size_t count) {
    std::vector<int16_t> samples(count);
    chip.read(samples.data(), samples.size());
    return samples;
}

int loudest(const std::vector<int16_t> &samples) {
    int most = 0;
    for (const int16_t sample : samples)
        most = std::max(most, std::abs(int(sample)));
    return most;
}

size_t rises(const std::vector<int16_t> &samples) {
    size_t count = 0;
    for (size_t i = 1; i < samples.size(); ++i)
        count += samples[i - 1] <= 0 && samples[i] > 0;
    return count;
}

void testVoice() {
    audio::AdLib chip(kRate);
    CHECK(chip.rate() == kRate);
    CHECK(loudest(listen(chip, 1000)) == 0);
    // The first voice's second operator alone, a plain wave that holds: A, 440 Hz.
    for (const auto &[reg, value] : {std::pair(0x23, 0x21), {0x40, 0x3f}, {0x43, 0x00}, {0x63, 0xf0}, {0x83, 0x0f}})
        chip.write(uint8_t(reg), uint8_t(value));
    chip.write(0xa0, 0x44);
    chip.write(0xb0, 0x32); // the key, octave 4 and the frequency's top bits: 580
    const std::vector<int16_t> note = listen(chip, kRate);
    CHECK(loudest(note) > 2000);
    CHECK(rises(note) >= 435 && rises(note) <= 445);
    chip.write(0xb0, 0x12);
    CHECK(loudest(listen(chip, kRate)) > 0); // it fades
    CHECK(loudest(listen(chip, 1000)) < 100);
}

void testPressedAgain() {
    // One that fades while it's held.
    audio::AdLib chip(kRate);
    for (const auto &[reg, value] : {std::pair(0x23, 0x01), {0x40, 0x3f}, {0x43, 0x00}, {0x63, 0xf8}, {0x83, 0xff}})
        chip.write(uint8_t(reg), uint8_t(value));
    chip.write(0xa0, 0x44);
    chip.write(0xb0, 0x32);
    CHECK(loudest(listen(chip, kRate)) > 2000);
    CHECK(loudest(listen(chip, 1000)) < 100);
    chip.write(0xb0, 0x32); // still held: nothing new
    CHECK(loudest(listen(chip, 1000)) < 100);
    // Let go and pressed again before a sample's made.
    chip.write(0xb0, 0x12);
    chip.write(0xb0, 0x32);
    CHECK(loudest(listen(chip, 1000)) > 2000);
}

void testSame() {
    // What's read a little at a time is what's read at once.
    audio::AdLib once(kRate);
    audio::AdLib parts(kRate);
    for (audio::AdLib *chip : {&once, &parts}) {
        chip->write(0x23, 0x21);
        chip->write(0x63, 0xf4);
        chip->write(0x83, 0x44);
        chip->write(0xa0, 0x80);
        chip->write(0xb0, 0x31);
    }
    std::vector<int16_t> together;
    for (const size_t count : {1, 7, 100, 392}) {
        const std::vector<int16_t> part = listen(parts, count);
        together.insert(together.end(), part.begin(), part.end());
    }
    CHECK(together == listen(once, 500));
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.adlib", {
                                    {"a voice", [](const std::filesystem::path &) { testVoice(); }},
                                    {"pressed again", [](const std::filesystem::path &) { testPressedAgain(); }},
                                    {"in parts", [](const std::filesystem::path &) { testSame(); }},
                                });
