// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/formats/rooms.h"

#include "common/bytes.h"
#include "engines/paganitzu/formats/bsave.h"
#include "graphics/draw.h"

#include <algorithm>

namespace reluva::paganitzu {

namespace {

constexpr size_t kCells = std::tuple_size_v<Room>;
// BASIC's arrays start at 0, and the game counts cells from 1: each room has a word before its first.
constexpr size_t kRoomWords = kCells + 1;

// The numbers the tables are at.
constexpr size_t kDrawOrder = 21;
constexpr size_t kCellLefts = 22;
constexpr size_t kCellTops = 23;

bool isTable(size_t number) {
    return number >= kDrawOrder && number <= kCellTops;
}

// What each part's routine that draws a cell has for each kind of thing: 0986:1f1f in paga1.002, 0cee:22da in
// paga2.002 and 0bc7:2437 in paga3.002.
constexpr std::array<uint8_t, 50> kTiles1{27, 37, 38, 39, 40, 37, 38, 39, 40, 18, 30, 28, 4,  65, 66, 67, 68,
                                          69, 70, 71, 72, 73, 74, 75, 76, 77, 79, 81, 82, 47, 49, 53, 51, 55,
                                          59, 57, 61, 63, 41, 41, 41, 41, 91, 92, 10, 27, 26, 25, 90, 27};
constexpr std::array<uint8_t, 92> kTiles2{99, 42, 43, 44, 45, 42, 42, 42, 42, 43, 43, 43, 43, 42, 43, 44, 45, 58, 60,
                                          62, 64, 66, 68, 70, 72, 74, 92, 46, 76, 51, 98, 49, 99, 99, 99, 99, 51, 99,
                                          99, 99, 4,  8,  6,  10, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 94, 94, 94,
                                          94, 94, 95, 95, 95, 95, 95, 89, 89, 99, 93, 37, 37, 37, 37, 37, 37, 37, 37,
                                          37, 37, 96, 96, 96, 96, 96, 97, 97, 97, 97, 97, 77, 78, 79, 80};
constexpr std::array<uint8_t, 57> kTiles3{99, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47,
                                          48, 74, 58, 60, 62, 64, 66, 68, 70, 72, 25, 49, 86, 56, 57, 90, 91, 92, 93,
                                          99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 88, 84, 98, 56, 57, 98, 99, 89};

// Part 1 takes these out of the room as it starts and remembers where they were (0000:07d4 in paga1.002).
constexpr int kFirstHidden = 71;
constexpr int kLastHidden = 82;

} // namespace

Error Rooms::read(std::span<const uint8_t> file) {
    _rooms.clear();
    std::vector<uint8_t> data;
    if (Error err = readBsave(file, data))
        return err;
    constexpr size_t kRoomBytes = kRoomWords * 2;
    if (data.size() % kRoomBytes != 0 || data.size() / kRoomBytes <= kCellTops)
        return Error::fail("doesn't hold a whole number of rooms, and their tables");
    std::vector<Room> rooms(data.size() / kRoomBytes);
    for (size_t number = 0; number < rooms.size(); ++number)
        for (size_t cell = 0; cell < kCells; ++cell)
            rooms[number][cell] = readLE16(&data[number * kRoomBytes + (cell + 1) * 2]);
    Room order = rooms[kDrawOrder];
    std::ranges::stable_sort(order);
    for (size_t cell = 0; cell < kCells; ++cell) {
        const int column = int(cell) % kRoomColumns;
        const int row = int(cell) / kRoomColumns;
        if (order[cell] != cell + 1 || rooms[kCellLefts][cell] != kRoomLeft + column * kCellSize ||
            rooms[kCellTops][cell] != row * kCellSize)
            return Error::fail("has a table that isn't the game's");
    }
    _drawOrder = rooms[kDrawOrder];
    for (uint16_t &cell : _drawOrder)
        --cell;
    _rooms = std::move(rooms);
    return Error::success();
}

const Room *Rooms::room(size_t number) const {
    if (number >= _rooms.size() || isTable(number))
        return nullptr;
    const Room &room = _rooms[number];
    return std::ranges::all_of(room, [](uint16_t kind) { return kind == 0; }) ? nullptr : &room;
}

std::optional<int> tileOf(int part, int kind) {
    const auto from = [&](std::span<const uint8_t> tiles) {
        return kind >= 0 && size_t(kind) < tiles.size() ? std::optional<int>(tiles[size_t(kind)]) : std::nullopt;
    };
    if (part == 1)
        return kind >= kFirstHidden && kind <= kLastHidden ? kTiles1[0] : from(kTiles1);
    if (part == 2)
        return from(kTiles2);
    return part == 3 ? from(kTiles3) : std::nullopt;
}

Surface drawRoom(int part, const Room &room, const std::vector<Surface> &tiles) {
    Surface out;
    out.create(kRoomColumns * kCellSize, kRoomRows * kCellSize, PixelFormat::kCLUT8);
    for (int cell = 0; cell < int(room.size()); ++cell) {
        const std::optional<int> tile = tileOf(part, room.at(size_t(cell)));
        if (tile && size_t(*tile) < tiles.size())
            draw::blit(out, tiles[size_t(*tile)], cell % kRoomColumns * kCellSize, cell / kRoomColumns * kCellSize);
    }
    return out;
}

} // namespace reluva::paganitzu
