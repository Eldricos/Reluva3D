// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/commands/landscape.h"

#include "engines/gamepp/commands/values.h"
#include "engines/gamepp/formats/script_libraries.h"
#include "engines/gamepp/script/angles.h"
#include "engines/gamepp/script/members.h"

#include "common/maths.h"

#include <algorithm>
#include <bit>
#include <cmath>

namespace reluva::gamepp {

namespace {

constexpr uint32_t kHeightMap = 0x32a;
constexpr uint32_t kGradeMap = 0x32b;
constexpr uint32_t kWays = 0x348;

// A Sky's words. Each of its numbers is there as set, now and before.
enum : size_t { kAcross = 0, kAlong = 3, kLow = 9, kHigh = 12, kSkyStage = 15 };
constexpr size_t kChanging = kSkyStage;
constexpr size_t kEach = 3;

constexpr int32_t kFewestRings = 2;
constexpr int32_t kMostRings = 64;

float asFloat(uint32_t word) {
    return std::bit_cast<float>(word);
}

} // namespace

LandscapeCommands::LandscapeCommands(ScriptMachine &machine, Scene &scene, Landscapes &landscapes)
    : _machine(machine), _scene(scene), _landscapes(landscapes) {
    addMaps();
    addSky();
}

std::string LandscapeCommands::pathOf(uint32_t resource) const {
    const ScriptResource *r = _machine.templates().resource(resource);
    return r ? r->path() : std::string();
}

void LandscapeCommands::addMaps() {
    // The land, which is dark where nobody of the player's has been (0x5e5ce0).
    _machine.setCommand(kLand, 0x0, [this](ScriptCall &c) {
        Scene::Object o;
        o.model = _scene.modelOf(pathOf(c.bits(2 * kPart)));
        Scene::Instance i;
        i.shown = i.shaded = true;
        i.stage = c.integer(kPart);
        i.object = _scene.addObject(std::move(o));
        *c.at(0) = _scene.addInstance(std::move(i));
    });
    for (const uint32_t command : {0x5u, 0x7u})
        _machine.setCommand(kHeightMap, command, [this](ScriptCall &c) {
            uint32_t *place = c.at(kPart);
            if (const HeightMap *map = _landscapes.heights(pathOf(c.bits(0))))
                place[1] = std::bit_cast<uint32_t>(groundHeight(*map, asFloat(place[0]), asFloat(place[2])));
        });
    _machine.setCommand(kHeightMap, 0xa, [this](ScriptCall &c) {
        const HeightMap *map = _landscapes.heights(pathOf(c.bits(0)));
        if (!map)
            return;
        const MapBounds &b = map->bounds;
        const std::array<float, 4> out{b.least[0], b.least[2], b.most[0], b.most[2]};
        for (size_t i = 0; i < out.size(); ++i)
            *c.at((i + 1) * kPart) = std::bit_cast<uint32_t>(out[i]);
    });
    _machine.setCommand(kHeightMap, 0x14, [this](ScriptCall &c) {
        const HeightMap *map = _landscapes.heights(pathOf(c.bits(0)));
        const auto met = map ? groundMet(*map, vectorOf(c.at(kPart)), vectorOf(c.at(2 * kPart)), c.integer(3 * kPart))
                             : std::nullopt;
        if (met)
            putVector(c.at(4 * kPart), *met);
        *c.at(5 * kPart) = met.has_value();
    });
    _machine.setCommand(kHeightMap, 0x1e, [this](ScriptCall &c) {
        const HeightMap *map = _landscapes.heights(pathOf(c.bits(0)));
        *c.at(4 * kPart) =
            map && isOverGround(*map, vectorOf(c.at(kPart)), vectorOf(c.at(2 * kPart)), c.number(3 * kPart));
    });
    _machine.setCommand(kGradeMap, 0x5, [](ScriptCall &) {}); // of the makers' tools
    // Where it starts and ends, which its file has too.
    _machine.setCommand(kWays, 0xa, [](ScriptCall &) {});
    _machine.setCommand(kWays, 0x1e, [this](ScriptCall &c) {
        const Model::Vec3 place = vectorOf(c.at(kPart));
        if (const PassabilityMap *map = _landscapes.ways(pathOf(c.bits(0)))) {
            const auto [column, row] = cellOf(*map, place[0], place[2]);
            *c.at(2 * kPart) = groundKind(*map, column, row);
        }
    });
}

void LandscapeCommands::addSky() {
    const auto set = [this](uint32_t which, auto does) {
        _machine.setOperator(kSky, which, [does](ScriptCall &c) -> const uint32_t * {
            uint32_t *sky = c.at(0);
            does(c, sky);
            return sky;
        });
    };
    const auto snap = [](uint32_t *sky) {
        for (size_t i = 0; i < kChanging; i += kEach)
            sky[i + 1] = sky[i + 2] = sky[i];
    };
    set(0x10a, [snap](ScriptCall &c, uint32_t *sky) {
        for (size_t i = 0; i * kEach < kChanging; ++i)
            sky[i * kEach] = *c.at(kGiven + i * kPart);
        snap(sky);
    });
    set(0x10e, [](ScriptCall &, uint32_t *) {}); // makes its dome again for a game that's loaded, which here has it
    set(0x119, [snap](ScriptCall &, uint32_t *sky) { snap(sky); });
    set(0x11a, [](ScriptCall &, uint32_t *sky) {
        for (size_t i = 0; i < kChanging; i += kEach) {
            sky[i + 2] = sky[i + 1];
            sky[i + 1] = sky[i];
        }
    });
    set(0x10f, [this](ScriptCall &c, uint32_t *sky) {
        const auto known = _domes.find(sky[kSkyInstance]);
        Dome dome = known != _domes.end() ? known->second : Dome();
        dome.rings = std::clamp(c.integer(kGiven), kFewestRings, kMostRings);
        dome.height = c.number(kGiven + kPart);
        dome.radius = c.number(kGiven + 2 * kPart);
        ShapeLines lines;
        // A row of each ring's corners, one more than the row before, and the triangles between them (0x5f0d30).
        for (int32_t ring = 0; ring < dome.rings; ++ring) {
            const int32_t first = ring * (ring + 1) / 2;
            const int32_t next = first + ring + 1;
            for (int32_t i = 0; i <= ring; ++i) {
                for (const int32_t corner : {first + i, next + i, next + i + 1})
                    lines.triangles.push_back(uint16_t(corner));
                if (i < ring)
                    for (const int32_t corner : {first + i, next + i + 1, first + i + 1})
                        lines.triangles.push_back(uint16_t(corner));
            }
        }
        // One that's there only changes its shape, and keeps its texture (0x5f2470).
        if (!_scene.instance(dome.instance) || !_scene.object(dome.object)) {
            Scene::Material air;
            air.blended = true;
            air.bothSides = true;
            dome.material = _scene.addMaterial(air);
            Scene::Object o;
            o.corners.resize(1);
            o.lines.resize(1);
            o.parts.resize(1);
            o.materials = {dome.material};
            dome.object = _scene.addObject(std::move(o));
            Scene::Instance i;
            i.shown = true;
            i.stage = int32_t(sky[kSkyStage]);
            i.object = dome.object;
            dome.instance = _scene.addInstance(std::move(i));
            sky[kSkyInstance] = dome.instance;
        }
        _scene.object(dome.object)->lines[0] = std::move(lines);
        dome.by = c.frame.object->id;
        dome.at = size_t(sky - c.frame.object->data.data());
        _domes[dome.instance] = dome;
    });
    set(0x114, [this](ScriptCall &c, uint32_t *sky) {
        const auto it = _domes.find(sky[kSkyInstance]);
        if (it == _domes.end())
            return;
        it->second.tiles = c.number(kGiven + kPart);
        const ScriptResource *r = _machine.templates().resource(c.bits(kGiven));
        if (Scene::Material *m = _scene.material(it->second.material)) {
            m->texture = r ? r->file : std::string();
            m->adds = isAdded(m->texture);
        }
    });
}

void LandscapeCommands::drawSky() {
    for (auto it = _domes.begin(); it != _domes.end();) {
        const ScriptObject *by = _machine.object(it->second.by);
        Scene::Instance *instance = _scene.instance(it->first);
        if (!by || !instance || instance->object != it->second.object ||
            it->second.at + wordsOf(kSky) > by->data.size()) {
            it = _domes.erase(it);
            continue;
        }
        const std::span sky = std::span(by->data).subspan(it->second.at, wordsOf(kSky));
        instance->stage = int32_t(sky[kSkyStage]);
        shape(it->second, sky);
        ++it;
    }
}

// By 0x5f0b20, 0x5f0ee0 and 0x5f1260. They give each corner a haze too, for
// Direct3D's fog, which the game never turns on.
void LandscapeCommands::shape(const Dome &dome, std::span<const uint32_t> sky) {
    Scene::Object *object = _scene.object(dome.object);
    if (!object || object->corners.empty() || dome.radius <= 0)
        return;
    const float part = _machine.part();
    const auto between = [&](size_t of) {
        const float before = asFloat(sky[of + 2]);
        return (asFloat(sky[of + 1]) - before) * part + before;
    };
    const auto colour = [&](size_t of) {
        const SceneColour now = colourOf(sky[of + 1]);
        SceneColour out = colourOf(sky[of + 2]);
        for (size_t k = 0; k < out.size(); ++k)
            out[k] += (now[k] - out[k]) * part;
        return out;
    };
    constexpr double kThird = 1.0 / 3;
    // The first ring's size, and how many times larger each next one is.
    const double rings = dome.rings;
    const double spread = 2 * maths::pow(rings - 1, 1.4);
    const double larger = maths::pow(spread, 1 / (rings - 1));

    const Placed &camera = _scene.seenBy(_scene.stage(int32_t(sky[kSkyStage]))).camera;
    const int32_t yaw = angleOf(camera.rows[2][0], camera.rows[2][2]);
    const SceneColour low = colour(kLow);
    const SceneColour high = colour(kHigh);
    const float tile = dome.tiles / dome.radius;
    const float across = (between(kAcross) + camera.place[0]) * tile;
    const float along = (between(kAlong) + camera.place[2]) * tile;
    ShapeCorners &corners = object->corners[0];
    corners = {};
    for (int32_t ring = 0; ring <= dome.rings; ++ring) {
        const double r = ring == 0            ? 0
                         : ring == dome.rings ? dome.radius
                                              : dome.radius / spread * maths::pow(larger, double(ring - 1));
        const double up = 1 - r * r / (double(dome.radius) * dome.radius);
        const auto y = float(dome.height * (up * (1 + kThird) - kThird));
        // Its picture's colour is the high one overhead, and soon the low one.
        float overhead = float(up);
        for (int i = 0; i < 6; ++i)
            overhead *= overhead;
        SceneColour at;
        for (size_t k = 0; k < 3; ++k)
            at[k] = low[k] + (high[k] - low[k]) * overhead;
        at[3] = 1;
        for (int32_t i = 0; i <= ring; ++i) {
            // From 60 degrees left of the way the camera looks to 60 right.
            constexpr int32_t kSixth = 0x10000 / 6;
            const int32_t angle = yaw - kSixth + (ring ? 2 * kSixth * i / ring : 0);
            const float x = sineOf(angle) * float(r);
            const float z = cosineOf(angle) * float(r);
            corners.places.push_back({camera.place[0] + x, y, camera.place[2] + z});
            corners.uvs.push_back({x * tile + across, z * tile + along});
            corners.colours.push_back(at);
        }
    }
}

} // namespace reluva::gamepp
