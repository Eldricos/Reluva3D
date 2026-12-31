// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/formats/level.h"

#include "engines/factor5/formats/read.h"

#include <utility>

namespace reluva::factor5 {

namespace {

constexpr size_t kRecordHeader = 28;
constexpr size_t kPathHeader = 40;
constexpr uint32_t kClassMask = 0xff; // of a kind's third byte: the fourth has a flag in it

struct ListPlace {
    size_t header; // where the header has its count and its place
    uint32_t kindClass;
};

constexpr std::array<ListPlace, Level::kLists> kListPlaces = {{{0, 0}, {16, 2}, {24, 3}, {48, 6}, {56, 7}}};
constexpr size_t kNamesPlace = 64;

Vector readVector(const uint8_t *p) {
    return {readFloat(p), readFloat(p + 4), readFloat(p + 8)};
}

bool readRecord(std::span<const uint8_t> record, Level::List list, Level::Record &out) {
    const size_t names = readLE32(&record[12]);
    out.kind = readLE32(record.data());
    out.position = readVector(&record[16]);
    if (names > record.size())
        return false;
    if (names)
        out.name = readName(record, names, record.size() - names);
    if (list == Level::List::kObjects || list == Level::List::kBoxes) {
        if (record.size() < 52)
            return false;
        out.rotation = readVector(&record[28]);
        out.scale = readVector(&record[40]);
    } else if (list == Level::List::kSpheres) {
        if (record.size() < 32)
            return false;
        const float radius = readFloat(&record[28]);
        out.scale = {radius, radius, radius};
    }
    return true;
}

bool readPath(std::span<const uint8_t> record, Level::Path &out) {
    if (record.size() < kPathHeader)
        return false;
    const size_t count = readLE32(&record[28]);
    const size_t points = readLE32(&record[32]);
    out.length = readFloat(&record[36]);
    if (count < 2 || !inside(record, points, uint64_t(count) * 12) ||
        !inside(record, points + count * 12, uint64_t(count - 2) * 4))
        return false;
    for (size_t i = 0; i < count; ++i)
        out.points.push_back(readVector(&record[points + i * 12]));
    for (size_t i = 0; i + 2 < count; ++i)
        out.knots.push_back(readFloat(&record[points + count * 12 + i * 4]));
    return true;
}

} // namespace

Error parseLevel(std::span<const uint8_t> data, Level &out) {
    out = {};
    const Error damaged = Error::fail("The level's objects are damaged");
    if (data.size() < kLevelHeader)
        return damaged;
    // Each list starts where the one before it ends, and its records follow
    // its table in order.
    size_t at = kLevelHeader;
    for (size_t l = 0; l < Level::kLists; ++l) {
        const size_t count = readLE32(&data[kListPlaces[l].header]);
        const size_t start = readLE32(&data[kListPlaces[l].header + 4]);
        if (start != at || !inside(data, start, uint64_t(count) * 4))
            return damaged;
        at += count * 4;
        for (size_t i = 0; i < count; ++i) {
            if (start + readLE32(&data[start + i * 4]) != at || !inside(data, at, kRecordHeader))
                return damaged;
            const uint8_t *p = &data[at];
            const size_t size = readLE32(p + 8);
            if ((readLE32(p) >> 16 & kClassMask) != kListPlaces[l].kindClass || readLE32(p + 4) != i ||
                size < kRecordHeader || !inside(data, at, size))
                return damaged;
            Level::Record record;
            record.offset = at;
            record.size = size;
            if (!readRecord(data.subspan(at, size), Level::List(l), record))
                return damaged;
            out.lists[l].push_back(std::move(record));
            if (Level::List(l) == Level::List::kPaths) {
                Level::Path path;
                if (!readPath(data.subspan(at, size), path))
                    return damaged;
                out.paths.push_back(std::move(path));
            }
            at += size;
        }
    }
    // The table of names ends the file.
    const size_t names = readLE32(&data[kNamesPlace]);
    if (names < kLevelNameTable || readLE32(&data[kNamesPlace + 4]) != at || data.size() - at != names)
        return damaged;
    return Error::success();
}

} // namespace reluva::factor5
