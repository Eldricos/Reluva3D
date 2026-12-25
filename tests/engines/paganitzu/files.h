// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/formats/rooms.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::test {

/** A made-up file in the game's formats, written in order: little-endian, as the PC's. */
struct FileWriter {
    std::vector<uint8_t> data;

    FileWriter &u8(int v) {
        data.push_back(uint8_t(v));
        return *this;
    }
    FileWriter &u16(int v) { return u8(v).u8(v >> 8); }
    FileWriter &u32(uint32_t v) { return u16(int(v & 0xffff)).u16(int(v >> 16)); }
    FileWriter &text(std::string_view s) {
        data.insert(data.end(), s.begin(), s.end());
        return *this;
    }
    FileWriter &add(const std::vector<uint8_t> &b) {
        data.insert(data.end(), b.begin(), b.end());
        return *this;
    }
    /** Zeros until it's `size` bytes long. */
    FileWriter &padTo(size_t size) {
        while (data.size() < size)
            data.push_back(0);
        return *this;
    }
};

/** `memory` as BSAVE writes it, with a byte after it that isn't counted. */
inline std::vector<uint8_t> makeBsave(const std::vector<uint8_t> &memory) {
    return FileWriter().u8(0xfd).u16(0x1234).u16(0x10).u16(int(memory.size())).add(memory).u8(0).data;
}

/** A tile of one colour for EGA. */
inline std::vector<uint8_t> makeEgaTile(int color) {
    FileWriter tile;
    tile.u16(16).u16(16);
    for (int row = 0; row < 16; ++row)
        for (int plane = 0; plane < 4; ++plane)
            tile.u16(color >> plane & 1 ? 0xffff : 0);
    return tile.padTo(138).data;
}

/** A tile of one colour for CGA. */
inline std::vector<uint8_t> makeCgaTile(int color) {
    FileWriter tile;
    tile.u16(32).u16(16);
    for (int byte = 0; byte < 64; ++byte)
        tile.u8(color * 0x55);
    return tile.padTo(138).data;
}

/** The memory of 24 rooms: `rooms` from number 0 on, then empty ones, with the game's three tables. */
inline std::vector<uint8_t> makeRooms(const std::vector<paganitzu::Room> &rooms) {
    constexpr size_t kRoomBytes = 193 * 2;
    FileWriter out;
    for (size_t number = 0; number < rooms.size(); ++number) {
        out.u16(0);
        for (const uint16_t kind : rooms[number])
            out.u16(kind);
    }
    out.padTo(21 * kRoomBytes);
    out.u16(0);
    for (int cell = 0; cell < 192; ++cell)
        out.u16(cell % 2 ? cell : cell + 2); // 2, 1, 4, 3...
    out.u16(0);
    for (int cell = 0; cell < 192; ++cell)
        out.u16(53 + cell % 16 * 16);
    out.u16(0);
    for (int cell = 0; cell < 192; ++cell)
        out.u16(cell / 16 * 16);
    return out.data;
}

/** A font whose letter A is a line and digit 0 a dash, and every other glyph a step as far as its number, from 0. */
inline std::vector<uint8_t> makeFont() {
    FileWriter file;
    for (int i = 0; i < 72; ++i)
        file.text(i == 0 ? "\"U1BR2BD1\"" : i == 26 ? "\"R1BR1\"" : "\"BR" + std::to_string(i) + "\"").text("\r\n");
    return file.data;
}

/** A PCX picture of 8x1, for EGA (four planes) or CGA. */
inline std::vector<uint8_t> makePcx(bool cga) {
    FileWriter pcx;
    pcx.u8(10).u8(5).u8(1).u8(cga ? 2 : 1).u16(34).u16(44).u16(34 + 7).u16(44);
    pcx.padTo(65).u8(cga ? 1 : 4).u16(2).padTo(128);
    if (cga)
        return pcx.u8(0x1b).u8(0xc1).u8(0xe4).data;
    return pcx.u8(0xc1).u8(0xff).u8(0).u8(0x0f).u8(0).u8(0).u8(0).u8(0x01).u8(0).data;
}

/** A library of two of them, SKULLE.PCC for EGA and SKULLC.PCC for CGA. */
inline std::vector<uint8_t> makeLibrary() {
    FileWriter file;
    file.text("pcxLib").padTo(122);
    for (const bool cga : {false, true}) {
        const std::vector<uint8_t> picture = makePcx(cga);
        const size_t start = file.data.size();
        file.u8(1).text(cga ? "SKULLC  .PCC" : "SKULLE  .PCC").u8(0).u32(uint32_t(picture.size()));
        file.padTo(start + 84).add(picture);
    }
    return file.data;
}

} // namespace reluva::test
