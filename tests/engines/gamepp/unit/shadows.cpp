// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Shadows: their corners on the ground, how they fade with height, and
// how long they last.
//
//   reluva-tests gamepp.unit.shadows

#include "engines/gamepp/game_files.h"
#include "engines/gamepp/world/shadows.h"

#include "tests/support/test.h"

#include <cmath>

using namespace reluva;
using namespace reluva::gamepp;
using namespace reluva::test;

namespace {

constexpr int kStage = 20;

bool near(const Model::Vec3 &a, const Model::Vec3 &b) {
    for (size_t i = 0; i < 3; ++i)
        if (std::fabs(a[i] - b[i]) > 0.01f)
            return false;
    return true;
}

// 10 high everywhere, over 1,000 by 1,000.
HeightMap level() {
    HeightMap map;
    map.width = map.depth = 2;
    map.bounds.least = {0, 0, 0};
    map.bounds.most = {1000, 20, 1000};
    map.heights.assign(4, 32768);
    return map;
}

Shadows::Shadow under(const Model::Vec3 &place) {
    return {.picture = 1, .place = place, .colour = {1, 1, 1, 1}, .shown = true, .least = {-1, -2}, .most = {1, 3}};
}

struct Made {
    GameFiles files;
    Scene scene{files};
    HeightMap ground = level();
    Shadows shadows;

    Made() {
        shadows.start(kStage);
        shadows.setPicture(1, "sb_round.bmp");
    }
    const std::vector<SceneBatch> &draw() {
        scene.clearDrawn();
        shadows.draw(scene, &ground);
        return scene.stage(kStage).drawn;
    }
};

void testCorners(const std::filesystem::path &) {
    Made made;
    made.scene.stage(kStage).camera.place = {500, 110, 500};
    made.shadows.add(under({500, 10, 500}));
    const auto &drawn = made.draw();
    CHECK(drawn.size() == 1 && drawn[0].blended && drawn[0].texture == "sb_round.bmp");
    const std::vector<SceneVertex> &v = drawn[0].vertices;
    CHECK(v.size() == 12);
    // Twice the box, and a fiftieth of the way to the camera.
    CHECK(near(v[0].place, {500, 12, 500}) && near(v[1].place, {498.04f, 12, 505.88f}));
    CHECK(near(v[2].place, {501.96f, 12, 505.88f}) && near(v[5].place, {501.96f, 12, 496.08f}));
    CHECK((v[0].uv == std::array<float, 2>{0.5f, 0.5f}) && (v[1].uv == std::array<float, 2>{0, 1}));
    CHECK(near(v[11].place, v[1].place));
    // A quarter turn swaps its sides.
    Shadows::Shadow turned = under({500, 10, 500});
    turned.yaw = 16384;
    made.shadows.add(turned);
    CHECK(near(made.draw()[0].vertices[1].place, {505.88f, 12, 501.96f}));
}

void testHeight(const std::filesystem::path &) {
    Made made;
    const auto alpha = [&made](float height) {
        made.shadows.add(under({500, 10 + height, 500}));
        const auto &drawn = made.draw();
        return drawn.empty() ? 0 : drawn[0].vertices[0].colour[3];
    };
    CHECK(alpha(0) == 1 && alpha(49) == 1 && std::fabs(alpha(125) - 0.5f) < 0.001f && alpha(200) == 0);
}

void testLasts(const std::filesystem::path &) {
    Made made;
    made.shadows.add(under({500, 10, 500}));
    made.shadows.add(under({600, 10, 500}));
    Shadows::Shadow hidden = under({700, 10, 500});
    hidden.shown = false;
    made.shadows.add(hidden);
    // The same are drawn until there are new ones.
    CHECK(made.draw()[0].vertices.size() == 24 && made.draw()[0].vertices.size() == 24);
    made.shadows.add(under({500, 10, 500}));
    CHECK(made.draw()[0].vertices.size() == 12);
    made.scene.clearDrawn();
    made.shadows.draw(made.scene, nullptr);
    CHECK(made.scene.stage(kStage).drawn.empty());
    // Without a stage, or for a picture there isn't, nothing.
    Shadows none;
    none.draw(made.scene, &made.ground);
    Shadows::Shadow other = under({500, 10, 500});
    other.picture = 7;
    made.shadows.add(other);
    CHECK(made.draw().empty());
}

const reluva::test::Suite kSuite("gamepp.unit.shadows",
                                 {{"corners", testCorners}, {"height", testHeight}, {"lasts", testLasts}});

} // namespace
