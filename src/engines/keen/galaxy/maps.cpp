// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/maps.h"

#include "common/bytes.h"
#include "engines/keen/rlew.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

namespace reluva::keen::galaxy {

namespace {

constexpr size_t kPlanes = 3;
constexpr size_t kHeader = 38;
constexpr uint8_t kNear = 0xa7; // copies from so many words back
constexpr uint8_t kFar = 0xa8;  // and from so many after the start

} // namespace

Error uncarmack(std::span<const uint8_t> packed, std::vector<uint8_t> &out) {
    const Error damaged = Error::fail("it's damaged");
    out.clear();
    if (packed.size() < 2)
        return damaged;
    const size_t size = readLE16(packed.data());
    size_t at = 2;
    while (out.size() < size) {
        if (packed.size() - at < 2)
            return damaged;
        const uint8_t count = packed[at];
        const uint8_t code = packed[at + 1];
        if (code != kNear && code != kFar) {
            out.insert(out.end(), {count, code});
            at += 2;
            continue;
        }
        const size_t length = count > 0 && code == kFar ? 4 : 3;
        if (packed.size() - at < length)
            return damaged;
        if (count == 0) {
            // The word itself, whose top byte looks like a copy's.
            out.insert(out.end(), {packed[at + 2], code});
        } else {
            const size_t back = size_t(packed[at + 2]) * 2;
            if (code == kNear && back > out.size())
                return damaged;
            size_t from = code == kNear ? out.size() - back : size_t(readLE16(&packed[at + 2])) * 2;
            if (from >= out.size() || size_t(count) * 2 > size - out.size())
                return damaged;
            for (size_t i = 0; i < size_t(count) * 2; ++i)
                out.push_back(out[from++]);
        }
        at += length;
    }
    return at == packed.size() ? Error::success() : damaged;
}

Error readMaps(std::span<const uint8_t> file, const Program &program, std::vector<Map> &out) {
    out.clear();
    const auto &offsets = program.mapOffsets();
    for (size_t number = 0; number < offsets.size(); ++number) {
        const size_t at = offsets[number];
        if (at == 0)
            continue;
        const auto fault = [&] { return Error::fail("level " + std::to_string(number) + " is damaged"); };
        if (at > file.size() || file.size() - at < kHeader)
            return fault();
        const auto header = file.subspan(at, kHeader);
        Map map;
        map.number = int(number);
        map.width = readLE16(&header[18]);
        map.height = readLE16(&header[20]);
        const auto name = header.subspan(22);
        map.name.assign(name.begin(), std::find(name.begin(), name.end(), uint8_t(0)));
        const size_t cells = size_t(map.width) * size_t(map.height);
        const std::array<std::vector<uint16_t> *, kPlanes> planes = {&map.back, &map.front, &map.info};
        for (size_t plane = 0; plane < kPlanes; ++plane) {
            const size_t start = readLE32(&header[plane * 4]);
            const size_t size = readLE16(&header[12 + plane * 2]);
            if (start > file.size() || size > file.size() - start)
                return fault();
            std::vector<uint8_t> runs;
            size_t used = 0;
            // The runs start with their unpacked size, which the level's own gives too.
            if (uncarmack(file.subspan(start, size), runs) || runs.size() < 2 || readLE16(runs.data()) != cells * 2 ||
                unpackRlew(std::span<const uint8_t>(runs).subspan(2), program.mapMark(), cells, *planes[plane], used) ||
                used + 2 != runs.size())
                return fault();
        }
        const auto past = [](const std::vector<uint16_t> &layer, size_t tiles) {
            return std::any_of(layer.begin(), layer.end(), [&](uint16_t tile) { return tile >= tiles; });
        };
        if (past(map.back, program.backTiles().size()) || past(map.front, program.frontTiles().size()))
            return fault();
        out.push_back(std::move(map));
    }
    return Error::success();
}

} // namespace reluva::keen::galaxy
