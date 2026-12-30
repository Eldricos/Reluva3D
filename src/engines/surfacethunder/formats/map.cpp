// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/surfacethunder/formats/map.h"

#include "common/bytes.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <type_traits>

namespace reluva::surfacethunder {

namespace {

constexpr uint32_t kGridMark = 0xff5432dd; // (0x440001)
constexpr size_t kGridHeader = 0x41c;
constexpr uint32_t kMapMark = 0xabcdef63; // (0x43c9bd)
constexpr uint32_t kMapVersion = 0x10000000;
constexpr size_t kNumbersEnd = 0x28; // in the header, where its script's name starts (0x43ca0a)

enum RecordKind : uint32_t {
    kPlace = 1,
    kWaypointOrder = 3,
    kTriggerBox = 4,
    kModel = 5,
    kHeading = 6,
    kScript = 13,
    kTemplate = 14,
};

float readFloat(const uint8_t *p) {
    const uint32_t v = readLE32(p);
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}

/** Text to the record's end or a zero, whichever is first. */
std::string readText(const std::vector<uint8_t> &data, size_t at) {
    if (at >= data.size())
        return {};
    const char *p = reinterpret_cast<const char *>(data.data() + at);
    return std::string(p, strnlen(p, data.size() - at));
}

/** Reads what a record after the first says of a placement or template, if it's a kind known. */
template<typename Thing>
void apply(Thing &thing, const MapFile::Record &rec) {
    const std::vector<uint8_t> &d = rec.data;
    if (rec.kind == kScript && d.size() >= 4)
        thing.script = readText(d, 4);
    else if (rec.kind == kModel && d.size() >= 16)
        thing.model = readText(d, 16);
    if constexpr (std::is_same_v<Thing, MapFile::Placement>) {
        if (rec.kind == kHeading && d.size() == 4)
            thing.heading = readFloat(d.data());
        else if (rec.kind == kWaypointOrder && d.size() == 4)
            thing.order = readLE32(d.data());
        else if (rec.kind == kTriggerBox && d.size() >= 8) {
            thing.box = std::array<float, 2>{readFloat(d.data()), readFloat(d.data() + 4)};
            thing.script = readText(d, 8);
        }
    } else if (rec.kind == kTriggerBox && d.size() >= 8) {
        thing.script = readText(d, 8);
    }
    thing.records.push_back(rec);
}

} // namespace

Error parseGrid(const std::vector<uint8_t> &bytes, Grid &out) {
    out = {};
    if (bytes.size() < kGridHeader || readLE32(bytes.data() + 4) != kGridMark || readLE16(bytes.data() + 0xc) != 0x100)
        return Error::fail("not a .geo grid");
    const int w = int16_t(readLE16(bytes.data() + 0x10));
    const int h = int16_t(readLE16(bytes.data() + 0x12));
    const uint32_t at = readLE32(bytes.data() + 0x418);
    if (w <= 0 || h <= 0 || w > 1024 || h > 1024 || at > bytes.size() || (bytes.size() - at) / 8 < size_t(w) * h)
        return Error::fail(std::to_string(w) + " x " + std::to_string(h) + " tiles: past its end");
    out.w = w;
    out.h = h;
    out.tiles.resize(size_t(w) * h);
    for (size_t i = 0; i < out.tiles.size(); ++i) {
        const uint8_t *t = bytes.data() + at + 8 * i;
        const uint32_t word = readLE32(t);
        out.tiles[i] = {uint16_t(word & 0xfff), uint8_t((word >> 12) & 3), (word & 0x4000) != 0, readFloat(t + 4)};
    }
    return Error::success();
}

Error parseMap(const std::vector<uint8_t> &bytes, MapFile &out) {
    out = {};
    // The first word must be 0 (0x43c97e), then the rest of the header's length.
    if (bytes.size() < 8 || readLE32(bytes.data()) != 0)
        return Error::fail("not a .gmb map");
    const uint32_t len = readLE32(bytes.data() + 4);
    if (len < 0x10 || bytes.size() - 8 < len)
        return Error::fail("its header is cut short");
    const uint8_t *h = bytes.data() + 8;
    if (readLE32(h) != kMapMark || readLE32(h + 4) != kMapVersion)
        return Error::fail("not a .gmb map of the version seen");
    const uint32_t records = readLE32(h + 0xc);
    for (size_t at = 0x10; at + 4 <= std::min<size_t>(len, kNumbersEnd); at += 4)
        out.counts.push_back(readLE32(h + at));
    if (len > kNumbersEnd)
        out.script.assign(reinterpret_cast<const char *>(h + kNumbersEnd),
                          strnlen(reinterpret_cast<const char *>(h + kNumbersEnd), len - kNumbersEnd));

    size_t at = 8 + len;
    while (bytes.size() - at >= 8) {
        MapFile::Record rec;
        rec.kind = readLE32(bytes.data() + at);
        const uint32_t n = readLE32(bytes.data() + at + 4);
        if (bytes.size() - at - 8 < n)
            return Error::fail("record " + std::to_string(out.records.size()) + " runs past the end");
        rec.data.assign(bytes.begin() + long(at + 8), bytes.begin() + long(at + 8 + n));
        at += 8 + n;
        out.records.push_back(std::move(rec));
    }
    if (at != bytes.size())
        return Error::fail(std::to_string(bytes.size() - at) + " bytes after its records");
    if (out.records.size() != records)
        return Error::fail(std::to_string(out.records.size()) + " records, not the " + std::to_string(records) +
                           " its header says");

    for (const MapFile::Record &rec : out.records) {
        const std::vector<uint8_t> &d = rec.data;
        if (rec.kind == kPlace) {
            if (d.size() != 28)
                return Error::fail("a placement of " + std::to_string(d.size()) + " bytes");
            MapFile::Placement p;
            p.position = {readFloat(d.data()), readFloat(d.data() + 4), readFloat(d.data() + 8)};
            p.sort = readLE32(d.data() + 12);
            p.templateId = readLE32(d.data() + 16);
            p.group = readLE32(d.data() + 20);
            p.id = readLE32(d.data() + 24);
            out.placements.push_back(std::move(p));
        } else if (rec.kind == kTemplate && d.size() == 4) {
            out.templates.push_back({readLE32(d.data()), {}, {}, {}});
        } else if (!out.placements.empty()) {
            apply(out.placements.back(), rec);
        } else if (!out.templates.empty()) {
            apply(out.templates.back(), rec);
        }
    }
    return Error::success();
}

} // namespace reluva::surfacethunder
