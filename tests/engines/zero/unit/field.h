// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A small battlefield for the tests: a floor with command posts on it, and
// two sides to fight over them.

#pragma once

#include "engines/zero/battle/battlefield.h"
#include "engines/zero/battle/conquest.h"

#include "tests/engines/zero/unit/chunks.h"
#include "tests/support/test.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

namespace reluva::zero::testing {

inline gfx::Mat4 at(float x, float z) {
    return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x, 0, z, 1};
}

inline PostSetup post(const std::string &name, float z, int team, const Settings &settings = {}) {
    PostSetup out{name, 0, 0, at(0, z), {}};
    const Settings all = {{"Team", std::to_string(team)}, {"CaptureRegion", name},  {"SpawnPath", name},
                          {"CaptureTime", "10"},          {"NeutralizeTime", "12"}, {"ValueBleed", "10"}};
    for (const auto &[property, value] : all)
        out.properties.emplace_back(hashName(property), value);
    for (const auto &[property, value] : settings)
        out.properties.emplace_back(hashName(property), value);
    return out;
}

// A wide floor with posts along it, each with a ball round it to take it from.
inline Battlefield makeField(const std::vector<PostSetup> &posts) {
    CollisionWorld world;
    world.addFace({{-200, 0, -200}, {-200, 0, 200}, {200, 0, 200}, {200, 0, -200}}, Stops::kAll, -1);
    world.finish();
    World map;
    std::vector<MapPath> paths;
    for (const PostSetup &each : posts) {
        map.regions.push_back({WorldRegion::Shape::kSphere, each.name, each.place, {8, 0, 0}, {}});
        paths.push_back({each.name, {{{each.place[12] + 20, 0, each.place[14]}, 0}}});
    }
    Battlefield out;
    out.take(std::move(world), std::move(map), std::move(paths), posts);
    return out;
}

inline MissionSetup makeSetup() {
    MissionSetup setup;
    for (size_t team = 1; team <= 2; ++team) {
        TeamSetup &each = setup.teams[team];
        each.name = team == 1 ? "Alliance" : "Empire";
        each.side = team == 1 ? Side::kAlliance : Side::kEmpire;
        each.classes = {{"man", 3}, {"scout", 1}};
        each.units = 4;
        each.reinforcements = 20;
        each.relations.fill(Relation::kEnemy);
        each.relations[team] = Relation::kFriend;
        each.bleeds = {{1, 3}, {11, 2}};
    }
    setup.spawnPeriod = 5;
    setup.spawnStep = 0.1f;
    return setup;
}

struct Level {
    explicit Level(const std::filesystem::path &dir) {
        const Data all = chunk(
            tag("ucfb"), join({classOf(tag("entc"), "soldier", "man", {}), classOf(tag("entc"), "soldier", "scout", {}),
                               classOf(tag("entc"), "soldier", "hero", {{"CapturePosts", "0"}})}));
        std::filesystem::create_directories(dir);
        std::ofstream out(dir / "one.lvl", std::ios::binary);
        out.write(reinterpret_cast<const char *>(all.data()), std::streamsize(all.size()));
        out.close();
        CHECK(!catalog.open(dir));
    }
    Catalog catalog;
};

} // namespace reluva::zero::testing
