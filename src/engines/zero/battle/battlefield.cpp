// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/battle/battlefield.h"

#include "common/fs.h"
#include "common/maths.h"
#include "engines/zero/battle/vectors.h"
#include "engines/zero/battle/vehicle_class.h"
#include "engines/zero/formats/config.h"
#include "engines/zero/formats/models.h"
#include "engines/zero/render/map_scene.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <numbers>
#include <utility>

namespace reluva::zero {

Error Battlefield::load(const Catalog &catalog, size_t file) {
    _world.clear();
    _water.reset();
    _posts.clear();
    _bases.clear();
    _paths.clear();
    _bounds.clear();
    _plan = {};
    _map = {};
    LoadedChunk loaded;
    std::vector<uint32_t> bounds; // their paths, by hash
    for (const CatalogEntry &entry : catalog.entries()) {
        constexpr uint32_t kWanted[] = {tag("wrld"), tag("tern"), tag("PATH"), tag("plan"), tag("bnd_")};
        if (entry.file != file || std::find(std::begin(kWanted), std::end(kWanted), entry.tag) == std::end(kWanted))
            continue;
        if (Error err = catalog.load(entry, loaded))
            return err;
        if (entry.tag == tag("bnd_")) {
            ConfigItem settings;
            if (Error err = readConfig(loaded.chunk(), settings))
                return err;
            for (const ConfigItem &boundary : settings.items)
                for (const ConfigItem &path : boundary.items)
                    if (path.name == hashName("Path") && !path.values.empty())
                        bounds.push_back(path.values[0]);
            continue;
        }
        if (entry.tag != tag("tern")) {
            const UcfbChunk chunk = loaded.chunk();
            if (Error err = entry.tag == tag("wrld")   ? readWorld(chunk, _map)
                            : entry.tag == tag("PATH") ? readPaths(chunk, _paths)
                                                       : _plan.read(chunk))
                return err;
            continue;
        }
        Terrain terrain;
        if (Error err = readTerrain(loaded.chunk(), terrain))
            return err;
        _world.addGround(terrain);
        if (!terrain.water.empty())
            _water = terrain.water.front().height;
    }
    for (const uint32_t name : bounds)
        for (const MapPath &path : _paths)
            if (hashName(path.name) == name)
                addBounds(path);
    struct Kind {
        ObjectClass type;
        CollisionModel model;
    };
    std::map<std::string, Kind> kinds;
    for (size_t i = 0; i < _map.objects.size(); ++i) {
        const WorldObject &object = _map.objects[i];
        const auto [it, added] = kinds.try_emplace(object.type);
        Kind &kind = it->second;
        if (added) {
            const CatalogEntry *entry = catalog.find(tag("entc"), object.type, file);
            if (entry && !catalog.load(*entry, loaded) && readClass(loaded.chunk(), kind.type))
                kind.type = {};
            if (const std::string geometry = geometryOf(object, kind.type); !geometry.empty()) {
                kind.model = loadCollision(catalog, geometry, file);
                placeShapes(catalog, geometry, file, kind.model);
            }
        }
        if (fs::toLower(kind.type.base) == "commandpost") {
            PostSetup post{object.name, file, int(i), object.place, kind.type.properties};
            post.properties.insert(post.properties.end(), object.properties.begin(), object.properties.end());
            _posts.push_back(std::move(post));
        }
        // What moves or breaks is the battle's to put there.
        if (!isVehicle(kind.type))
            _world.addObject(kind.model, kind.type, object.place, int(i));
        _bases.push_back(fs::toLower(kind.type.base));
    }
    _world.finish();
    return Error::success();
}

void Battlefield::take(CollisionWorld world, World map, std::vector<MapPath> paths, std::vector<PostSetup> posts) {
    _world = std::move(world);
    _water.reset();
    _map = std::move(map);
    _paths = std::move(paths);
    _bounds.clear();
    _plan = {};
    _posts = std::move(posts);
    _bases.clear();
}

void Battlefield::addBounds(const MapPath &path) {
    std::vector<gfx::Vec3> &shape = _bounds.emplace_back();
    for (const MapPath::Node &node : path.nodes)
        shape.push_back(node.place);
}

// (0x4ee450)
bool Battlefield::isOutside(const gfx::Vec3 &place) const {
    const auto holds = [&](const std::vector<gfx::Vec3> &shape) {
        for (size_t i = 0; i < shape.size(); ++i) {
            const gfx::Vec3 &from = shape[i];
            const gfx::Vec3 &to = shape[(i + 1) % shape.size()];
            if ((place[2] - from[2]) * (to[0] - from[0]) - (place[0] - from[0]) * (to[2] - from[2]) > 0)
                return false;
        }
        return true;
    };
    return !_bounds.empty() && std::none_of(_bounds.begin(), _bounds.end(), holds);
}

const WorldRegion *Battlefield::region(const std::string &name) const {
    const std::string wanted = fs::toLower(name);
    for (const WorldRegion &region : _map.regions)
        if (fs::toLower(region.name) == wanted)
            return &region;
    return nullptr;
}

const MapPath *Battlefield::path(const std::string &name) const {
    const std::string wanted = fs::toLower(name);
    for (const MapPath &path : _paths)
        if (fs::toLower(path.name) == wanted)
            return &path;
    return nullptr;
}

std::optional<gfx::Vec3> Battlefield::groundAt(const gfx::Vec3 &place) const {
    constexpr float kFlat = 0.97f;
    constexpr float kDepth = 0.5f;
    const std::optional<RayHit> below =
        _world.ray({place[0], place[1] + 4, place[2]}, {place[0], place[1] - 10, place[2]}, Stops::kSoldiers);
    if (!below || below->normal[1] < kFlat || (_water && below->point[1] < *_water - kDepth))
        return std::nullopt;
    for (const float up : {0.7f, 1.4f})
        if (!_world.ball(plus(below->point, {0, up, 0}), 0.6f, Stops::kSoldiers).empty())
            return std::nullopt;
    return below->point;
}

std::optional<StartPlace> Battlefield::openGround(const gfx::Vec3 &near, float ahead) const {
    constexpr int kWays = 16;
    constexpr float kTurn = 2 * std::numbers::pi_v<float> / kWays;
    constexpr float kFurthest = 60;
    constexpr float kStep = 3;
    for (float out = kStep; out < kFurthest; out += kStep)
        for (int way = 0; way < kWays; ++way) {
            const float at = float(way) * kTurn;
            const std::optional<gfx::Vec3> from = groundAt(plus(near, {maths::sin(at) * out, 0, maths::cos(at) * out}));
            if (!from)
                continue;
            for (int facing = 0; facing < kWays; ++facing) {
                const float yaw = float(facing) * kTurn;
                const gfx::Vec3 forward{maths::sin(yaw), 0, maths::cos(yaw)};
                bool open = true;
                for (float far = 1; open && far <= ahead; far += 1) {
                    const std::optional<gfx::Vec3> there = groundAt(along(*from, forward, far));
                    open = there && std::abs((*there)[1] - (*from)[1]) < 0.5f;
                }
                if (open)
                    return StartPlace{*from, yaw};
            }
        }
    return std::nullopt;
}

std::optional<StartPlace> Battlefield::start(float ahead) const {
    for (const PostSetup &post : _posts)
        if (std::optional<StartPlace> found = openGround(originOf(post.place), ahead))
            return found;
    return std::nullopt;
}

} // namespace reluva::zero
