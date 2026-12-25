// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/battle/collision_world.h"

#include "common/maths.h"
#include "engines/zero/battle/vectors.h"
#include "engines/zero/formats/catalog.h"
#include "engines/zero/formats/models.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace reluva::zero {

namespace {

constexpr float kSquare = 8; // metres
constexpr float kNever = std::numeric_limits<float>::max();

// The point of a triangle nearest `p`, by which of its corners, sides or
// face `p` is off (a Voronoi region each).
gfx::Vec3 nearestOn(const gfx::Vec3 &a, const gfx::Vec3 &b, const gfx::Vec3 &c, const gfx::Vec3 &p) {
    const gfx::Vec3 ab = minus(b, a);
    const gfx::Vec3 ac = minus(c, a);
    const gfx::Vec3 ap = minus(p, a);
    const float d1 = dot(ab, ap);
    const float d2 = dot(ac, ap);
    if (d1 <= 0 && d2 <= 0)
        return a;
    const gfx::Vec3 bp = minus(p, b);
    const float d3 = dot(ab, bp);
    const float d4 = dot(ac, bp);
    if (d3 >= 0 && d4 <= d3)
        return b;
    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0)
        return along(a, ab, d1 / (d1 - d3));
    const gfx::Vec3 cp = minus(p, c);
    const float d5 = dot(ab, cp);
    const float d6 = dot(ac, cp);
    if (d6 >= 0 && d5 <= d6)
        return c;
    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0)
        return along(a, ac, d2 / (d2 - d6));
    const float va = d3 * d6 - d5 * d4;
    if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0)
        return along(b, minus(c, b), (d4 - d3) / ((d4 - d3) + (d5 - d6)));
    const float total = va + vb + vc;
    if (total <= 0)
        return a; // it has no width
    return along(along(a, ab, vb / total), ac, vc / total);
}

// Where a line enters and leaves between two planes across one axis.
bool slab(float from, float way, float half, float &enter, float &leave, int axis, int &enterAxis) {
    if (std::abs(way) < 1e-9f)
        return std::abs(from) <= half;
    float a = (-half - from) / way;
    float b = (half - from) / way;
    if (a > b)
        std::swap(a, b);
    if (a > enter) {
        enter = a;
        enterAxis = axis;
    }
    leave = std::min(leave, b);
    return enter <= leave;
}

// Where a line enters and leaves something round, from its square's terms.
bool roots(float a, float b, float c, float &enter, float &leave) {
    if (a < 1e-9f)
        return c <= 0;
    const float under = b * b - a * c;
    if (under < 0)
        return false;
    const float root = std::sqrt(under);
    enter = (-b - root) / a;
    leave = (-b + root) / a;
    return true;
}

// A line against a shape, in its own space; it must start outside.
bool rayInShape(CollisionShape::Kind kind, const gfx::Vec3 &size, const gfx::Vec3 &from, const gfx::Vec3 &way, float &t,
                gfx::Vec3 &normal) {
    float enter = -kNever;
    float leave = kNever;
    if (kind == CollisionShape::Kind::kSphere) {
        if (!roots(dot(way, way), dot(from, way), dot(from, from) - size[0] * size[0], enter, leave))
            return false;
        normal = unit(along(from, way, enter));
    } else if (kind == CollisionShape::Kind::kBox) {
        int axis = 1;
        for (int i = 0; i < 3; ++i)
            if (!slab(from[size_t(i)], way[size_t(i)], size[size_t(i)], enter, leave, i, axis))
                return false;
        normal = {};
        normal[size_t(axis)] = way[size_t(axis)] > 0 ? -1.0f : 1.0f;
    } else {
        const float a = way[0] * way[0] + way[2] * way[2];
        const float b = from[0] * way[0] + from[2] * way[2];
        const float c = from[0] * from[0] + from[2] * from[2] - size[0] * size[0];
        if (!roots(a, b, c, enter, leave))
            return false;
        int axis = 0;
        if (!slab(from[1], way[1], size[1], enter, leave, 1, axis))
            return false;
        const gfx::Vec3 at = along(from, way, enter);
        normal = axis == 1 ? gfx::Vec3{0, way[1] > 0 ? -1.0f : 1.0f, 0} : unit({at[0], 0, at[2]});
    }
    t = enter;
    return enter >= 0 && enter <= 1;
}

// How a ball at `p` is into a shape, in its own space. Within the shape the
// way out is by the nearest side.
bool ballInShape(CollisionShape::Kind kind, const gfx::Vec3 &size, const gfx::Vec3 &p, float radius, gfx::Vec3 &normal,
                 float &depth) {
    if (kind == CollisionShape::Kind::kSphere) {
        const float far = length(p);
        normal = unit(p);
        depth = size[0] + radius - far;
        return depth > 0;
    }
    if (kind == CollisionShape::Kind::kBox) {
        gfx::Vec3 nearest = p;
        for (size_t i = 0; i < 3; ++i)
            nearest[i] = std::clamp(p[i], -size[i], size[i]);
        const gfx::Vec3 off = minus(p, nearest);
        if (dot(off, off) > 0) {
            normal = unit(off);
            depth = radius - length(off);
            return depth > 0;
        }
        size_t side = 0;
        for (size_t i = 1; i < 3; ++i)
            if (size[i] - std::abs(p[i]) < size[side] - std::abs(p[side]))
                side = i;
        normal = {};
        normal[side] = p[side] < 0 ? -1.0f : 1.0f;
        depth = size[side] - std::abs(p[side]) + radius;
        return true;
    }
    const float across = maths::hypot(p[0], p[2]);
    const gfx::Vec3 outwards = unit({p[0], 0, p[2]}, {1, 0, 0});
    const float overSide = across - size[0];
    const float overEnd = std::abs(p[1]) - size[1];
    const gfx::Vec3 endways{0, p[1] < 0 ? -1.0f : 1.0f, 0};
    if (overSide <= 0 && overEnd <= 0) {
        normal = overSide > overEnd ? outwards : endways;
        depth = radius - std::max(overSide, overEnd);
        return true;
    }
    const gfx::Vec3 off = plus(times(outwards, std::max(overSide, 0.0f)), times(endways, std::max(overEnd, 0.0f)));
    normal = unit(off);
    depth = radius - length(off);
    return depth > 0;
}

void widen(gfx::Vec3 &low, gfx::Vec3 &high, const gfx::Vec3 &at) {
    for (size_t i = 0; i < 3; ++i) {
        low[i] = std::min(low[i], at[i]);
        high[i] = std::max(high[i], at[i]);
    }
}

} // namespace

std::vector<uint8_t> shapeStops(const ObjectClass &type, const std::vector<CollisionShape> &shapes) {
    static constexpr struct {
        const char *property;
        Stops stops;
    } kKinds[] = {
        {"SoldierCollision", Stops::kSoldiers},
        {"OrdnanceCollision", Stops::kShots},
        {"VehicleCollision", Stops::kVehicles},
    };
    std::vector<uint8_t> out(shapes.size(), 0);
    const auto named = [&](const std::string &name, uint8_t bit) {
        for (size_t i = 0; i < shapes.size(); ++i)
            if (hashName(shapes[i].name) == hashName(name))
                out[i] |= bit;
    };
    for (const auto &[property, stops] : kKinds) {
        const uint32_t hash = hashName(property);
        const uint8_t bit = uint8_t(stops);
        bool said = false;
        for (const auto &[name, value] : type.properties) {
            if (name != hash)
                continue;
            said = true;
            // These leave it to the mesh (by the program's class settings, 0x46cf60).
            const uint32_t wanted = hashName(value);
            if (wanted == hashName("CLEAR") || wanted == hashName("NONE") || wanted == hashName("CollisionMesh"))
                for (uint8_t &mask : out)
                    mask &= uint8_t(~bit);
            else
                named(value, bit);
        }
        if (!said)
            for (uint8_t &mask : out)
                mask |= bit;
    }
    for (const auto &[name, value] : type.properties)
        if (name == hashName("TowCableCollision"))
            named(value.substr(0, value.find(' ')), uint8_t(Stops::kCables));
        else if (name == hashName("VehicleCollisionOnly"))
            for (size_t i = 0; i < shapes.size(); ++i)
                if (hashName(shapes[i].name) == hashName(value))
                    out[i] = uint8_t(Stops::kVehicles);
    return out;
}

void placeShapes(std::vector<CollisionShape> &shapes, const Skeleton &skeleton) {
    const std::vector<gfx::Mat4> rest = skeleton.restPose();
    for (CollisionShape &shape : shapes)
        if (const int bone = skeleton.find(shape.bone); bone >= 0)
            shape.place = gfx::multiply(rest[size_t(bone)], shape.place);
}

CollisionModel loadCollision(const Catalog &catalog, const std::string &model, size_t file) {
    CollisionModel out;
    LoadedChunk loaded;
    if (const CatalogEntry *entry = catalog.find(tag("coll"), model, file); entry && !catalog.load(*entry, loaded)) {
        CollisionMesh mesh;
        if (!readCollisionMesh(loaded.chunk(), mesh))
            out.meshes.push_back(std::move(mesh));
    }
    if (const CatalogEntry *entry = catalog.find(tag("prim"), model, file); entry && !catalog.load(*entry, loaded)) {
        std::string name;
        if (readCollisionShapes(loaded.chunk(), name, out.shapes))
            out.shapes.clear();
    }
    return out;
}

void placeShapes(const Catalog &catalog, const std::string &model, size_t file, CollisionModel &out) {
    if (out.shapes.empty())
        return;
    LoadedChunk loaded;
    Skeleton skeleton;
    if (const CatalogEntry *entry = catalog.find(tag("skel"), model, file); entry && !catalog.load(*entry, loaded))
        if (readSkeleton(loaded.chunk(), skeleton))
            skeleton = {};
    placeShapes(out.shapes, skeleton);
}

void CollisionWorld::clear() {
    _points.clear();
    _items.clear();
    _starts.clear();
    _inCells.clear();
    _across = {};
}

void CollisionWorld::addFace(const std::vector<gfx::Vec3> &corners, Stops stops, int object) {
    if (corners.size() < 3)
        return;
    Item item;
    item.first = uint32_t(_points.size());
    item.corners = uint32_t(corners.size());
    item.stops = uint8_t(stops);
    item.object = object;
    item.low = item.high = corners[0];
    // Newell's way, right for a face with corners in a line.
    for (size_t i = 0; i < corners.size(); ++i) {
        const gfx::Vec3 &a = corners[i];
        const gfx::Vec3 &b = corners[(i + 1) % corners.size()];
        item.normal[0] += (a[1] - b[1]) * (a[2] + b[2]);
        item.normal[1] += (a[2] - b[2]) * (a[0] + b[0]);
        item.normal[2] += (a[0] - b[0]) * (a[1] + b[1]);
        widen(item.low, item.high, a);
        _points.push_back(a);
    }
    item.normal = unit(item.normal, {});
    if (dot(item.normal, item.normal) > 0)
        _items.push_back(item);
}

void CollisionWorld::addGround(const Terrain &terrain) {
    for (const TerrainPatch &patch : terrain.patches)
        for (size_t i = 0; i + 2 < patch.indices.size(); i += 3)
            addFace({patch.vertices[patch.indices[i]].position, patch.vertices[patch.indices[i + 1]].position,
                     patch.vertices[patch.indices[i + 2]].position},
                    Stops::kAll, -1);
}

void CollisionWorld::addShape(const CollisionShape &shape, const gfx::Mat4 &place, uint8_t stops, int object) {
    Item item;
    item.stops = stops;
    item.object = object;
    item.place = gfx::multiply(place, shape.place);
    item.kind = shape.kind;
    item.size = shape.size;
    if (shape.kind == CollisionShape::Kind::kSphere)
        item.size = {shape.size[0], shape.size[0], shape.size[0]};
    else if (shape.kind == CollisionShape::Kind::kCylinder)
        item.size[2] = shape.size[0];
    const gfx::Vec3 at = originOf(item.place);
    item.low = item.high = at;
    for (size_t i = 0; i < 3; ++i) {
        const float reach = std::abs(item.place[i]) * item.size[0] + std::abs(item.place[4 + i]) * item.size[1] +
                            std::abs(item.place[8 + i]) * item.size[2];
        item.low[i] -= reach;
        item.high[i] += reach;
    }
    _items.push_back(item);
}

void CollisionWorld::addObject(const CollisionModel &model, const ObjectClass &type, const gfx::Mat4 &place,
                               int object) {
    for (const CollisionMesh &mesh : model.meshes)
        for (const std::vector<uint16_t> &face : mesh.faces) {
            std::vector<gfx::Vec3> corners;
            for (const uint16_t corner : face)
                corners.push_back(gfx::transformPoint(place, mesh.points[corner]));
            addFace(corners, Stops::kAll, object);
        }
    const std::vector<uint8_t> stops = shapeStops(type, model.shapes);
    for (size_t i = 0; i < model.shapes.size(); ++i)
        if (stops[i])
            addShape(model.shapes[i], place, stops[i], object);
}

int CollisionWorld::cellOf(float at, size_t axis) const {
    const float square = std::floor((at - _low[axis]) / kSquare);
    return int(std::clamp(square, 0.0f, float(std::max(0, _across[axis] - 1))));
}

void CollisionWorld::finish() {
    _starts.clear();
    _inCells.clear();
    if (_items.empty())
        return;
    gfx::Vec3 low = _items[0].low;
    gfx::Vec3 high = _items[0].high;
    for (const Item &item : _items) {
        widen(low, high, item.low);
        widen(low, high, item.high);
    }
    _low = {low[0], low[2]};
    _across = {int((high[0] - low[0]) / kSquare) + 1, int((high[2] - low[2]) / kSquare) + 1};
    // Counted, then filled in.
    _starts.assign(size_t(_across[0]) * size_t(_across[1]) + 1, 0);
    const auto each = [&](const auto &visit) {
        for (uint32_t i = 0; i < _items.size(); ++i)
            for (int z = cellOf(_items[i].low[2], 1); z <= cellOf(_items[i].high[2], 1); ++z)
                for (int x = cellOf(_items[i].low[0], 0); x <= cellOf(_items[i].high[0], 0); ++x)
                    visit(size_t(z) * size_t(_across[0]) + size_t(x), i);
    };
    each([&](size_t cell, uint32_t) { ++_starts[cell + 1]; });
    for (size_t i = 1; i < _starts.size(); ++i)
        _starts[i] += _starts[i - 1];
    _inCells.resize(_starts.back());
    std::vector<uint32_t> next = _starts;
    each([&](size_t cell, uint32_t item) { _inCells[next[cell]++] = item; });
}

bool CollisionWorld::rayFace(const Item &item, const gfx::Vec3 &from, const gfx::Vec3 &way, RayHit &best) const {
    const float towards = dot(item.normal, way);
    if (std::abs(towards) < 1e-9f)
        return false;
    const float t = dot(item.normal, minus(_points[item.first], from)) / towards;
    if (t < 0 || t >= best.fraction)
        return false;
    const gfx::Vec3 at = along(from, way, t);
    for (uint32_t i = 0; i < item.corners; ++i) {
        const gfx::Vec3 &a = _points[item.first + i];
        const gfx::Vec3 &b = _points[item.first + (i + 1) % item.corners];
        // A little over the side, so that nothing slips between two faces.
        const gfx::Vec3 side = minus(b, a);
        if (dot(cross(side, minus(at, a)), item.normal) < -1e-4f * length(side))
            return false;
    }
    best = {t, at, towards < 0 ? item.normal : times(item.normal, -1), item.object};
    return true;
}

bool CollisionWorld::rayShape(const Item &item, const gfx::Vec3 &from, const gfx::Vec3 &way, RayHit &best) {
    const gfx::Mat4 inside = undone(item.place);
    float t = 0;
    gfx::Vec3 normal;
    if (!rayInShape(item.kind, item.size, gfx::transformPoint(inside, from), turned(inside, way), t, normal) ||
        t >= best.fraction)
        return false;
    best = {t, along(from, way, t), turned(item.place, normal), item.object};
    return true;
}

bool CollisionWorld::isNear(const Item &item, const gfx::Vec3 &from, const gfx::Vec3 &way, float most) {
    float in = 0;
    float out = most;
    for (size_t axis = 0; axis < 3; ++axis) {
        if (std::abs(way[axis]) < 1e-9f) {
            if (from[axis] < item.low[axis] || from[axis] > item.high[axis])
                return false;
            continue;
        }
        const float one = (item.low[axis] - from[axis]) / way[axis];
        const float other = (item.high[axis] - from[axis]) / way[axis];
        in = std::max(in, std::min(one, other));
        out = std::min(out, std::max(one, other));
    }
    return in <= out + 1e-4f;
}

std::optional<RayHit> CollisionWorld::ray(const gfx::Vec3 &from, const gfx::Vec3 &to, Stops what) const {
    if (_starts.empty())
        return std::nullopt;
    const gfx::Vec3 way = minus(to, from);
    RayHit best;
    best.fraction = std::nextafter(1.0f, 2.0f);
    bool found = false;
    std::array<int, 2> cell{cellOf(from[0], 0), cellOf(from[2], 1)};
    const std::array<int, 2> last{cellOf(to[0], 0), cellOf(to[2], 1)};
    // Square by square, always over the side that's nearer along the way.
    std::array<float, 2> next{};
    std::array<float, 2> step{};
    const std::array<float, 2> start{from[0], from[2]};
    const std::array<float, 2> across{way[0], way[2]};
    for (size_t i = 0; i < 2; ++i) {
        const float side = _low[i] + float(cell[i] + (across[i] > 0 ? 1 : 0)) * kSquare;
        next[i] = std::abs(across[i]) > 1e-9f ? (side - start[i]) / across[i] : kNever;
        step[i] = std::abs(across[i]) > 1e-9f ? kSquare / std::abs(across[i]) : kNever;
    }
    const int most = std::abs(last[0] - cell[0]) + std::abs(last[1] - cell[1]);
    for (int walked = 0; walked <= most; ++walked) {
        const size_t square = size_t(cell[1]) * size_t(_across[0]) + size_t(cell[0]);
        for (uint32_t i = _starts[square]; i < _starts[square + 1]; ++i) {
            const Item &item = _items[_inCells[i]];
            if ((item.stops & uint8_t(what)) == 0 || !(item.corners || isNear(item, from, way, best.fraction)))
                continue;
            found |= item.corners ? rayFace(item, from, way, best) : rayShape(item, from, way, best);
        }
        size_t axis = next[0] < next[1] ? 0 : 1;
        if (cell[axis] == last[axis])
            axis = 1 - axis;
        if (cell[axis] == last[axis] || (found && best.fraction <= next[axis]))
            break;
        cell[axis] += last[axis] > cell[axis] ? 1 : -1;
        next[axis] += step[axis];
    }
    if (!found)
        return std::nullopt;
    best.fraction = std::min(best.fraction, 1.0f);
    return best;
}

bool CollisionWorld::ballFace(const Item &item, const gfx::Vec3 &centre, float radius, Contact &out) const {
    const float off = dot(item.normal, minus(centre, _points[item.first]));
    if (std::abs(off) >= radius)
        return false;
    float nearest = radius * radius;
    gfx::Vec3 best{};
    bool found = false;
    for (uint32_t i = 2; i < item.corners; ++i) {
        const gfx::Vec3 at =
            nearestOn(_points[item.first], _points[item.first + i - 1], _points[item.first + i], centre);
        const gfx::Vec3 away = minus(centre, at);
        if (dot(away, away) < nearest) {
            nearest = dot(away, away);
            best = away;
            found = true;
        }
    }
    if (!found)
        return false;
    out.object = item.object;
    out.depth = radius - std::sqrt(nearest);
    out.normal = unit(best, item.normal);
    return true;
}

bool CollisionWorld::ballShape(const Item &item, const gfx::Vec3 &centre, float radius, Contact &out) {
    if (!ballInShape(item.kind, item.size, gfx::transformPoint(undone(item.place), centre), radius, out.normal,
                     out.depth))
        return false;
    out.normal = turned(item.place, out.normal);
    out.object = item.object;
    return true;
}

std::vector<Contact> CollisionWorld::ball(const gfx::Vec3 &centre, float radius, Stops what) const {
    std::vector<Contact> out;
    if (_starts.empty())
        return out;
    std::vector<uint32_t> near;
    for (int z = cellOf(centre[2] - radius, 1); z <= cellOf(centre[2] + radius, 1); ++z)
        for (int x = cellOf(centre[0] - radius, 0); x <= cellOf(centre[0] + radius, 0); ++x) {
            const size_t square = size_t(z) * size_t(_across[0]) + size_t(x);
            near.insert(near.end(), _inCells.begin() + _starts[square], _inCells.begin() + _starts[square + 1]);
        }
    std::stable_sort(near.begin(), near.end());
    near.erase(std::unique(near.begin(), near.end()), near.end());
    for (const uint32_t i : near) {
        const Item &item = _items[i];
        if (!(item.stops & uint8_t(what)))
            continue;
        bool reaches = true;
        for (size_t k = 0; k < 3; ++k)
            reaches = reaches && item.low[k] <= centre[k] + radius && item.high[k] >= centre[k] - radius;
        Contact contact;
        if (reaches &&
            (item.corners ? ballFace(item, centre, radius, contact) : ballShape(item, centre, radius, contact)))
            out.push_back(contact);
    }
    return out;
}

} // namespace reluva::zero
