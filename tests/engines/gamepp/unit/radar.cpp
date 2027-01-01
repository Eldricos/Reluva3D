// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The radar: where places are on it, its units, what's known and what the
// camera sees.
//
//   reluva-tests gamepp.unit.radar

#include "engines/gamepp/game_files.h"
#include "engines/gamepp/world/known_land.h"
#include "engines/gamepp/world/radar.h"
#include "engines/gamepp/world/unit_register.h"

#include "tests/support/test.h"

#include <cmath>

using namespace reluva;
using namespace reluva::gamepp;
using namespace reluva::test;

namespace {

constexpr int kStage = 21;
constexpr int kLand = 11;

bool near(float a, float b) {
    return std::fabs(a - b) < 0.01f;
}

// Over 1,000 by 1,000, 100 units of the landscape to 10 of the stage's.
void start(UnitRegister &units, Radar &radar) {
    units.start({0, 0}, {1000, 1000}, 4, 4, 2, 0, nullptr);
    Radar::Settings s;
    s.chosen = {1, 1, 1, 1};
    s.frame = {20, 1600, 120, 1700};
    s.whole = {0, 0, 1000, 1000};
    s.units = {10, 10};
    s.dotSize = 10;
    s.stage = kStage;
    radar.start(s);
    radar.setRect({20, 1600, 120, 1700});
}

void testPlaces(const std::filesystem::path &) {
    UnitRegister units;
    Radar radar(units);
    start(units, radar);
    using Point = std::array<int32_t, 2>;
    // All of the landscape, whatever it's over; its furthest in z is at the top.
    CHECK((radar.pointOf({0, 0, 1000}, {900, 0, 100}, 1) == Point{0, 0}));
    CHECK((radar.pointOf({750, 0, 250}, {0, 0, 0}, 1) == Point{75, 75}));
    // Half of it, which stays over the landscape.
    CHECK((radar.pointOf({750, 0, 750}, {900, 0, 900}, 0.5f) == Point{50, 50}));
    const Radar::Place back = radar.placeOf({50, 50}, {900, 0, 900}, 0.5f);
    CHECK(near(back[0], 750) && near(back[2], 750));
    const std::array<float, 4> all = radar.look({500, 0, 500}, 1);
    CHECK(near(all[0], 0) && near(all[1], 0) && near(all[2], 1) && near(all[3], 1));
    const std::array<float, 4> corner = radar.look({900, 0, 900}, 0.5f);
    CHECK(near(corner[0], 0.5f) && near(corner[1], 0) && near(corner[2], 1) && near(corner[3], 0.5f));
}

void testDrawn(const std::filesystem::path &) {
    const GameFiles files;
    Scene scene(files);
    UnitRegister units;
    Radar radar(units);
    start(units, radar);
    std::vector<SceneBatch> &drawn = scene.stage(kStage).drawn;
    Radar::Dot dot;
    dot.place = {500, 0, 500};
    dot.colour = {0, 0, 1, 1};
    dot.size = 1;
    dot.shown = true;
    radar.add(dot);
    dot.place = {2000, 0, 500}; // off it
    radar.add(dot);
    radar.process({.centre = {500, 0, 500}, .depth = 5, .shown = true});
    radar.draw(scene, nullptr);
    CHECK(drawn.size() == 1 && drawn[0].vertices.size() == 6);
    CHECK(near(drawn[0].vertices[0].place[0], 65) && near(drawn[0].vertices[5].place[0], 75) &&
          near(drawn[0].vertices[0].place[2], 5) && drawn[0].vertices[0].colour[2] == 1);
    // The next ones take their place.
    dot.place = {500, 0, 500};
    dot.chosen = true;
    radar.add(dot);
    radar.process({.centre = {500, 0, 500}, .depth = 5, .shown = true});
    radar.setPicture("land.bmp");
    radar.show(true);
    radar.showUnknown(true);
    radar.look({500, 0, 500}, 1);
    radar.draw(scene, nullptr);
    CHECK(drawn.size() == 3 && drawn[0].texture == "land.bmp" && near(drawn[0].vertices[0].place[2], -5));
    CHECK(drawn[2].vertices.size() == 6 && drawn[2].vertices[0].colour[0] == 1);
    // Nothing has been seen yet.
    CHECK(drawn[1].picture && drawn[1].picture->pixel(1, 1)[3] == 255);
    CHECK(near(drawn[1].vertices[5].uv[0], 4.0f / 128));
    const auto before = drawn[1].picture;
    radar.draw(scene, nullptr);
    CHECK(drawn[1].picture == before);

    // What the camera sees: from above the middle, looking along z.
    Scene::Stage &flat = scene.stage(kStage);
    flat.flat = true;
    flat.width = 3200;
    flat.nearZ = -1000;
    flat.farZ = 1000;
    flat.camera.place = {1600, 1200, 0};
    flat.camera.rows = {{{1, 0, 0}, {0, -1, 0}, {0, 0, -1}}};
    Scene::Stage &land = scene.stage(kLand);
    land.width = 1;
    land.farZ = 400;
    land.camera.place = {500, 10, 500};
    const Model::Vec3 far = scene.convert(kStage, {3200, 1200, -1000}, kLand);
    CHECK(near(far[0], 700) && near(far[1], 10) && near(far[2], 900));
    const Model::Vec3 back = scene.convert(kLand, far, kStage);
    CHECK(near(back[0], 3200) && near(back[1], 1200) && near(back[2], -1000));
    radar.setCamera(kLand, "a2_cone.bmp");
    radar.showCamera(true);
    radar.draw(scene, nullptr);
    CHECK(drawn.size() == 4 && drawn[2].vertices.size() == 33);
    CHECK(near(drawn[2].vertices[0].place[0], 70) && near(drawn[2].vertices[0].place[1], 1650));
    CHECK(near(drawn[2].vertices[1].place[0], 50) && near(drawn[2].vertices[1].place[1], 1610));
    scene.stage(kStage).active = true;
    const std::vector<SceneView> views = scene.views();
    CHECK(views.size() == 1 && views[0].batches.size() == 4 && views[0].batches[3].brightAsAlpha);

    radar.process({.shown = false});
    radar.draw(scene, nullptr);
    CHECK(drawn.empty());
}

void testKnownLand(const std::filesystem::path &) {
    UnitRegister units;
    CHECK(shadeOf(units).columns == 0);
    units.start({0, 0}, {40, 30}, 4, 3, 2, 0, nullptr);
    CHECK(clearOf(units) == std::vector<uint8_t>(12, 0));
    // What one senses is known from the next frame on.
    UnitRegister::Watcher watcher;
    watcher.place = {15, 0, 15};
    watcher.scan = 1;
    units.add(1, watcher);
    units.add(2, watcher);
    const std::vector<uint8_t> clear = clearOf(units);
    CHECK(clear[5] == 255);
    const Scene::Shade shade = shadeOf(units);
    CHECK(shade.columns == 4 && shade.rows == 3);
    CHECK(shade.at({15, 0, 15}) > shade.at({35, 0, 15}) && shade.at({15, 0, 15}) <= 1);
    CHECK(shade.at({-100, 0, 15}) == shade.at({0, 0, 15}) && shade.at({100, 0, 100}) == shade.at({39, 0, 29}));
}

} // namespace

static const reluva::test::Suite kSuite("gamepp.unit.radar",
                                        {{"places", testPlaces}, {"drawn", testDrawn}, {"known_land", testKnownLand}});
