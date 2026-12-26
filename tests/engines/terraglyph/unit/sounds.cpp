// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// TerraGlyph's unit tests: the sound files, on one built here.
//
//   reluva-tests terraglyph.unit.sounds

#include "common/bytes.h"
#include "engines/terraglyph/formats/sounds.h"

#include "tests/support/test.h"

#include <cstring>
#include <fstream>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::terraglyph;

namespace {

struct MadeSound {
    std::string name;
    uint8_t channels = 1;
    bool loops = false;
    std::vector<uint8_t> lips;
    std::vector<int16_t> samples;
};

// A file as the game's are: the header, each sound's 8 KB header and its
// samples padded to whole blocks, then the table. The samples the game
// would skip are a marker, so a test can tell which were read.
std::vector<uint8_t> makeFile(const std::vector<MadeSound> &sounds, uint32_t first = 1) {
    std::vector<uint8_t> out(kSoundBlock, 0);
    std::vector<uint32_t> offsets;
    for (const MadeSound &s : sounds) {
        const size_t at = out.size();
        offsets.push_back(uint32_t(at));
        out.resize(at + kSoundSamples, 0);
        uint8_t *h = &out[at];
        writeLE32(h, uint32_t(s.samples.size() * 2));
        writeLE32(h + 4, 22050);
        h[8] = s.channels;
        h[9] = 16;
        h[11] = 100;
        h[12] = s.loops ? 1 : 0;
        h[13] = s.lips.empty() ? 0 : 12;
        writeLE16(h + 14, uint16_t(s.lips.size()));
        std::memcpy(h + 16, s.lips.data(), s.lips.size());
        for (size_t i = kSoundBlock; i < kSoundSamples; i += 2)
            writeLE16(&out[at + i], 0x7777);
        for (int16_t v : s.samples) {
            out.push_back(uint8_t(v));
            out.push_back(uint8_t(uint16_t(v) >> 8));
        }
        out.resize((out.size() + kSoundBlock - 1) / kSoundBlock * kSoundBlock, 0xcd);
    }
    writeLE32(&out[0], first);
    writeLE32(&out[4], uint32_t(sounds.size()));
    writeLE32(&out[8], uint32_t(out.size()));
    for (size_t i = 0; i < sounds.size(); i++) {
        std::vector<uint8_t> entry(0x44, 'x');
        writeLE32(entry.data(), offsets[i]);
        std::memcpy(&entry[4], sounds[i].name.c_str(), sounds[i].name.size() + 1);
        out.insert(out.end(), entry.begin(), entry.end());
    }
    return out;
}

std::filesystem::path save(const std::filesystem::path &tmp, const std::vector<uint8_t> &bytes) {
    const auto path = tmp / "SFX.DAT";
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
    return path;
}

std::vector<MadeSound> twoSounds() {
    return {{"Room.Hello_SHAGGY", 1, false, {1, 4, 0x72}, {100, -200, 300}}, {"Room.Music", 2, true, {}, {1, 2, 3, 4}}};
}

void testEntries(const std::filesystem::path &tmp) {
    SoundFile file;
    CHECK(!file.open(save(tmp, makeFile(twoSounds()))));
    CHECK(file.entries().size() == 2);
    CHECK(file.entries()[0].name == "Room.Hello_SHAGGY");
    CHECK(file.entries()[0].offset == kSoundBlock);
    CHECK(file.find("room.music") == 1);
    CHECK(file.find("Room.Other") == -1);
}

void testHeader(const std::filesystem::path &tmp) {
    SoundFile file;
    CHECK(!file.open(save(tmp, makeFile(twoSounds()))));
    SoundHeader h;
    CHECK(!file.readHeader(0, h));
    CHECK(h.bytes == 6 && h.rate == 22050 && h.channels == 1 && h.bits == 16 && h.volume == 100);
    CHECK(!h.loops && h.lipRate == 12);
    CHECK((h.lips == std::vector<uint8_t>{1, 4, 0x72}));
    CHECK(h.playedFrom() == kSoundBlock);
    CHECK(!file.readHeader(1, h));
    CHECK(h.channels == 2 && h.loops && h.lips.empty());
    CHECK(file.readHeader(2, h));
}

// Lips that don't fit the first block push where the program reads from
// to the next.
void testLongLips() {
    SoundHeader h;
    h.lips.resize(kSoundBlock - 16);
    CHECK(h.playedFrom() == kSoundBlock);
    h.lips.resize(kSoundBlock - 15);
    CHECK(h.playedFrom() == 2 * kSoundBlock);
}

// The sound as written starts at 0x2000; as played, at the header's end,
// where the made-up file holds its marker.
void testSamples(const std::filesystem::path &tmp) {
    SoundFile file;
    CHECK(!file.open(save(tmp, makeFile(twoSounds()))));
    audio::Sound s;
    CHECK(!file.readSound(0, SoundSamples::kWritten, s));
    CHECK(s.rate == 22050 && s.channels == 1);
    CHECK((s.samples == std::vector<int16_t>{100, -200, 300}));
    CHECK(!file.readSound(0, SoundSamples::kPlayed, s));
    CHECK((s.samples == std::vector<int16_t>{0x7777, 0x7777, 0x7777}));
    CHECK(!file.readSound(1, SoundSamples::kWritten, s));
    CHECK(s.channels == 2 && s.frames() == 2);
}

void testRefused(const std::filesystem::path &tmp) {
    SoundFile file;
    CHECK(file.open(save(tmp, makeFile(twoSounds(), 2))));
    std::vector<MadeSound> backwards = twoSounds();
    std::vector<uint8_t> bytes = makeFile(backwards);
    // The second entry's offset made the same as the first's.
    const uint32_t table = readLE32(&bytes[8]);
    writeLE32(&bytes[table + 0x44], kSoundBlock);
    CHECK(file.open(save(tmp, bytes)));
    CHECK(file.open(tmp / "missing.dat"));
}

} // namespace

static const reluva::test::Suite kSuite("terraglyph.unit.sounds",
                                        {
                                            {"entries", [](const std::filesystem::path &tmp) { testEntries(tmp); }},
                                            {"header", [](const std::filesystem::path &tmp) { testHeader(tmp); }},
                                            {"long lips", [](const std::filesystem::path &) { testLongLips(); }},
                                            {"samples", [](const std::filesystem::path &tmp) { testSamples(tmp); }},
                                            {"refused", [](const std::filesystem::path &tmp) { testRefused(tmp); }},
                                        });
