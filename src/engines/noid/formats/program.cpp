// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/noid/formats/program.h"

#include "common/bytes.h"
#include "common/zip.h"

#include <algorithm>
#include <utility>

namespace reluva::noid {

namespace {

constexpr size_t kDataSegment = 0x1131;
constexpr size_t kParagraph = 16;

// Where the tables are in the data segment, and how many entries those
// without an end of their own have.
constexpr size_t kStoreyY = 0x0094; // from storey 1; entry 0 isn't used
constexpr size_t kMostNoids = 0x03d0;
constexpr size_t kWaves = 0x03e8;
constexpr size_t kTrapDoors = 0x0a0a;
constexpr size_t kTrapDoorRow = 14;
constexpr size_t kKeys = 0x0b92;
constexpr size_t kKeyRow = 13;
constexpr size_t kDoors = 0x0c1a;
constexpr size_t kDoorY = 0x0c5c;
constexpr int kDoorAbove = 5; // how much higher they're drawn (068b:0001)
constexpr size_t kPlayerAnimations = 0x0c62;
constexpr size_t kNoidAnimations = 0x104a;
constexpr size_t kAnimationSize = 40;
constexpr size_t kFurniture = 0x1432;
constexpr size_t kPhones = 0x1488;
constexpr size_t kTunes = 0x57da;
constexpr size_t kTablesEnd = kTunes + size_t(kSongs) * 4;

// The rows the game has room for on a floor: it copies them there without
// counting (0258:0003, 0969:0006).
constexpr size_t kMostWaves = 10;
constexpr size_t kMostFurniture = 10;
constexpr size_t kMostKeys = 3;
constexpr size_t kMostTrapDoors = 4;
constexpr size_t kMostPhones = 4;

class Reader {
public:
    explicit Reader(std::span<const uint8_t> data) : _data(data) {}

    // Past the end everything is 0, which every table ends with or refuses.
    int byte(size_t at) const { return at < _data.size() ? _data[at] : 0; }
    int word(size_t at) const { return int16_t(byte(at) | byte(at + 1) << 8); }
    size_t size() const { return _data.size(); }

private:
    std::span<const uint8_t> _data;
};

bool isFloor(int n) {
    return n >= 0 && n < kFloors;
}
bool isStorey(int n) {
    return n >= 1 && n <= kStoreys;
}

void readAnimations(const Reader &in, size_t at, std::array<Animation, kAnimations> &out) {
    for (Animation &animation : out) {
        // Both count from 1.
        const int first = in.byte(at);
        for (size_t i = 1; first && i < kAnimationSize && in.byte(at + i); ++i)
            animation.push_back(first + in.byte(at + i) - 2);
        at += kAnimationSize;
    }
}

Error readWaves(const Reader &in, ProgramTables &out) {
    for (size_t at = kWaves; in.word(at); at += 12) {
        const int floor = in.word(at);
        const int side = in.word(at + 4);
        const int kind = in.word(at + 6);
        const Wave wave = {in.word(at + 2), side == -1, NoidKind(kind), in.word(at + 8), in.word(at + 10)};
        if (!isFloor(floor) || !isStorey(wave.storey) || (side != 1 && side != -1) || kind < int(NoidKind::kWalking) ||
            kind > int(NoidKind::kPlane) || wave.chance < 1 || out.floors[size_t(floor)].waves.size() == kMostWaves)
            return Error::fail("its Noids make no sense");
        out.floors[size_t(floor)].waves.push_back(wave);
    }
    return Error::success();
}

Error readThings(const Reader &in, ProgramTables &out) {
    for (size_t at = kFurniture; in.word(at) != -1; at += 8) {
        const int floor = in.word(at);
        const Furniture thing = {in.word(at + 2), in.word(at + 4), in.word(at + 6)};
        if (at >= in.size() || !isFloor(floor) || thing.picture < 1 ||
            out.floors[size_t(floor)].furniture.size() == kMostFurniture)
            return Error::fail("its furniture makes no sense");
        out.floors[size_t(floor)].furniture.push_back(thing);
    }
    // These two are stored a column at a time.
    for (size_t i = 0; i < kKeyRow && in.word(kKeys + i * 2); ++i) {
        const auto column = [&](size_t n) { return in.word(kKeys + (n * kKeyRow + i) * 2); };
        if (!isFloor(column(0)) || out.floors[size_t(column(0))].keys.size() == kMostKeys)
            return Error::fail("its keys make no sense");
        out.floors[size_t(column(0))].keys.push_back({column(1), column(2)});
    }
    for (size_t i = 0; i < kTrapDoorRow && in.word(kTrapDoors + i * 2); ++i) {
        const auto column = [&](size_t n) { return in.word(kTrapDoors + (n * kTrapDoorRow + i) * 2); };
        if (!isFloor(column(0)) || !isStorey(column(1)) ||
            out.floors[size_t(column(0))].trapDoors.size() == kMostTrapDoors)
            return Error::fail("its trap doors make no sense");
        out.floors[size_t(column(0))].trapDoors.push_back({column(1), column(2)});
    }
    for (size_t at = kPhones; in.word(at); at += 8) {
        const int floor = in.word(at);
        const int storey = in.word(at + 2);
        const int kind = in.word(at + 6);
        if (!isFloor(floor) || !isStorey(storey) || kind < int(PhoneKind::kBomb) || kind > int(PhoneKind::kLastDoor) ||
            out.floors[size_t(floor)].phones.size() == kMostPhones)
            return Error::fail("its phones make no sense");
        out.floors[size_t(floor)].phones.push_back({storey, in.word(at + 4), PhoneKind(kind)});
    }
    return Error::success();
}

Error readTunes(const Reader &in, ProgramTables &out) {
    for (size_t i = 0; i < out.tunes.size(); ++i) {
        size_t at = size_t(uint16_t(in.word(kTunes + i * 4)));
        for (; in.word(at + 2); at += 4)
            out.tunes[i].push_back({uint16_t(in.word(at)), uint16_t(in.word(at + 2))});
        if (at + 4 > in.size() || out.tunes[i].empty())
            return Error::fail("its tunes make no sense");
        // The end is a note too, for the tick before the tune starts again (0cc8:01c6).
        out.tunes[i].push_back({uint16_t(in.word(at)), 1});
    }
    return Error::success();
}

} // namespace

std::string floorPictureFile(int floor) {
    if (floor == kStreet)
        return "GROUND.XYZ";
    return floor == kRoof ? "ROOF.XYZ" : "FLOOR" + std::to_string(floor - 1) + ".XYZ";
}

Error readProgram(std::span<const uint8_t> exe, ProgramTables &out) {
    if (crc32(exe.data(), exe.size()) != kKnownProgramCrc)
        return Error::fail("isn't version 1.1's, the only one whose tables Reluva can find");
    const size_t header = readLE16(&exe[8]) * kParagraph;
    return readTables(exe.subspan(header + kDataSegment * kParagraph), out);
}

Error readTables(std::span<const uint8_t> data, ProgramTables &out) {
    if (data.size() < kTablesEnd)
        return Error::fail("cut short");
    const Reader in(data);
    ProgramTables tables;
    for (size_t i = 0; i < size_t(kStoreys); ++i) {
        tables.storeyY[i] = in.word(kStoreyY + (i + 1) * 2);
        tables.doorY[i] = in.word(kDoorY + (size_t(kStoreys) - 1 - i) * 2) - kDoorAbove; // stored from the top
    }
    readAnimations(in, kPlayerAnimations, tables.player);
    readAnimations(in, kNoidAnimations, tables.noids);
    for (size_t floor = 0; floor < tables.floors.size(); ++floor) {
        Floor &f = tables.floors[floor];
        f.mostNoids = in.word(kMostNoids + floor * 2);
        if (floor == size_t(kRoof))
            continue; // it has no doors
        for (size_t i = 0; i < size_t(kStoreys); ++i) {
            const size_t row = kDoors + floor * 6 + size_t(kStoreys) - 1 - i;
            f.doors.shutLeft[i] = in.byte(row) != 0;
            f.doors.shutRight[i] = in.byte(row + size_t(kStoreys)) != 0;
        }
    }
    if (Error e = readWaves(in, tables))
        return e;
    if (Error e = readThings(in, tables))
        return e;
    if (Error e = readTunes(in, tables))
        return e;
    out = std::move(tables);
    return Error::success();
}

} // namespace reluva::noid
