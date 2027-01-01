// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The ground's heights and kinds, and the sky's domes.
//
//   reluva-tests gamepp.unit.landscape

#include "engines/gamepp/commands/landscape.h"
#include "engines/gamepp/formats/script_libraries.h"
#include "engines/gamepp/game_files.h"

#include "tests/engines/gamepp/made_up_data.h"
#include "tests/engines/gamepp/scripts.h"
#include "tests/support/test.h"

#include <cmath>

using namespace reluva;
using namespace reluva::gamepp;
using namespace reluva::test;

namespace {

bool near(float a, float b) {
    return std::fabs(a - b) < 0.02f;
}

void testGround(const std::filesystem::path &) {
    HeightMap heights;
    CHECK(!readHeightMap(makeHeightMap(), heights));
    // Four points along x over 40 units, and three along z over 30: 13.3 and 15 apart.
    CHECK(near(groundHeight(heights, 40.0f / 3, 15), 10) && near(groundHeight(heights, 20, 0), 1.5f));
    // A hole is as high as the point beside it.
    CHECK(near(groundHeight(heights, 0, 0), 1) && near(groundHeight(heights, 0, 15), 10));
    // Folded back at the edges.
    CHECK(near(groundHeight(heights, -20, 0), 1.5f) &&
          near(groundHeight(heights, 20, -7.5f), groundHeight(heights, 20, 7.5f)));
    CHECK(groundHeight(heights, 1e9f, 0) == 0 && groundHeight(HeightMap(), 1, 1) == 0);

    PassabilityMap ways;
    CHECK(!readPassabilityMap(makePassabilityMap(), ways));
    CHECK((cellOf(ways, 19, 5) == std::array<int32_t, 2>{1, 0}) && cellOf(ways, -1, 5)[0] == -1);
    CHECK(groundKind(ways, 1, 0) == 2 && groundKind(ways, 2, 0) == 0);
    CHECK(groundKind(ways, -1, 0) == 0 && groundKind(ways, 0, 192) == 0);
}

void testLines(const std::filesystem::path &) {
    // Level, 10 high, and 40 by 30.
    HeightMap map;
    map.width = map.depth = 2;
    map.bounds.least = {0, 0, 0};
    map.bounds.most = {40, 20, 30};
    map.heights.assign(4, 32768);
    const auto met = groundMet(map, {5, 15, 5}, {2, -1, 0}, 12);
    CHECK(met && near((*met)[0], 15) && near((*met)[1], 10) && near((*met)[2], 5));
    CHECK(!groundMet(map, {5, 15, 5}, {2, 1, 0}, 8) && !groundMet(map, {5, 15, 5}, {0, 0, 0}, 8));
    // One that starts off the map starts at its edge; one that leads away never meets it.
    const auto fromOff = groundMet(map, {-20, 15, 5}, {2, -0.25f, 0}, 12);
    CHECK(fromOff && near((*fromOff)[0], 20));
    CHECK(!groundMet(map, {-20, 15, 5}, {-2, -1, 0}, 8));
    // One that starts under the ground comes out first.
    const auto up = groundMet(map, {5, 9, 5}, {1, 1, 0}, 8);
    CHECK(!up);

    map.heights = {32768, 65535, 32768, 65535};
    CHECK(isOverGround(map, {5, 15, 5}, {10, 16, 20}, 1));
    CHECK(!isOverGround(map, {5, 15, 5}, {35, 16, 20}, 1));
    CHECK(isOverGround(map, {5, 15, 5}, {35, 16, 5}, 1)); // along an axis
}

void testSky(const std::filesystem::path &dir) {
    const auto sky = [](uint32_t which, std::initializer_list<Words> values) {
        MadeUpLine line{kSet, join({structure(0), operation(kSky, which)})};
        for (const Words &v : values)
            line.words.insert(line.words.end(), v.begin(), v.end());
        return line;
    };
    MadeUpScript s;
    s.names = {{"Dome", kStructure, kSky}};
    s.structures = {{"Dome", kSky}};
    s.messages = {
        {{},
         {"Go",
          {sky(0x10a, {number(0.0f), number(0.0f), number(100.0f), number(int32_t(0xff7f0000)), number(0x7f)}),
           sky(0x10f, {number(3), number(300.0f), number(1000.0f)})}}},
        {{}, {"Update", {sky(0x11a, {})}}},
        {{}, {"Shape", {sky(0x10f, {number(4), number(300.0f), number(1000.0f)})}}}};
    const GameFiles files;
    Scene scene(files);
    Landscapes landscapes(files);
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), s}});
    LandscapeCommands commands(*w.machine, scene, landscapes);
    ScriptObject &o = w.machine->boot(*w.templates.find("One"));
    CHECK(w.machine->call(o, "Go") && w.machine->call(o, "Update") && w.machine->unsupported().empty());
    // The camera looks along x.
    Scene::Stage &stage = scene.stage(0);
    stage.camera.place = {50, 20, 0};
    stage.camera.rows = {{{0, 0, -1}, {0, 1, 0}, {1, 0, 0}}};
    commands.drawSky();
    const Scene::Instance *shown = scene.instance(o.data[o.data.size() - 2]);
    const Scene::Object *dome = shown ? scene.object(shown->object) : nullptr;
    CHECK(dome && dome->corners.size() == 1);
    // One corner overhead, then rows of two, three and four, each across a third of the way round.
    const ShapeCorners &corners = dome->corners[0];
    CHECK(corners.places.size() == 10 && dome->lines[0].triangles.size() == 9 * 3);
    CHECK(near(corners.places[0][0], 50) && near(corners.places[0][1], 300));
    CHECK(near(corners.places[6][1], -100) && near(corners.places[4][2], 0) && corners.places[4][0] > 50);
    CHECK(std::fabs(corners.places[6][0] - 550) < 1 && std::fabs(corners.places[6][2] + corners.places[9][2]) < 1);
    CHECK(corners.colours[0][0] == 1 && corners.colours[9][2] == 1 && corners.colours[9][0] < 0.01f);
    // Shaped again it's the same one, so it keeps its texture.
    const uint32_t before = o.data[o.data.size() - 2];
    const uint32_t material = dome->materials[0];
    CHECK(w.machine->call(o, "Shape") && o.data[o.data.size() - 2] == before);
    CHECK(scene.object(scene.instance(before)->object)->materials[0] == material);
    commands.drawSky();
    CHECK(scene.object(scene.instance(before)->object)->corners[0].places.size() == 15);
    // It goes with its object.
    w.machine->stop(o);
    w.machine->step();
    commands.drawSky();
}

} // namespace

static const reluva::test::Suite kSuite("gamepp.unit.landscape",
                                        {{"ground", testGround}, {"lines", testLines}, {"sky", testSky}});
