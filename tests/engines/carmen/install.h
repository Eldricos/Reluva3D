// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A Carmen Sandiego install made up for tests: a release of our own, its
// program packed as the game's is, and its resource files with one or two
// of every kind of resource.

#include "common/fs.h"
#include "common/stream.h"
#include "engines/carmen/detection.h"
#include "engines/carmen/formats/place.h"
#include "tests/support/big_endian_writer.h"
#include "tests/support/mz_writer.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <numeric>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::test {

using CarmenBytes = std::vector<uint8_t>;

inline CarmenBytes joined(std::initializer_list<CarmenBytes> parts) {
    CarmenBytes out;
    for (const CarmenBytes &part : parts)
        out.insert(out.end(), part.begin(), part.end());
    return out;
}

/** Text as bytes, with its last 0; "\0" inside goes in as it is. */
inline CarmenBytes textBytes(std::string_view text) {
    CarmenBytes out(text.begin(), text.end());
    out.push_back(0);
    return out;
}

/** Characters 'A' (3 x 2), 'B' (9 x 1) and 'C' (a space, 2 wide). */
inline CarmenBytes makeCarmenFont() {
    CarmenBytes font = {'A', 'C'};
    const auto add16 = [&](int v) {
        font.push_back(uint8_t(v));
        font.push_back(uint8_t(v >> 8));
    };
    for (const int v : {7, 2, 1, 1, 16, 24, 32}) // the lines, then where each is
        add16(v);
    for (const int v : {2, 3, 1})
        add16(v);
    font.insert(font.end(), {0b101'00000, 0b010'00000});
    for (const int v : {1, 9, 2})
        add16(v);
    font.insert(font.end(), {0b1000'0000, 0b1000'0000});
    for (const int v : {0, 2, 0})
        add16(v);
    return font;
}

/** A resource file, its resources one after another in order of id. */
inline CarmenBytes makeResourceFile(const std::map<uint16_t, CarmenBytes> &resources) {
    MemoryWriteStream body;
    MemoryWriteStream index;
    index.writeUint16LE(uint16_t(resources.size()));
    for (const auto &[id, bytes] : resources) {
        index.writeUint16LE(id);
        index.writeUint32LE(6 + uint32_t(body.data().size()));
        index.writeUint16LE(uint16_t(bytes.size()));
        body.writeByte(uint8_t(~std::accumulate(bytes.begin(), bytes.end(), 0U)));
        body.write(bytes.data(), uint32_t(bytes.size()));
    }
    MemoryWriteStream header;
    header.writeUint32LE(6 + uint32_t(body.data().size()));
    header.writeUint16LE(uint16_t(index.data().size()));
    return joined({header.data(), body.data(), index.data()});
}

/** A palette whose colour n is (n, `green`, 63) on VGA. */
inline CarmenBytes makePalette(int green) {
    CarmenBytes out = {0, 0, 16};
    for (int i = 0; i < 16; ++i)
        out.insert(out.end(), {uint8_t(i), uint8_t(green), 63});
    out.resize(carmen::kPaletteSize);
    return out;
}

/** An unpacked picture, 4 x 2: colours 0 to 3, then 4 to 7. */
inline CarmenBytes makePicture() {
    return {2, 0, 4, 0, 0, 0xb0, 0x01, 0x23, 0x45, 0x67};
}

/** A tune of one note, half a second long. */
inline CarmenBytes makeTune() {
    BigEndianWriter midi;
    midi.u8(2).tag("MThd").u32(6).u16(1).u16(1).u16(480);
    midi.tag("MTrk").u32(13).add({0, 0x90, 60, 100, 0x83, 0x60, 0x80, 60, 0, 0, 0xff, 0x2f, 0});
    return midi.data;
}

/** Makes the install, and gives the release it is: every file with its own hashes, as the known releases have. */
inline carmen::Release makeCarmen(const std::filesystem::path &dir) {
    using namespace std::string_literals;
    std::filesystem::create_directories(dir);
    carmen::Release release{"test", "en", {}, {2, 0x10, 0xa0, {{carmen::Text::kAbout, 0x60}}}};
    MzImage program;
    program.memory.resize(0x2000);
    const auto place = [&](size_t offset, const CarmenBytes &bytes) {
        std::copy(bytes.begin(), bytes.end(), program.memory.begin() + ptrdiff_t(0x20 + offset));
    };
    place(0x10, makeCarmenFont());
    place(0x60, textBytes("Made up\rVersion test"));
    place(0xa0, makePalette(1));

    const auto write = [&](const std::string &name, const CarmenBytes &bytes) {
        writeFile(dir / name, bytes);
        release.files.push_back({name, int64_t(bytes.size()), fs::md5File(dir / name, kDetectionHashBytes).value_or(""),
                                 fs::md5File(dir / name, 0).value_or("")});
    };
    write(carmen::kProgram, packMz(program));

    CarmenBytes instruments(1 + 12 * 16, 7);
    instruments[0] = 12;
    CarmenBytes people;
    for (int i = 0; i < 6; ++i)
        people = joined({people, makePalette(10 + i)});
    write("CAR4.DAT", makeResourceFile({
                          {1, instruments},
                          {40, joined({{2, 0}, makePalette(2)})},
                          {41, makePicture()},
                          {42, {1, 0, 9, 0, 0, 0, 0x80, 0x80}}, // a shape, of its first and last pixels
                          {71, makePicture()},
                          {72, makePicture()},
                          {800, people},
                          {6500, joined({makePalette(20), makePalette(21)})},
                          // Pieces 1 and 2, bytes 255 - 1 and 255 - 2 but for one.
                          {7001, joined({{3}, textBytes(""), textBytes(" the "), textBytes("ing")})},
                          {7050, joined({{1},
                                         textBytes("Look\xfd at\xfe"
                                                   "door.")})},
                          // Long enough for damage past what detection looks at.
                          {8003, joined({{1}, textBytes(std::string(6000, 'z'))})},
                      }));
    std::map<uint16_t, CarmenBytes> places;
    for (int i = 0; i < carmen::kPlaces; ++i) {
        const uint16_t id = carmen::placeId(i);
        const auto add = [&](int part, const CarmenBytes &bytes) { places[uint16_t(id + part)] = bytes; };
        add(0, joined({{uint8_t(i % 4), uint8_t(i % 2)}, textBytes("Country " + std::to_string(i))}));
        add(1, makePalette(i));
        add(2, makePicture());
        add(3, makePicture());
        add(4, joined({{1}, textBytes("All about\xfe\xff\x0b.")}));
        add(5, joined({{1}, textBytes("1500a crown")}));
        add(6, joined({{1}, textBytes("1501said\xff\x02left")}));
        add(7, joined({{2},
                       textBytes("1502was going\0"s
                                 "1503had gone"s)}));
        add(8, joined({{2},
                       textBytes("1504\0"s
                                 "1505a map\0"s
                                 "a lamp\0"s
                                 "Where\0"s
                                 "When"s)}));
    }
    write("COUNTRY.DAT", makeResourceFile(places));
    write("DOSSIERS.DAT", makeResourceFile({{850, makePicture()}}));
    write("BUBBLE.DAT", makeResourceFile({{65476, {1, 1}}, {65477, makePicture()}}));
    // Two notes and a rest, over and over: a tenth of a second at 100 ticks.
    write("IBM_SND.DAT", makeResourceFile({{10005, {0x80, 100, 0, 0xb8, 0x01, 5, 0, 0, 3, 0x70, 0x03, 2, 0x12, 0}}}));
    write("DIGISND1.DAT", makeResourceFile({{10009, {1, 0xf8, 0x2a, 3, 0, 0, 0, 8, 0x80, 0xff, 0}}}));
    write("DIGISND2.DAT", makeResourceFile({{10260, {0x81, 0, 0, 1, 0, 0, 0, 8, 0x80}}}));
    write("MIDISND.DAT", makeResourceFile({{11000, makeTune()}}));
    return release;
}

} // namespace reluva::test
