// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/formats/routes.h"

#include "common/bytes.h"
#include "common/maths.h"

#include <algorithm>

namespace reluva::zero {

namespace {

constexpr size_t kNodeSize = 28;
constexpr size_t kNameSize = 16;
constexpr size_t kMostWays = 8;
constexpr uint8_t kNoWay = 0xff;
constexpr size_t kHubSize = kNameSize + 16 + kMostWays;
constexpr size_t kConnectionSize = kNameSize + 6;

std::string nameAt(const UcfbChunk &chunk, size_t at) {
    return UcfbChunk{0, chunk.data + at, kNameSize}.text();
}

bool readPath(const UcfbChunk &chunk, MapPath &out) {
    UcfbReader reader(chunk);
    UcfbChunk c;
    size_t count = 0;
    while (reader.next(c)) {
        if (c.tag == tag("NAME")) {
            out.name = c.text();
        } else if (c.tag == tag("INFO") && c.size >= 2) {
            count = readLE16(c.data);
        } else if (c.tag == tag("PNTS")) {
            if (c.size != count * kNodeSize)
                return false;
            for (size_t at = 0; at < c.size; at += kNodeSize) {
                const float w = c.f32(at + 12);
                const float x = c.f32(at + 16);
                const float y = c.f32(at + 20);
                const float z = c.f32(at + 24);
                out.nodes.push_back({{c.f32(at), c.f32(at + 4), c.f32(at + 8)},
                                     maths::atan2(2 * (x * z + w * y), 1 - 2 * (x * x + y * y))});
            }
        }
    }
    return !reader.err() && out.nodes.size() == count;
}

} // namespace

Error readPaths(const UcfbChunk &chunk, std::vector<MapPath> &out) {
    UcfbReader reader(chunk);
    UcfbChunk c;
    while (reader.find(tag("path"), c)) {
        MapPath path;
        if (!readPath(c, path))
            return Error::fail("a path that can't be read: " + path.name);
        out.push_back(std::move(path));
    }
    return reader.err() ? Error::fail("paths cut short") : Error::success();
}

Error RoutePlan::read(const UcfbChunk &chunk) {
    *this = {};
    const Error bad = Error::fail("a map's routes that can't be read");
    UcfbChunk info;
    UcfbChunk hubs;
    UcfbChunk connections;
    if (!findChunk(chunk, tag("INFO"), info) || !findChunk(chunk, tag("NODE"), hubs) ||
        !findChunk(chunk, tag("ARCS"), connections) || info.size < 6)
        return bad;
    const size_t count = readLE16(info.data);
    const size_t ways = readLE16(info.data + 2);
    _sizes = readLE16(info.data + 4);
    const size_t hubSize = kHubSize + count * _sizes * 4;
    if (hubs.size != count * hubSize || connections.size != ways * kConnectionSize)
        return bad;
    for (size_t at = 0; at < connections.size; at += kConnectionSize) {
        Connection way;
        way.name = nameAt(connections, at);
        way.from = connections.data[at + kNameSize];
        way.to = connections.data[at + kNameSize + 1];
        way.flags = connections.u32(at + kNameSize + 2);
        if (size_t(std::max(way.from, way.to)) >= count)
            return bad;
        _connections.push_back(std::move(way));
    }
    for (size_t at = 0; at < hubs.size; at += hubSize) {
        Hub hub;
        hub.name = nameAt(hubs, at);
        hub.place = {hubs.f32(at + kNameSize), hubs.f32(at + kNameSize + 4), hubs.f32(at + kNameSize + 8)};
        hub.radius = hubs.f32(at + kNameSize + 12);
        for (size_t i = 0; i < kMostWays; ++i) {
            const uint8_t way = hubs.data[at + kNameSize + 16 + i];
            if (way == kNoWay)
                continue;
            if (way >= ways || i != hub.ways.size())
                return bad;
            hub.ways.push_back(way);
        }
        _hubs.push_back(std::move(hub));
        for (size_t i = 0; i < count * _sizes; ++i)
            _next.push_back(hubs.u32(at + kHubSize + i * 4));
    }
    return Error::success();
}

std::vector<RoutePlan::Choice> RoutePlan::choices(int from, int to, MoverSize size) const {
    std::vector<Choice> out;
    if (size_t(std::max(from, to)) >= _hubs.size() || from < 0 || to < 0 || size_t(size) >= _sizes)
        return out;
    const std::vector<int> &ways = _hubs[size_t(from)].ways;
    const uint32_t packed = _next[(size_t(from) * _sizes + size_t(size)) * _hubs.size() + size_t(to)];
    // A byte each: the way's place among the hub's, and its share (0x4cbad0).
    for (uint32_t left = packed; left != 0; left >>= 8) {
        const size_t way = left & 7;
        const int share = int(left >> 3 & 31);
        if (way < ways.size() && share > 0)
            out.push_back({ways[way], share});
    }
    return out;
}

} // namespace reluva::zero
