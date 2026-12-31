// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Hasbro Classic Games' unit tests: the card games' sound effects' file
// (formats/sounds.h), from bytes made here.

#include "audio/adpcm.h"
#include "common/bytes.h"
#include "engines/hasbroclassic/formats/sounds.h"

#include "tests/support/test.h"

#include <cstdlib>
#include <cstring>
#include <vector>

using namespace reluva;
using namespace reluva::hasbroclassic;

namespace {

constexpr size_t kEntry = 204;
constexpr size_t kCount = 2048 * kEntry;
constexpr size_t kData = kCount + 8;
constexpr size_t kBlock = 512;

// Two sounds: one held, a block of ADPCM; one in a file of its own.
std::vector<uint8_t> makeBank() {
    std::vector<int16_t> samples(audio::msAdpcmBlockFrames(1, kBlock));
    for (size_t i = 0; i < samples.size(); ++i)
        samples[i] = int16_t(i * 8);
    const std::vector<uint8_t> block = audio::encodeMsAdpcm(samples.data(), samples.size(), 1, kBlock);
    std::vector<uint8_t> file(kData);
    writeLE32(file.data() + kCount, 2);
    const auto entry = [&](size_t i, const char *name, uint32_t size, uint32_t offset) {
        uint8_t *p = file.data() + i * kEntry;
        writeLE32(p, size);
        writeLE32(p + 4, offset);
        std::memcpy(p + 8, name, std::strlen(name));
        writeLE16(p + 0x98, 2); // Microsoft ADPCM
        writeLE16(p + 0x9a, 1);
        writeLE32(p + 0x9c, 22050);
        writeLE32(p + 0xa0, 11155);
        writeLE16(p + 0xa4, uint16_t(kBlock));
        writeLE16(p + 0xa6, 4);
        writeLE16(p + 0xa8, 32);
        writeLE16(p + 0xaa, uint16_t(samples.size()));
        writeLE16(p + 0xac, 7);
        for (size_t c = 0; c < 7; ++c) {
            writeLE16(p + 0xae + c * 4, uint16_t(audio::msAdpcmPredictors()[c].first));
            writeLE16(p + 0xb0 + c * 4, uint16_t(audio::msAdpcmPredictors()[c].second));
        }
    };
    entry(0, "held.wav", uint32_t(block.size()), uint32_t(kData));
    entry(1, "apart.wav", 0xffffffff, 0x12345678);
    file.insert(file.end(), block.begin(), block.end());
    return file;
}

void testBank() {
    SoundBank bank;
    CHECK(!bank.open(makeBank()));
    CHECK(bank.sounds().size() == 2);
    if (bank.sounds().size() != 2)
        return;
    CHECK(bank.sounds()[0].name == "held.wav" && !bank.sounds()[0].separate);
    CHECK(bank.sounds()[1].name == "apart.wav" && bank.sounds()[1].separate);
    audio::Sound sound;
    CHECK(!bank.decode(0, sound));
    CHECK(sound.rate == 22050 && sound.channels == 1 && sound.frames() == audio::msAdpcmBlockFrames(1, kBlock));
    CHECK(sound.samples.size() > 500 && std::abs(sound.samples[500] - 4000) < 200);
    CHECK(bank.decode(1, sound));
    CHECK(bank.decode(2, sound));
}

void testBadBanks() {
    SoundBank bank;
    std::vector<uint8_t> file = makeBank();
    file.pop_back(); // the held sound runs past the end
    CHECK(bank.open(file));
    CHECK(bank.sounds().empty());
    file = makeBank();
    writeLE32(file.data() + kCount, 2049);
    CHECK(bank.open(file));
    CHECK(bank.open({1, 2, 3}));
}

} // namespace

static const test::Suite kSuite("hasbroclassic.unit.sounds",
                                {
                                    {"bank", [](const std::filesystem::path &) { testBank(); }},
                                    {"bad banks", [](const std::filesystem::path &) { testBadBanks(); }},
                                });
