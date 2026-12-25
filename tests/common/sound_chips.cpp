// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Old computers' own sound: the SN76496 (audio/sn76496.h) and the PC's
// speaker (audio/pc_speaker.h), by the waves they give.
//
//   reluva-tests common.unit.sound_chips

#include "audio/pc_speaker.h"
#include "audio/sn76496.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <initializer_list>
#include <vector>

using namespace reluva;
using namespace reluva::audio;

namespace {

constexpr int kRate = 48000;
constexpr int kLoudest = 8191;

using Samples = std::vector<int16_t>;

/** A second of a wave, after a sample in which the last one ends. */
template<typename Source>
Samples second(Source &source, int rate = kRate) {
    Samples out(static_cast<size_t>(rate));
    source.render(out.data(), 1, rate);
    source.render(out.data(), rate, rate);
    return out;
}

void send(SN76496 &chip, std::initializer_list<uint8_t> bytes) {
    for (const uint8_t byte : bytes)
        chip.write(byte);
}

/** How many times the wave goes from below the middle to above it. */
int rises(const Samples &wave) {
    int count = 0;
    for (size_t i = 1; i < wave.size(); ++i)
        count += wave[i - 1] <= 0 && wave[i] > 0;
    return count;
}

int peak(const Samples &wave) {
    return *std::ranges::max_element(wave);
}

bool near(int value, int wanted, int most) {
    return std::abs(value - wanted) <= most;
}

void testTones() {
    SN76496 chip;
    CHECK(peak(second(chip)) == 0);
    // Tone 1, 440 Hz: 0xfe, its low four bits first.
    send(chip, {0x8e, 0x0f, 0x90});
    Samples wave = second(chip);
    CHECK(near(rises(wave), 440, 1) && peak(wave) == kLoudest);
    CHECK(*std::ranges::min_element(wave) == -kLoudest);
    // A second byte alone goes to the register last named: now its volume, then its pitch again.
    send(chip, {0x04});
    CHECK(near(peak(second(chip)), 3261, 1)); // 8 dB softer
    send(chip, {0x8e, 0x1f});
    CHECK(near(rises(second(chip)), 220, 1));
    send(chip, {0x07});
    CHECK(near(rises(second(chip)), 888, 1)); // 0x7e
    // The other two, each its own; 0 counts as 1024.
    send(chip, {0x9f, 0xa0, 0x00, 0xb0});
    CHECK(near(rises(second(chip)), 109, 1));
    send(chip, {0xbf, 0xc8, 0x03, 0xd0});
    CHECK(near(rises(second(chip)), 1998, 2));
}

void testLoudness() {
    // 2 dB a step, and the last is silence.
    SN76496 chip;
    send(chip, {0x8e, 0x3f});
    int before = 0;
    for (int step = 0; step < 15; ++step) {
        chip.write(uint8_t(0x90 | step));
        const int loud = peak(second(chip));
        CHECK(step == 0 ? loud == kLoudest : std::abs(double(before) / loud - 1.2589) < 0.01);
        before = loud;
    }
    chip.write(0x9f);
    CHECK(peak(second(chip)) == 0);
    // All four at once still fit.
    send(chip, {0x90, 0xa1, 0x3f, 0xb0, 0xc2, 0x3f, 0xd0, 0xe4, 0xf0});
    CHECK(peak(second(chip)) > 3 * kLoudest);
}

/** How much of the time two stretches of a wave are on the same side of the middle. */
double agreement(const Samples &wave, size_t from, size_t other, size_t length) {
    size_t same = 0;
    for (size_t i = 0; i < length; ++i)
        same += (wave[from + i] > 0) == (wave[other + i] > 0);
    return double(same) / double(length);
}

void testNoise() {
    SN76496 chip;
    // The regular kind: one bit in fifteen, at 6991 bits a second.
    send(chip, {0xe0, 0xf0});
    CHECK(near(rises(second(chip)), 466, 1));
    send(chip, {0xe1});
    CHECK(near(rises(second(chip)), 233, 1));
    // White: over the middle half of the time, and round again after 32767 bits.
    send(chip, {0xe4});
    Samples white(6 * size_t(kRate));
    chip.render(white.data(), int(white.size()), kRate);
    CHECK(near(int(std::ranges::count_if(white, [](int16_t sample) { return sample > 0; })), 3 * kRate, 3000));
    constexpr size_t kRound = size_t(32767) * 512 * kRate / SN76496::kClock;
    CHECK(agreement(white, 0, kRound, kRate) > 0.9);
    CHECK(agreement(white, 0, kRound / 2, kRate) < 0.6);
    // Each write starts it over, with fourteen bits of nothing: 8 ms at the slowest.
    send(chip, {0xe6});
    const Samples over = second(chip);
    CHECK(std::all_of(over.begin(), over.begin() + 350, [](int16_t sample) { return sample < 0; }));
    CHECK(std::any_of(over.begin(), over.begin() + 420, [](int16_t sample) { return sample > 0; }));
    // By the third tone, which needn't be heard: an octave of it is twice as fast.
    send(chip, {0xe3, 0xce, 0x0f});
    CHECK(near(rises(second(chip)), 440 / 15, 1));
    send(chip, {0xce, 0x07});
    CHECK(near(rises(second(chip)), 888 / 15, 1));
}

void testSpeaker() {
    constexpr int kHeight = 4096;
    PcSpeaker speaker;
    CHECK(peak(second(speaker)) == 0);
    speaker.play(2712);
    const Samples wave = second(speaker);
    CHECK(near(rises(wave), 440, 1) && peak(wave) == kHeight);
    speaker.play(0); // 65536
    CHECK(near(rises(second(speaker)), 18, 1));
    speaker.play(1);
    CHECK(peak(second(speaker)) == 0);
    speaker.play(3);
    CHECK(peak(second(speaker)) < kHeight); // too high to hear, and to follow
    speaker.stop();
    CHECK(peak(second(speaker)) == 0);
}

// However it's asked for, it's the same wave.
void testPieces() {
    SN76496 whole;
    SN76496 pieces;
    for (SN76496 *chip : {&whole, &pieces})
        send(*chip, {0x8e, 0x0f, 0x93, 0xe5, 0xf4});
    Samples wave(static_cast<size_t>(kRate));
    whole.render(wave.data(), kRate, kRate);
    Samples joined;
    for (int size = 1; joined.size() < wave.size(); size = size % 97 + 1) {
        Samples piece(static_cast<size_t>(size));
        pieces.render(piece.data(), size, kRate);
        joined.insert(joined.end(), piece.begin(), piece.end());
    }
    joined.resize(wave.size());
    CHECK(joined == wave);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.sound_chips",
                                        {
                                            {"tones", [](const std::filesystem::path &) { testTones(); }},
                                            {"loudness", [](const std::filesystem::path &) { testLoudness(); }},
                                            {"noise", [](const std::filesystem::path &) { testNoise(); }},
                                            {"speaker", [](const std::filesystem::path &) { testSpeaker(); }},
                                            {"pieces", [](const std::filesystem::path &) { testPieces(); }},
                                        });
