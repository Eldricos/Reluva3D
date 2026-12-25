// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AGI's unit tests: what a sound sends to the sound chip or the speaker,
// sixtieth by sixtieth, and what's heard of it.

#include "engines/agi/game/sound_output.h"

#include "tests/support/test.h"

#include <algorithm>
#include <string>

using namespace reluva;
using namespace reluva::agi;

namespace {

/** Keeps what's sent: the chip's bytes in hexadecimal, and the speaker's waves. */
class Kept : public SoundPorts {
public:
    std::string sent;

    void chip(uint8_t value) override {
        constexpr const char *kDigits = "0123456789abcdef";
        sent += {kDigits[value >> 4], kDigits[value & 15], ' '};
    }
    void speaker(uint16_t divisor) override { sent += std::to_string(divisor) + " "; }
    void speakerOff() override { sent += "off "; }
};

std::string step(SoundPlayer &player, uint8_t quieter = 0) {
    Kept ports;
    player.step(quieter, ports);
    return ports.sent;
}

void skip(SoundPlayer &player, int steps) {
    SoundPorts nowhere;
    for (int i = 0; i < steps; ++i)
        player.step(0, nowhere);
}

std::shared_ptr<const Sound> sound(std::vector<Note> first, std::vector<Note> second = {},
                                   std::vector<Note> noise = {}) {
    auto made = std::make_shared<Sound>();
    made->parts[0] = std::move(first);
    made->parts[1] = std::move(second);
    made->parts[kNoisePart] = std::move(noise);
    return made;
}

void testParts() {
    SoundPlayer player(SoundDevice::kTandy);
    CHECK(!player.playing() && step(player).empty());
    player.start(sound({{3, 0x3fe, 10}}, {{1, 0x123, 12}}, {{2, 6, 9}}));
    CHECK(player.playing());
    // Each part's pitch and then its loudness; the third has nothing, and is silenced. Tones swell at first:
    // 10 is played as 8 and as 7, which is 9 to a Tandy.
    CHECK(step(player) == "8e 3f 98 a3 12 ba df e6 f9 ");
    CHECK(step(player) == "99 bf f9 ");
    CHECK(step(player) == "98 ff ");
    CHECK(player.playing());
    // A sixtieth after the last note, everything's silenced.
    CHECK(step(player) == "9f 9f bf df ff ");
    CHECK(!player.playing() && step(player).empty());
}

void testFading() {
    SoundPlayer player(SoundDevice::kTandy);
    player.start(sound({{200, 100, 0}}, {}, {{200, 4, 1}}));
    // As loud as can be: a Tandy is sent 2 all the same, and as much more for a noise.
    CHECK(step(player) == "84 06 92 bf df e4 f3 ");
    CHECK(step(player, 3) == "95 f3 "); // the noise doesn't heed the volume
    skip(player, 63);
    CHECK(step(player) == "9c f3 ");
    CHECK(step(player) == "9d f3 ");
    // Died away, it stays there, and heeds the volume no more.
    CHECK(step(player, 1) == "9d f3 " && step(player, 1) == "9d f3 ");
}

void testSpeaker() {
    SoundPlayer player(SoundDevice::kSpeaker);
    // The first part alone; a note of the speaker's is as loud as ever, but dies away too.
    player.start(sound({{100, 254, 2}, {2, 300, 5}, {1, 0, kSilent}}, {{500, 100, 0}}));
    CHECK(step(player) == "3048 ");
    std::string rest;
    for (int i = 1; i < 68; ++i)
        rest += step(player);
    CHECK(rest.empty() && step(player) == "off ");
    skip(player, 31);
    CHECK(step(player) == "3600 " && step(player).empty());
    CHECK(step(player) == "off ");
    CHECK(step(player) == "off off " && !player.playing());
}

void testStopping() {
    Kept ports;
    SoundPlayer player(SoundDevice::kTandy);
    player.start(sound({{100, 254, 2}}));
    skip(player, 5);
    player.stop(ports);
    CHECK(ports.sent == "9f bf df ff " && !player.playing());
    player.start(sound({}));
    CHECK(step(player) == "9f bf df ff 9f bf df ff " && !player.playing());
}

int loudest(const std::vector<int16_t> &wave, size_t from, size_t to) {
    return *std::max_element(wave.begin() + long(from), wave.begin() + long(to));
}

void testHeard() {
    constexpr int kRate = 48000;
    // Half a second, and one sixtieth till it's over.
    for (const SoundDevice device : {SoundDevice::kTandy, SoundDevice::kSpeaker}) {
        const audio::Sound heard = renderSound(sound({{30, 254, 0}}), device, kRate);
        CHECK(heard.rate == kRate && heard.channels == 1);
        CHECK(heard.samples.size() > 24000 && heard.samples.size() < 24000 + 800 + 256);
        CHECK(loudest(heard.samples, 0, 800) > 1000);
        CHECK(loudest(heard.samples, 24002, heard.samples.size()) == 0);
    }
    SoundOutput output(SoundDevice::kTandy);
    std::vector<int16_t> samples(4800);
    const auto read = [&] {
        output.read(samples.data(), int(samples.size() / 2), kRate);
        return loudest(samples, 0, samples.size());
    };
    CHECK(read() == 0 && !output.playing());
    output.play(sound({{6000, 254, 0}}));
    const int loud = read();
    CHECK(loud > 1000 && output.playing() && output.played() == 3);
    CHECK(samples[0] == samples[1]);
    output.setQuieter(10);
    read();
    CHECK(read() < loud / 4);
    output.stop();
    read();
    CHECK(read() == 0 && !output.playing());
}

} // namespace

static const reluva::test::Suite kSuite("agi.unit.sound_player",
                                        {
                                            {"parts", [](const std::filesystem::path &) { testParts(); }},
                                            {"fading", [](const std::filesystem::path &) { testFading(); }},
                                            {"speaker", [](const std::filesystem::path &) { testSpeaker(); }},
                                            {"stopping", [](const std::filesystem::path &) { testStopping(); }},
                                            {"heard", [](const std::filesystem::path &) { testHeard(); }},
                                        });
