// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/formats/rooms.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <utility>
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

/** What a letter of a made-up room stands for, as a part numbers it. */
using Thing = std::pair<char, int>;
constexpr std::array<Thing, 18> kThings1{{{'.', 0},
                                          {'#', 1},
                                          {'G', 5}, // a wall with a gem in it
                                          {'b', 7}, // one that breaks
                                          {'k', 9},
                                          {'g', 10},
                                          {'O', 11},
                                          {'~', 29},
                                          {'S', 38}, // spiders: off to the right, and to the left
                                          {'s', 40},
                                          {'D', 42},
                                          {'^', 43},
                                          {'Z', 44},
                                          {'r', 46},
                                          {'A', 47},
                                          {'W', 48},
                                          {'p', 71}, // pads, of two pairs
                                          {'q', 72}}};

/** Of Part 2: a wall with each thing in it, and what's in the first five places of levers and burners is on. */
constexpr std::array<Thing, 28> kThings2{
    {{'.', 0},  {'#', 1},  {'G', 5},             // walls with a gem, a key, an amulet and a mask in them
     {'K', 6},  {'M', 7},  {'V', 8},  {'b', 13}, // one that breaks
     {'~', 17}, {'r', 26}, {'g', 27}, {'k', 28}, {'m', 29}, {'v', 30}, {'O', 31}, {'c', 35}, // a crawler, off to the right
     {'h', 36}, // an amulet with a wraith in it
     {'w', 43}, // a wraith, off to the right
     {'^', 44}, // burners and levers: on the floor and then the ceiling, first on
     {'n', 49}, {'T', 54}, {'t', 59}, {'x', 63}, {'D', 65}, {'A', 67}, {'J', 68}, {'j', 73}, {'L', 78}, {'l', 83}}};

/** Of Part 3: 'w' is a runner, off to the right; 'u', 'l', 'd' and 'r' the one-way passages, as they let go. */
constexpr std::array<Thing, 21> kThings3{{{'.', 0},  {'#', 1},  {'~', 20}, {'g', 29}, {'O', 30},
                                          {'D', 31}, {'R', 32}, {'B', 33}, // statues that hold a ball, and stay
                                          {'u', 34}, {'l', 35}, {'d', 36}, {'r', 37}, {'A', 39},
                                          {'^', 40}, {'w', 45}, {'X', 49}, {':', 50}, {'E', 51}, // an empty one
                                          {'P', 52}, {'Q', 53}, {'e', 54}}}; // those that may be pushed

/**
 * A room that's all wall but for `rows`, whose first letter is for the
 * second cell of the room's second row, number 18. `.` is a floor, `#` a
 * wall, and the rest as the part's list has them.
 */
inline paganitzu::Room makeRoom(std::initializer_list<std::string_view> rows,
                                std::span<const Thing> things = kThings1) {
    paganitzu::Room room;
    room.fill(1);
    size_t start = paganitzu::kRoomColumns + 1;
    for (const std::string_view row : rows) {
        for (size_t i = 0; i < row.size(); ++i)
            room.at(start + i) = uint16_t(std::ranges::find(things, row[i], &Thing::first)->second);
        start += paganitzu::kRoomColumns;
    }
    return room;
}

/** The memory of 24 rooms or more: `rooms` from number 0 on, then empty ones, with the game's three tables as 21 to 23. */
inline std::vector<uint8_t> makeRooms(const std::vector<paganitzu::Room> &rooms) {
    constexpr size_t kRoomBytes = 193 * 2;
    FileWriter out;
    constexpr size_t kTables = 21;
    const auto add = [&](size_t first, size_t end) {
        for (size_t number = first; number < std::min(end, rooms.size()); ++number) {
            out.u16(0);
            for (const uint16_t kind : rooms[number])
                out.u16(kind);
        }
    };
    add(0, kTables);
    out.padTo(kTables * kRoomBytes);
    out.u16(0);
    for (int cell = 0; cell < 192; ++cell)
        out.u16(cell % 2 ? cell : cell + 2); // 2, 1, 4, 3...
    out.u16(0);
    for (int cell = 0; cell < 192; ++cell)
        out.u16(53 + cell % 16 * 16);
    out.u16(0);
    for (int cell = 0; cell < 192; ++cell)
        out.u16(cell / 16 * 16);
    add(kTables + 3, rooms.size());
    return out.data;
}

/** A font whose letter A is a line and digit 0 a dash, and every other glyph a step as far as its number, from 0. */
inline std::vector<uint8_t> makeFont() {
    FileWriter file;
    for (int i = 0; i < 72; ++i)
        file.text(i == 0 ? "\"U1BR2BD1\"" : i == 26 ? "\"R1BR1\"" : "\"BR" + std::to_string(i) + "\"").text("\r\n");
    return file.data;
}

/** Where a program has a text: how far it is from the name before the texts, how long, and the letter it's made of. */
struct TextPlace {
    size_t offset;
    int length;
    char letter;
};

/** A program of Part `part` with these texts. */
inline std::vector<uint8_t> makeProgram(int part, std::span<const TextPlace> texts) {
    FileWriter file;
    file.text("MZ made up").padTo(32);
    const size_t start = file.data.size();
    file.text("PAGA").u8('0' + part).text(".003");
    for (const auto &[offset, length, letter] : texts)
        file.padTo(start + offset - 4).u16(length).u16(0).text(std::string(size_t(length), letter));
    return file.data;
}

/** One with texts where both of Part 1's have their own. */
inline std::vector<uint8_t> makeProgram1() {
    constexpr std::array<TextPlace, 21> kTexts{
        {{0xea, 29, 'A'},  {0x118, 21, 'B'}, {0x140, 27, 'C'}, {0x16c, 15, 'D'}, {0x220, 13, 'O'}, {0x322, 29, 'E'},
         {0x350, 28, 'F'}, {0x37c, 19, 'G'}, {0x3a8, 29, 'H'}, {0x3d6, 27, 'I'}, {0x402, 19, 'J'}, {0x63c, 11, 'K'},
         {0x678, 12, 'L'}, {0x696, 13, 'P'}, {0x6a8, 14, 'Q'}, {0x6ba, 10, 'R'}, {0x6c8, 7, 'S'},  {0x6d4, 5, 'T'},
         {0x6de, 15, 'U'}, {0x7b8, 4, 'M'},  {0x80a, 4, 'N'}}};
    return makeProgram(1, kTexts);
}

/** One with texts where both of Part 2's have theirs, and an amulet's drawing, as BASIC's DRAW has it, that's a line. */
inline std::vector<uint8_t> makeProgram2() {
    constexpr size_t kDrawingAt = 0x9e6;
    constexpr std::array<TextPlace, 36> kTexts{
        {{0xbc, 35, 'A'},  {0xf0, 37, 'B'},       {0x126, 32, 'C'}, {0x156, 31, 'D'}, {0x186, 38, 'E'},
         {0x1bc, 36, 'F'}, {0x230, 13, 'O'},      {0x35e, 39, 'G'}, {0x396, 36, 'H'}, {0x3ca, 35, 'I'},
         {0x3fe, 38, 'J'}, {0x434, 14, 'K'},      {0x476, 35, 'L'}, {0x4aa, 34, 'M'}, {0x4dc, 34, 'N'},
         {0x50e, 36, 'V'}, {0x542, 31, 'W'},      {0x572, 28, 'X'}, {0x59e, 28, 'Y'}, {0x5ca, 30, 'Z'},
         {0x5f8, 28, 'A'}, {0x62a, 33, 'B'},      {0x668, 13, 'P'}, {0x67a, 14, 'Q'}, {0x68c, 10, 'R'},
         {0x69a, 7, 'S'},  {0x6a6, 5, 'T'},       {0x6b0, 15, 'U'}, {0x7b6, 29, 'C'}, {0x7e4, 28, 'D'},
         {0x810, 19, 'E'}, {kDrawingAt, 77, ' '}, {0xb3e, 11, 'F'}, {0xb90, 12, 'G'}, {0xdb0, 4, 'H'},
         {0xe02, 4, 'I'}}};
    std::vector<uint8_t> program = makeProgram(2, kTexts);
    constexpr size_t kTextsAt = 32;
    std::ranges::copy(std::string_view("R3D3"), program.begin() + kTextsAt + kDrawingAt);
    return program;
}

/** One with texts where both of Part 3's have theirs, and drawings for the balls that are lines beside the room. */
inline std::vector<uint8_t> makeProgram3() {
    constexpr size_t kRedAt = 0x2a4;
    constexpr size_t kBlueAt = 0x300;
    constexpr std::array<TextPlace, 28> kTexts{
        {{0x20e, 13, 'O'}, {kRedAt, 42, ' '}, {kBlueAt, 41, ' '}, {0x34a, 38, 'A'}, {0x380, 27, 'B'}, {0x3ac, 34, 'C'},
         {0x3de, 24, 'D'}, {0x406, 29, 'E'},  {0x434, 26, 'F'},   {0x45e, 32, 'G'}, {0x48e, 32, 'H'}, {0x4be, 32, 'I'},
         {0x4ee, 30, 'J'}, {0x51c, 7, 'K'},   {0x534, 32, 'L'},   {0x564, 31, 'M'}, {0x594, 30, 'N'}, {0x64e, 13, 'P'},
         {0x660, 14, 'Q'}, {0x672, 10, 'R'},  {0x680, 7, 'S'},    {0x68c, 5, 'T'},  {0x696, 15, 'U'}, {0x80c, 11, 'V'},
         {0x838, 12, 'W'}, {0x848, 11, 'X'},  {0xaa4, 4, 'Y'},    {0xaf6, 4, 'Z'}}};
    std::vector<uint8_t> program = makeProgram(3, kTexts);
    constexpr size_t kTextsAt = 32;
    std::ranges::copy(std::string_view("BM20,40R3D3"), program.begin() + kTextsAt + kRedAt);
    std::ranges::copy(std::string_view("BM20,60D3R3"), program.begin() + kTextsAt + kBlueAt);
    return program;
}

/** The program of Part 3's ending. */
inline std::vector<uint8_t> makeEndingProgram() {
    constexpr std::array<TextPlace, 5> kTexts{
        {{0xd6, 27, 'A'}, {0xfe, 32, 'B'}, {0x1f8, 11, 'C'}, {0x208, 21, 'D'}, {0x818, 16, 'E'}}};
    return makeProgram(3, kTexts);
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

/** One of 64x40 for CGA, in stripes of colours that start with `color`. */
inline std::vector<uint8_t> makeStripedCgaPcx(int color) {
    constexpr int kLineBytes = 16;
    FileWriter pcx;
    pcx.u8(10).u8(5).u8(1).u8(2).u16(0).u16(0).u16(63).u16(39);
    pcx.padTo(65).u8(1).u16(kLineBytes).padTo(128);
    for (int y = 0; y < 40; ++y)
        pcx.u8(0xc0 + kLineBytes).u8(uint8_t((color + y / 8) % 4 * 0x55));
    return pcx.data;
}

/** One of 64x40 for EGA, in stripes of colours that start with `color`. */
inline std::vector<uint8_t> makeStripedPcx(int color) {
    constexpr int kLineBytes = 8;
    FileWriter pcx;
    pcx.u8(10).u8(5).u8(1).u8(1).u16(0).u16(0).u16(63).u16(39);
    pcx.padTo(65).u8(4).u16(kLineBytes).padTo(128);
    for (int y = 0; y < 40; ++y)
        for (int plane = 0; plane < 4; ++plane)
            pcx.u8(0xc0 + kLineBytes).u8((color + y / 8) >> plane & 1 ? 0xff : 0);
    return pcx.data;
}

/** A library of the first two, SKULLE.PCC for EGA and SKULLC.PCC for CGA, and striped ones by the names given, CGA's whole. */
inline std::vector<uint8_t> makeLibrary(std::initializer_list<std::string_view> striped = {},
                                        std::initializer_list<std::string_view> stripedCga = {}) {
    FileWriter file;
    file.text("pcxLib").padTo(122);
    const auto add = [&](std::string name, const std::vector<uint8_t> &picture, std::string_view extension = ".PCC") {
        const size_t start = file.data.size();
        name.resize(8, ' ');
        file.u8(1).text(name).text(extension).u8(0).u32(uint32_t(picture.size()));
        file.padTo(start + 84).add(picture);
    };
    add("SKULLE", makePcx(false));
    add("SKULLC", makePcx(true));
    int color = 1;
    for (const std::string_view name : striped)
        add(std::string(name), makeStripedPcx(color++));
    for (const std::string_view name : stripedCga) {
        const size_t dot = name.find('.');
        add(std::string(name.substr(0, dot)), makeStripedCgaPcx(color++), name.substr(dot));
    }
    return file.data;
}

} // namespace reluva::test
