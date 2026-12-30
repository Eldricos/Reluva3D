// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Battleship: Surface Thunder's unit tests: .mgSnd and .mgMusic files,
// made up as docs/engines/surfacethunder/formats/mgsnd.md lays them out.

#include "engines/surfacethunder/formats/sound.h"

#include "common/bytes.h"
#include "tests/support/test.h"

#include <vector>

using namespace reluva;
using namespace reluva::surfacethunder;

namespace {

std::vector<uint8_t> makeSound(uint32_t rate, uint32_t channels, uint32_t bits, const std::vector<uint8_t> &data) {
    std::vector<uint8_t> file(kSoundHeader, 0);
    writeLE32(file.data(), 16);
    writeLE32(file.data() + 4, kSoundMark);
    writeLE32(file.data() + 0x0c, uint32_t(data.size()));
    writeLE32(file.data() + 0x10, rate);
    writeLE32(file.data() + 0x14, channels);
    writeLE32(file.data() + 0x18, bits);
    file.insert(file.end(), data.begin(), data.end());
    return file;
}

void testRead() {
    audio::Sound sound;
    CHECK(!parseSound(makeSound(22050, 1, 16, {0x34, 0x12, 0x00, 0x80}), sound));
    CHECK(sound.rate == 22050 && sound.channels == 1 && sound.sourceBits == 16);
    CHECK(sound.samples == std::vector<int16_t>({0x1234, -32768}));

    CHECK(!parseSound(makeSound(11025, 1, 8, {0x80, 0xff, 0x00}), sound));
    CHECK(sound.rate == 11025 && sound.sourceBits == 8);
    CHECK(sound.samples == std::vector<int16_t>({0, 0x7f00, -32768}));

    // Stereo, with a sample left over that belongs to no whole frame.
    CHECK(!parseSound(makeSound(22050, 2, 16, {1, 0, 2, 0, 3, 0}), sound));
    CHECK(sound.channels == 2 && sound.frames() == 1 && sound.samples == std::vector<int16_t>({1, 2}));
}

// No mark, cut short, a kind not seen: refused.
void testDamaged() {
    audio::Sound sound;
    std::vector<uint8_t> bytes = makeSound(22050, 1, 16, {1, 2, 3, 4});
    CHECK(parseSound(std::vector<uint8_t>(bytes.begin(), bytes.end() - 1), sound));
    std::vector<uint8_t> unmarked = bytes;
    unmarked[4] = 0;
    CHECK(parseSound(unmarked, sound));
    CHECK(parseSound(makeSound(22050, 3, 16, {}), sound));
    CHECK(parseSound(makeSound(22050, 1, 12, {}), sound));
    CHECK(parseSound(makeSound(0, 1, 16, {}), sound));
    CHECK(parseSound({1, 2}, sound));
}

} // namespace

static const reluva::test::Suite kSuite("surfacethunder.unit.sound",
                                        {
                                            {"read", [](const std::filesystem::path &) { testRead(); }},
                                            {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
                                        });
