// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/lithtech/formats/world.h"

#include <algorithm>
#include <utility>

namespace reluva::lithtech {

namespace {

constexpr uint32_t kVersion = 127;
constexpr size_t kHeaderTail = 36;       // after the editor's note: 20 as a float, then nothing
constexpr uint16_t kSharedLeaf = 0xffff; // in place of a count
constexpr uint8_t kHasEffect = 1;

// How many of each thing a part has, in the order the file says them.
struct Counts {
    uint32_t points = 0;
    uint32_t planes = 0;
    uint32_t surfaces = 0;
    uint32_t portals = 0;
    uint32_t polygons = 0;
    uint32_t leaves = 0;
    uint32_t corners = 0;
    uint32_t seenBytes = 0;
    uint32_t seenLists = 0;
    uint32_t nodes = 0;
    uint32_t leafPolygons = 0;
};

// Makes room for `n` things of at least `each` bytes, if there can be as many.
template<typename T>
void makeRoom(Reader &in, std::vector<T> &out, size_t n, size_t each) {
    if (n > in.left() / each)
        in.fail();
    else
        out.resize(n);
}

void readProperty(Reader &in, WorldProperty &out) {
    out.name = in.text();
    out.type = WorldProperty::Type(in.u8());
    in.u32(); // flags, not known
    const size_t size = in.u16();
    const size_t end = in.at() + size;
    const auto floats = [&](size_t n) {
        for (size_t i = 0; i < n; ++i)
            out.numbers[i] = in.f32();
    };
    switch (out.type) {
    case WorldProperty::Type::kText:
        out.text = in.text();
        break;
    case WorldProperty::Type::kVector:
    case WorldProperty::Type::kColour:
        floats(3);
        break;
    case WorldProperty::Type::kFloat:
    case WorldProperty::Type::kFlags:
        floats(1);
        break;
    case WorldProperty::Type::kYesNo:
        out.numbers[0] = in.u8() != 0 ? 1.0f : 0.0f;
        break;
    case WorldProperty::Type::kRotation:
        floats(4);
        break;
    default:
        in.fail();
    }
    if (in.at() != end)
        in.fail();
}

void readObjects(Reader &in, std::vector<WorldObject> &out) {
    out.resize(in.count(8));
    for (WorldObject &object : out) {
        const size_t size = in.u16();
        const size_t end = in.at() + size;
        object.type = in.text();
        object.properties.resize(in.count(9));
        for (WorldProperty &property : object.properties)
            readProperty(in, property);
        if (in.at() != end)
            in.fail();
    }
}

// What can be seen from each place in the tree, and the polygons in it:
// for drawing no more than needed, so only counted here.
void readLeaves(Reader &in, const Counts &counts) {
    uint32_t bytes = 0;
    uint32_t lists = 0;
    uint32_t polygons = 0;
    for (uint32_t i = 0; i < counts.leaves && in.ok(); ++i) {
        const uint16_t n = in.u16();
        if (n == kSharedLeaf) {
            in.u16(); // the leaf whose lists it has too
        } else {
            for (uint16_t j = 0; j < n && in.ok(); ++j) {
                in.u16();
                const uint16_t size = in.u16();
                in.take(size);
                bytes += size;
            }
            lists += n;
        }
        const uint16_t refs = in.u16();
        in.take(size_t(refs) * 4);
        polygons += refs;
        in.f32();
    }
    if (bytes != counts.seenBytes || lists != counts.seenLists || polygons != counts.leafPolygons)
        in.fail();
}

void readTextures(Reader &in, std::vector<std::string> &out) {
    const size_t bytes = in.u32();
    const size_t count = in.u32();
    const uint8_t *names = in.take(bytes);
    if (!names)
        return;
    const uint8_t *const end = names + bytes;
    while (names != end) {
        const uint8_t *nul = std::find(names, end, uint8_t(0));
        if (nul == end)
            break;
        out.emplace_back(names, nul);
        names = nul + 1;
    }
    if (names != end || out.size() != count)
        in.fail();
}

void readSurface(Reader &in, WorldSurface &out) {
    out.origin = in.vec3();
    for (Vec3 &axis : out.axes)
        axis = in.vec3();
    for (Vec3 &axis : out.lightAxes)
        axis = in.vec3();
    in.take(12); // white, in most
    out.texture = in.u16();
    out.plane = in.u32();
    out.flags = in.u32();
    in.take(4);
    if (in.u8() == kHasEffect) {
        out.effect = in.text();
        out.effectValue = in.text();
    }
    in.take(4);
}

void readCorners(Reader &in, std::vector<WorldPolygon::Corner> &out) {
    for (WorldPolygon::Corner &corner : out) {
        corner.point = in.u16();
        corner.light.r = in.u8();
        corner.light.g = in.u8();
        corner.light.b = in.u8();
    }
}

void readLight(Reader &in, WorldPart &part) {
    in.u32(); // not known
    for (WorldPolygon &polygon : part.polygons)
        polygon.lightOrigin = in.vec3();
    const size_t size = in.u32();
    const size_t start = in.at();
    for (WorldPolygon &polygon : part.polygons) {
        if ((part.surfaces[polygon.surface].flags & kSurfaceLightmap) == 0)
            continue;
        polygon.lightWidth = in.u8();
        polygon.lightHeight = in.u8();
        makeRoom(in, polygon.light, size_t(polygon.lightWidth) * polygon.lightHeight, 2);
        for (uint16_t &pixel : polygon.light)
            pixel = in.u16();
        if (!in.ok())
            return;
    }
    if (in.at() - start != size)
        in.fail();
}

bool pointsInside(const WorldPart &part) {
    for (const WorldSurface &surface : part.surfaces)
        if (surface.texture >= part.textures.size() || surface.plane >= part.planes.size())
            return false;
    for (const WorldPolygon &polygon : part.polygons)
        for (const auto *corners : {&polygon.corners, &polygon.joined})
            for (const WorldPolygon::Corner &corner : *corners)
                if (corner.point >= part.points.size())
                    return false;
    return true;
}

// A part, up to where the next starts: `end`, which only it says.
void readPart(Reader &in, size_t end, WorldPart &out) {
    in.take(32); // nothing in any
    out.flags = in.u32();
    out.name = in.text();
    const size_t lightAt = in.u32();
    Counts counts;
    for (uint32_t *count :
         {&counts.points, &counts.planes, &counts.surfaces, &counts.portals, &counts.polygons, &counts.leaves,
          &counts.corners, &counts.seenBytes, &counts.seenLists, &counts.nodes, &counts.leafPolygons})
        *count = in.u32();
    out.low = in.vec3();
    out.high = in.vec3();
    in.vec3(); // its middle, which the box has had added once more
    readTextures(in, out.textures);
    makeRoom(in, out.polygons, counts.polygons, 2);
    size_t corners = 0;
    for (WorldPolygon &polygon : out.polygons) {
        polygon.corners.resize(in.u8());
        polygon.joined.resize(in.u8());
        corners += polygon.corners.size();
    }
    if (corners != counts.corners)
        in.fail();
    readLeaves(in, counts);
    out.leaves = counts.leaves;
    makeRoom(in, out.planes, counts.planes, 16);
    for (WorldPlane &plane : out.planes) {
        plane.normal = in.vec3();
        plane.distance = in.f32();
    }
    makeRoom(in, out.surfaces, counts.surfaces, 91);
    for (WorldSurface &surface : out.surfaces)
        readSurface(in, surface);
    for (WorldPolygon &polygon : out.polygons) {
        in.take(12); // its lightmap's size in units, and what the editor left
        polygon.surface = in.u32();
        if (polygon.surface >= out.surfaces.size())
            in.fail();
        readCorners(in, polygon.corners);
        readCorners(in, polygon.joined);
        if (!in.ok())
            return;
    }
    out.nodes = counts.nodes;
    in.take(size_t(counts.nodes) * 34);
    for (uint32_t i = 0; i < counts.portals && in.ok(); ++i) {
        in.text();
        in.take(30);
    }
    makeRoom(in, out.points, counts.points, 12);
    for (Vec3 &point : out.points)
        point = in.vec3();
    // What's in each box of a grid over it, for finding what something hits.
    size_t cells = 1;
    for (int i = 0; i < 3; ++i) {
        const size_t n = in.u32();
        cells = n > in.left() ? in.left() + 1 : cells * n;
        if (cells > in.left())
            in.fail();
    }
    in.take(24);
    for (size_t i = 0; i < cells && in.ok(); ++i) {
        const size_t n = in.u16();
        in.u16();
        in.take(n * 6);
    }
    in.u32(); // the tree's first node
    if (!in.ok() || in.at() != lightAt || !pointsInside(out)) {
        in.fail();
        return;
    }
    readLight(in, out);
    if (in.at() != end)
        in.fail();
}

} // namespace

const WorldProperty *WorldObject::find(std::string_view name) const {
    const auto found = std::find_if(properties.begin(), properties.end(),
                                    [&](const WorldProperty &property) { return property.name == name; });
    return found == properties.end() ? nullptr : &*found;
}

std::string WorldObject::text(std::string_view name) const {
    const WorldProperty *property = find(name);
    return property ? property->text : std::string();
}

Vec3 WorldObject::vector(std::string_view name) const {
    const WorldProperty *property = find(name);
    return property ? Vec3{property->numbers[0], property->numbers[1], property->numbers[2]} : Vec3{};
}

float WorldObject::number(std::string_view name, float missing) const {
    const WorldProperty *property = find(name);
    return property ? property->numbers[0] : missing;
}

Error readWorld(const std::vector<uint8_t> &data, World &out) {
    out = World{};
    World world;
    Reader in(data);
    const uint32_t version = in.u32();
    const size_t objectsAt = in.u32();
    const size_t geometryAt = in.u32();
    if (!in.ok() || version != kVersion)
        return Error::fail("Not a world of the version that's read");
    const size_t noteSize = in.u32();
    if (const uint8_t *note = in.take(noteSize))
        world.info.assign(note, note + noteSize);
    in.take(kHeaderTail);
    if (in.at() != objectsAt)
        return Error::fail("A damaged world: its header");
    readObjects(in, world.objects);
    if (!in.ok() || in.at() != geometryAt)
        return Error::fail("A damaged world: its objects");
    size_t end = in.u32();
    readPart(in, end, world.parts.emplace_back());
    const size_t more = in.count(4);
    for (size_t i = 0; i < more && in.ok(); ++i) {
        end = in.u32();
        readPart(in, end, world.parts.emplace_back());
    }
    world.low = in.vec3();
    world.high = in.vec3();
    if (!in.ok() || in.left() != 0)
        return Error::fail("A damaged world: its geometry");
    out = std::move(world);
    return Error::success();
}

Color lightColour(uint16_t pixel) {
    // Spread over the whole of 0 to 255.
    const int r = pixel >> 11;
    const int g = pixel >> 5 & 63;
    const int b = pixel & 31;
    return {uint8_t(r * 255 / 31), uint8_t(g * 255 / 63), uint8_t(b * 255 / 31)};
}

} // namespace reluva::lithtech
