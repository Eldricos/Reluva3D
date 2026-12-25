// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/formats/worlds.h"

#include "common/fs.h"
#include "common/maths.h"

namespace reluva::zero {

namespace {

constexpr size_t kTransformSize = 48;

void addProperty(const UcfbChunk &chunk, Properties &out) {
    if (chunk.size >= 4)
        out.emplace_back(chunk.u32(0), chunk.text(4));
}

// What an "inst", "regn", "BARR" or "Hint" holds, in much the same way.
struct Placed {
    std::string type;
    std::string name;
    gfx::Mat4 place{};
    gfx::Vec3 size{};
    uint32_t flags = 0;
    Properties properties;
};

bool readPlaced(const UcfbChunk &chunk, Placed &out) {
    UcfbReader reader(chunk);
    UcfbChunk c;
    bool placed = false;
    while (reader.next(c)) {
        if (c.tag == tag("PROP"))
            addProperty(c, out.properties);
        if (c.tag != tag("INFO"))
            continue;
        UcfbReader info(c);
        UcfbChunk part;
        while (info.next(part)) {
            if (part.tag == tag("TYPE")) {
                out.type = part.text();
            } else if (part.tag == tag("NAME")) {
                out.name = part.text();
            } else if (part.tag == tag("XFRM") && part.size >= kTransformSize) {
                out.place = readTransform(part, 0);
                placed = true;
            } else if (part.tag == tag("SIZE") && part.size >= 12) {
                out.size = {part.f32(0), part.f32(4), part.f32(8)};
            } else if (part.tag == tag("FLAG")) {
                out.flags = part.u32(0);
            }
        }
        if (info.err())
            return false;
    }
    return !reader.err() && placed;
}

WorldRegion::Shape shapeOf(const std::string &type) {
    const std::string shape = fs::toLower(type);
    return shape == "sphere"     ? WorldRegion::Shape::kSphere
           : shape == "cylinder" ? WorldRegion::Shape::kCylinder
                                 : WorldRegion::Shape::kBox;
}

WorldHint::Kind hintOf(const std::string &type) {
    return WorldHint::Kind(type.empty() ? 0 : type.front() - '0');
}

} // namespace

float WorldRegion::radius() const {
    return maths::hypot(size[0], size[1], size[2]);
}

bool WorldRegion::contains(const gfx::Vec3 &point) const {
    const gfx::Vec3 to{point[0] - place[12], point[1] - place[13], point[2] - place[14]};
    if (shape == Shape::kSphere)
        return maths::hypot(to[0], to[1], to[2]) <= radius();
    const auto along = [&](size_t axis) {
        return to[0] * place[axis * 4] + to[1] * place[axis * 4 + 1] + to[2] * place[axis * 4 + 2];
    };
    if (std::abs(along(1)) >= size[1])
        return false;
    if (shape == Shape::kCylinder) // round its second axis, as wide as the others' corner (0x606539)
        return maths::hypot(along(0), along(2), 0.0f) <= maths::hypot(size[0], size[2], 0.0f);
    return std::abs(along(0)) < size[0] && std::abs(along(2)) < size[2];
}

std::string valueOf(const Properties &properties, std::string_view name) {
    const uint32_t hash = hashName(name);
    for (auto it = properties.rbegin(); it != properties.rend(); ++it)
        if (it->first == hash)
            return it->second;
    return {};
}

std::string ObjectClass::value(std::string_view property) const {
    return valueOf(properties, property);
}

Error readClass(const UcfbChunk &chunk, ObjectClass &out) {
    out = {};
    UcfbReader reader(chunk);
    UcfbChunk c;
    while (reader.next(c)) {
        if (c.tag == tag("TYPE"))
            out.name = c.text();
        else if (c.tag == tag("BASE"))
            out.base = c.text();
        else if (c.tag == tag("PROP"))
            addProperty(c, out.properties);
    }
    return reader.err() || out.name.empty() ? Error::fail("a class that can't be read") : Error::success();
}

Error readWorld(const UcfbChunk &chunk, World &out) {
    out = {};
    UcfbReader reader(chunk);
    UcfbChunk c;
    while (reader.next(c)) {
        if (c.tag == tag("NAME"))
            out.name = c.text();
        else if (c.tag == tag("TNAM"))
            out.terrain = c.text();
        else if (c.tag == tag("SNAM"))
            out.sky = c.text();
        const bool thing = c.tag == tag("inst");
        const bool region = c.tag == tag("regn");
        const bool barrier = c.tag == tag("BARR");
        if (!thing && !region && !barrier && c.tag != tag("Hint"))
            continue;
        Placed placed;
        if (!readPlaced(c, placed) || (thing && placed.type.empty()))
            return Error::fail(out.name + ": " + (region ? "a region" : "something") + " in it has no place");
        if (region)
            out.regions.push_back({shapeOf(placed.type), std::move(placed.name), placed.place, placed.size,
                                   std::move(placed.properties)});
        else if (barrier) {
            placed.place[14] = -placed.place[14]; // the files have only theirs mirrored (0x4161f6)
            out.barriers.push_back({std::move(placed.name), placed.place, placed.size, placed.flags});
        } else if (thing)
            out.objects.push_back(
                {std::move(placed.type), std::move(placed.name), placed.place, std::move(placed.properties)});
        else
            out.hints.push_back(
                {hintOf(placed.type), std::move(placed.name), placed.place, std::move(placed.properties)});
    }
    return reader.err() ? Error::fail(out.name + ": it's cut short") : Error::success();
}

} // namespace reluva::zero
