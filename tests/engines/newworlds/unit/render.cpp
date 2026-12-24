// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// New Worlds' unit tests: drawing: the rasterizer, model poses, briefing models, what is drawn between ticks.
//
//   reluva-tests newworlds.unit.render

#include "engines/newworlds/game/ai_sides.h"
#include "engines/newworlds/formats/arf.h"
#include "engines/newworlds/game/briefing.h"
#include "engines/newworlds/game/briefing_data.h"
#include "engines/newworlds/render/model_render.h"
#include "engines/newworlds/formats/cat_archive.h"
#include "engines/newworlds/game/colony.h"
#include "engines/newworlds/game/economy.h"
#include "engines/newworlds/game/field_work.h"
#include "engines/newworlds/game/fog.h"
#include "engines/newworlds/game/repairs.h"
#include "engines/newworlds/game/research.h"
#include "engines/newworlds/game/script_effects.h"
#include "engines/newworlds/formats/fif.h"
#include "engines/newworlds/ui/front_end.h"
#include "engines/newworlds/formats/string_table.h"
#include "engines/newworlds/formats/texture.h"
#include "engines/newworlds/formats/geo.h"
#include "engines/newworlds/formats/gmf.h"
#include "engines/newworlds/game/ground.h"
#include "engines/newworlds/formats/levels.h"
#include "engines/newworlds/formats/campaign.h"
#include "engines/newworlds/formats/mdl.h"
#include "engines/newworlds/game/mission_script.h"
#include "engines/newworlds/game/mission_sim.h"
#include "engines/newworlds/ui/mission_ui.h"
#include "engines/newworlds/game/placement.h"
#include "engines/newworlds/game/model_pose.h"
#include "engines/newworlds/render/model_textures.h"
#include "engines/newworlds/render/rasterizer.h"
#include "engines/newworlds/render/star_system.h"
#include "engines/newworlds/game/start_data.h"
#include "engines/newworlds/game/world.h"

#include "tests/engines/newworlds/fixtures.h"
#include "tests/support/test.h"

#include <algorithm>
#include <numeric>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <map>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::newworlds;
using namespace reluva::newworlds::testing;

namespace {

// The briefing steps whose exe view 4 names a single object (CD1's power
// station, J7's Klingon Hubrin) show that object, solid; the model views
// otherwise a third opaque for every side.
void testBriefingSolidModels() {
    int solid = 0;
    for (const char *m : {"CD1", "CD2"})
        for (const BriefingRow *r : briefingRows(m, 'F'))
            solid += r->solid && r->view == 2 && r->type != 0;
    for (const char *m : {"J6", "J7"})
        for (const BriefingRow *r : briefingRows(m, 'K'))
            solid += r->solid && r->view == 2 && r->type != 0;
    CHECK(solid == 6);
    for (char side : {'F', 'K', 'R'})
        CHECK(std::abs(briefingModelStyle(side).opacity - 0.333f) < 1e-6f);
}

void testModelPose() {
    // A made-up tank: hull (node 0), turret (node 1) and gun (node 2), the
    // turret's axis at (0, 0, 10) and the gun's elevation point at
    // (0, -5, 12); the gun along -y.
    GeoModel g;
    g.parts.resize(3);
    for (uint32_t i = 0; i < 3; ++i)
        g.parts[i].node = i;
    g.attachments.resize(2);
    g.attachments[0].position = {0, 0, 10};
    g.attachments[1].position = {0, -5, 12};
    MdlModel m;
    m.parts = {{"main", 0}, {"turret", 1}, {"gun", 2}, {"muzzle_flash", 2}};
    m.points = {{"turret_axis", 0}, {"gun_elevate", 1}};
    CHECK(hasTurret(m) && !hasTurret(MdlModel{}));
    auto near = [](GeoModel::Vec3 a, float x, float y, float z) {
        return std::fabs(a.x - x) < 1e-3f && std::fabs(a.y - y) < 1e-3f && std::fabs(a.z - z) < 1e-3f;
    };
    const float q = 3.14159265f / 2;
    Pose p = turretPose(g, m, q, 0);
    CHECK(!p[0].moved && near(p[1].apply({1, 0, 10}), 0, 1, 10));
    CHECK(near(p[2].apply({0, -15, 12}), 15, 0, 12)); // the gun turns with the turret
    p = turretPose(g, m, 0, q);
    CHECK(!p[1].moved || near(p[1].apply({1, 0, 10}), 1, 0, 10));
    CHECK(near(p[2].apply({0, -15, 12}), 0, -5, 22)); // raised straight up
    // An animation frame: the arm, stored at the origin, turned a quarter
    // turn and moved to (1, 0, 0).
    m.parts = {{"main", 0}, {"arm", 1}};
    m.animated = {{"arm", 0}};
    m.reference.resize(1);
    std::vector<PartTransform> frame(1);
    const float r[9] = {0, -1, 0, 1, 0, 0, 0, 0, 1};
    std::copy(r, r + 9, frame[0].rotation);
    frame[0].position = {1, 0, 0};
    g.parts.resize(2);
    p = framePose(g, m, frame);
    CHECK(!p[0].moved && p[1].moved && near(p[1].apply({1, 0, 0}), 1, 1, 0));
}

void testRasterizer() {
    Surface surf;
    surf.create(16, 16, PixelFormat::kRGBA32);
    Rasterizer r;
    r.begin(surf);
    // Two triangles making the square 2..12; every pixel inside is drawn once.
    std::vector<int> hits(16 * 16, 0);
    auto count = [&](float, float, uint8_t *px) {
        ++hits[size_t(px - surf.pixels.data()) / 4];
        return true;
    };
    const ScreenVertex a{2, 2, 1, 0, 0};
    const ScreenVertex b{12, 2, 1, 1, 0};
    const ScreenVertex c{12, 12, 1, 1, 1};
    const ScreenVertex d{2, 12, 1, 0, 1};
    r.drawTriangle(a, b, c, count);
    r.begin(surf); // fresh depth so the second triangle isn't hidden by equal depth
    r.drawTriangle(a, c, d, count);
    bool exact = true;
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x)
            exact &= hits[size_t(y * 16 + x)] == ((x >= 2 && x < 12 && y >= 2 && y < 12) ? 1 : 0);
    CHECK(exact);

    // Distance fog: none before its start, half way between, nothing
    // drawn past its end; a pixel the shade left alone isn't fogged.
    {
        const uint8_t grey[3] = {100, 100, 100};
        auto white = [](float, float, uint8_t *px) {
            px[0] = px[1] = px[2] = 255;
            return true;
        };
        auto at = [&](float z, auto &&shade) {
            std::fill(surf.pixels.begin(), surf.pixels.end(), uint8_t(0));
            r.begin(surf);
            r.setFog(10, 30, grey);
            const ScreenVertex p0{0, 0, 1 / z, 0, 0};
            const ScreenVertex p1{16, 0, 1 / z, 0, 0};
            const ScreenVertex p2{0, 16, 1 / z, 0, 0};
            r.drawTriangle(p0, p1, p2, shade);
            r.clearFog();
            return int(surf.row(2)[2 * 4]);
        };
        CHECK(at(5, white) == 255);
        CHECK(at(20, white) == 178);
        CHECK(at(40, white) == 0);
        CHECK(at(20, [](float, float, uint8_t *) { return false; }) == 0);
        // A half see-through texel fogs its own colour, not what's behind
        // it: white at half fog over black, half covering, 88 (not the 113
        // fogging after the blend gives).
        CHECK(at(20, [&](float, float, uint8_t *px) {
                  for (int i = 0; i < 3; ++i)
                      px[i] = uint8_t(r.fogged(255, i) * 0.5f + float(px[i]) * 0.5f);
                  return false;
              }) == 88);
    }

    // The nearer triangle wins whichever is drawn first; u/v interpolate.
    for (int order = 0; order < 2; ++order) {
        r.begin(surf);
        const ScreenVertex n0{0, 0, 1.0f, 0, 0};
        const ScreenVertex n1{16, 0, 1.0f, 1, 0};
        const ScreenVertex n2{0, 16, 1.0f, 0, 1};
        const ScreenVertex f0{0, 0, 0.5f, 0, 0};
        const ScreenVertex f1{16, 0, 0.5f, 0, 0};
        const ScreenVertex f2{0, 16, 0.5f, 0, 0};
        auto paint = [](uint8_t value) {
            return [value](float, float, uint8_t *px) {
                px[0] = value;
                return true;
            };
        };
        if (order == 0) {
            r.drawTriangle(n0, n1, n2, paint(1));
            r.drawTriangle(f0, f1, f2, paint(2));
        } else {
            r.drawTriangle(f0, f1, f2, paint(2));
            r.drawTriangle(n0, n1, n2, paint(1));
        }
        CHECK(surf.row(2)[2 * 4] == 1);
    }
    float seenU = -1;
    r.begin(surf);
    r.drawTriangle({0, 0, 1, 0, 0}, {16, 0, 1, 1, 0}, {0, 16, 1, 0, 0}, [&](float u, float, uint8_t *px) {
        if (px == surf.row(0) + 8 * 4)
            seenU = u;
        return true;
    });
    CHECK(std::fabs(seenU - 8.5f / 16) < 1e-4f);
}

// What the screen draws between ticks (mission_sim.h's tickShare): the
// share of a tick time is into, and each unit's place, heading and turret
// as the last tick found them.
void testDrawnBetweenTicks() {
    Terrain t;
    t.width = t.height = 128;
    t.moveClass.assign(size_t(t.width) * size_t(t.height), 1);
    t.heightAt = [](float, float) { return 0.0f; };
    ColonyMap map;
    map.depositKind = [](int, int) { return 0; };
    map.depositAmount = [](int, int) { return 0; };
    MissionSim sim("F1", 'F', t, map, 64, 64, MissionSim::placedColony("F1", 'F'));
    CHECK(sim.tickShare() == 0);
    sim.advance(0.075);
    CHECK(std::abs(sim.tickShare() - 0.5) < 1e-6);
    World &w = sim.world();
    // (On a node's middle, so its curve heads straight off north, from
    // rest: standing its first tick (s = 0), a short way the next.)
    const float at = 40.5f * kTile + kCell / 2;
    const int u = w.addUnit('F', groundScout('F'), at, at, 0.5f);
    CHECK(w.unit(u)->lastHeading == 0.5f && w.unit(u)->lastX == w.unit(u)->x);
    w.moveTo(u, at, 60.5f * kTile + kCell / 2); // due north
    sim.advance(0.025);
    const Unit *v = w.unit(u);
    CHECK(sim.tickShare() == 0 && v->lastX == at && v->lastY == at);
    CHECK(v->x == at && v->y == at && v->heading == 0.5f);
    sim.advance(0.05);
    v = w.unit(u);
    // (Its facing eased round towards its way, the mover's turn: its spin
    // 128 the first tick it moves, so 64 of 65536 a turn.)
    CHECK(v->lastHeading == 0.5f && std::abs(v->heading - (0.5f + 64 * 6.2831853f / 65536)) < 1e-4f);
    CHECK(v->x == at && v->y > v->lastY && v->y - v->lastY <= v->kind.speed / 20 + 1);
    const float y = v->y;
    sim.advance(0.05);
    v = w.unit(u);
    CHECK(v->lastY == y && v->y > y && v->heading > v->lastHeading && v->heading < 1.5707963f);
    // Several ticks in one call (a slow frame): beforeTick runs before
    // each, so what it notes last (as the screen notes the bees) is where
    // the last tick began, as the units' last poses are.
    int calls = 0;
    float noted = 0;
    sim.advance(0.1, [&] { ++calls, noted = w.unit(u)->y; });
    v = w.unit(u);
    CHECK(calls == 2 && sim.tickShare() == 0 && noted == v->lastY && v->y > noted && noted > y);
}

} // namespace

static const reluva::test::Suite
    kSuite("newworlds.unit.render",
           {
               {"briefing solid models", [](const std::filesystem::path &) { testBriefingSolidModels(); }},
               {"model pose", [](const std::filesystem::path &) { testModelPose(); }},
               {"rasterizer", [](const std::filesystem::path &) { testRasterizer(); }},
               {"drawn between ticks", [](const std::filesystem::path &) { testDrawnBetweenTicks(); }},
           });
