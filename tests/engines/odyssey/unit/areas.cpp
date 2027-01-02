// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Odyssey's unit tests: walkmeshes (BWM), room layouts (LYT) and room
// visibility (VIS), built here as docs/engines/odyssey/games/kotor/formats/
// bwm.md, lyt.md and vis.md lay them out.

#include "common/bytes.h"
#include "engines/odyssey/formats/bwm.h"
#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/lyt.h"
#include "engines/odyssey/formats/vis.h"
#include "engines/odyssey/game/area_map.h"
#include "engines/odyssey/game/area_play.h"
#include "engines/odyssey/game/paths.h"

#include "tests/support/test.h"

#include <cmath>
#include <cstring>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::odyssey;

namespace {

using Bytes = std::vector<uint8_t>;

void put32(Bytes &b, size_t at, uint32_t v) {
    writeLE32(b.data() + at, v);
}

void putF(Bytes &b, size_t at, float v) {
    uint32_t bits = 0;
    std::memcpy(&bits, &v, 4);
    put32(b, at, bits);
}

// A room's walkmesh: a square of two walkable faces over four vertices,
// as a WOK lays it out, each part straight after the last: vertices,
// faces, materials, normals, distances, three boxes, the adjacency, two
// open edges each, and one loop.
Bytes makeWOK() {
    Bytes b(136, 0);
    std::memcpy(b.data(), "BWM V1.0", 8);
    put32(b, 8, 1);
    putF(b, 12 + 48, 5); // the fifth point's x
    const auto at = [&](size_t n) {
        const size_t start = b.size();
        b.resize(start + n, 0);
        return start;
    };
    const size_t v = at(48);
    const float corners[4][3] = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}};
    for (size_t i = 0; i < 4; ++i)
        for (size_t k = 0; k < 3; ++k)
            putF(b, v + 12 * i + 4 * k, corners[i][k]);
    const size_t f = at(24);
    const uint32_t faces[2][3] = {{0, 1, 2}, {0, 2, 3}};
    for (size_t i = 0; i < 2; ++i)
        for (size_t k = 0; k < 3; ++k)
            put32(b, f + 12 * i + 4 * k, faces[i][k]);
    const size_t m = at(8);
    put32(b, m, 1);
    put32(b, m + 4, 4);
    const size_t n = at(24);
    putF(b, n + 8, 1);
    putF(b, n + 20, 1);
    const size_t d = at(8);
    const size_t boxes = at(3 * 44);
    for (size_t i = 0; i < 3; ++i) {
        putF(b, boxes + 44 * i + 12, 1);
        putF(b, boxes + 44 * i + 16, 1);
        put32(b, boxes + 44 * i + 24, i == 0 ? 0xffffffff : uint32_t(i - 1));
        put32(b, boxes + 44 * i + 28, 4);
        put32(b, boxes + 44 * i + 32, i == 0 ? 1 : 0);
        put32(b, boxes + 44 * i + 36, i == 0 ? 1 : 0xffffffff);
        put32(b, boxes + 44 * i + 40, i == 0 ? 2 : 0xffffffff);
    }
    // Face 0's edge 2 (2 to 0) is face 1's edge 0 (0 to 2).
    const size_t adj = at(24);
    const int32_t adjacency[2][3] = {{-1, -1, 3}, {2, -1, -1}};
    for (size_t i = 0; i < 2; ++i)
        for (size_t k = 0; k < 3; ++k)
            put32(b, adj + 12 * i + 4 * k, uint32_t(adjacency[i][k]));
    const size_t e = at(32);
    const int32_t edges[4][2] = {{0, -1}, {1, 3}, {4, -1}, {5, -1}};
    for (size_t i = 0; i < 4; ++i) {
        put32(b, e + 8 * i, uint32_t(edges[i][0]));
        put32(b, e + 8 * i + 4, uint32_t(edges[i][1]));
    }
    const size_t p = at(4);
    put32(b, p, 4);
    const size_t offsets[][2] = {{72, 4},      {76, v},  {80, 2},    {84, f},  {88, m},  {92, n},  {96, d}, {100, 3},
                                 {104, boxes}, {112, 2}, {116, adj}, {120, 4}, {124, e}, {128, 1}, {132, p}};
    for (const auto &[field, value] : offsets)
        put32(b, field, uint32_t(value));
    return b;
}

void testWalkmesh() {
    Walkmesh w;
    CHECK(!w.load(makeWOK()));
    CHECK(w.room && w.points[4][0] == 5 && w.vertices.size() == 4 && w.faces.size() == 2);
    CHECK(w.faces[1][2] == 3 && w.materials[1] == 4 && w.normals[1][2] == 1 && w.distances.size() == 2);
    CHECK(w.boxes.size() == 3 && w.boxes[0].face == -1 && w.boxes[0].left == 1 && w.boxes[2].face == 1 &&
          w.boxes[1].right == -1 && w.boxes[0].plane == 1);
    CHECK(w.adjacency.size() == 2 && w.adjacency[0][2] == 3 && w.adjacency[1][0] == 2);
    CHECK(w.edges.size() == 4 && w.edges[1].room == 3 && w.edges[0].room == -1 && w.perimeters[0] == 4);
    // A placeable's, with no tree, adjacency, edges or loops.
    Bytes pwk = makeWOK();
    put32(pwk, 8, 0);
    for (const size_t field : {100, 104, 112, 116, 120, 124, 128, 132})
        put32(pwk, field, 0);
    CHECK(!w.load(pwk) && !w.room && w.boxes.empty() && w.edges.empty() && w.faces.size() == 2);
}

void testWalkmeshRejects() {
    Walkmesh w;
    Error err = w.load(Bytes(100, 0));
    CHECK(err && err.message.find("BWM V1.0") != std::string::npos);
    Bytes cut = makeWOK();
    cut.resize(cut.size() - 4);
    err = w.load(cut);
    CHECK(err && err.message.find("perimeters run past") != std::string::npos && w.faces.empty());
    Bytes vertex = makeWOK();
    put32(vertex, 136 + 48 + 4, 7);
    err = w.load(vertex);
    CHECK(err && err.message.find("vertex 7 is past its 4") != std::string::npos);
    Bytes box = makeWOK();
    put32(box, 136 + 48 + 24 + 8 + 24 + 8 + 40, 9);
    err = w.load(box);
    CHECK(err && err.message.find("box 0") != std::string::npos);
    Bytes edge = makeWOK();
    put32(edge, 136 + 48 + 24 + 8 + 24 + 8 + 132 + 24, 6);
    err = w.load(edge);
    CHECK(err && err.message.find("edge 0") != std::string::npos);
}

void testLayout() {
    // As the game's: CR LF, counts indented 3, their lines 6 (one with a
    // tab), every count given even when 0.
    const std::string text = "#MAXLAYOUT ASCII\r\nfiledependancy M01aa.max\r\nbeginlayout\r\n   roomcount 2\r\n"
                             "      M01aa_01a 1.5 -2 0\r\n\tm01aa_02a 0 0 0.25\r\n   trackcount 0\r\n"
                             "   obstaclecount 1\r\n      m03mg_obst01 1 2 3\r\n   doorhookcount 1\r\n"
                             "      M01aa_01a Door_16 0 10 20 0 0.7071 0 0 0.7071\r\ndonelayout\r\nM01aa_01m";
    Layout layout;
    CHECK(!layout.parse(text));
    CHECK(layout.scene == "M01aa.max" && layout.rooms.size() == 2 && layout.rooms[0].model == "M01aa_01a");
    CHECK(layout.rooms[0].position[0] == 1.5f && layout.rooms[0].position[1] == -2 &&
          layout.rooms[1].position[2] == 0.25f);
    CHECK(layout.tracks.empty() && layout.obstacles.size() == 1 && layout.obstacles[0].position[2] == 3);
    CHECK(layout.doorHooks.size() == 1 && layout.doorHooks[0].name == "Door_16" &&
          layout.doorHooks[0].position[1] == 20 && layout.doorHooks[0].orientation[3] == 0.7071f);
    // A count with too few lines, a number that isn't, a section missing.
    Error err = layout.parse("#MAXLAYOUT ASCII\r\nbeginlayout\r\nroomcount 3\r\nr1 0 0 0\r\n");
    CHECK(err && err.message.find("roomcount says 3") != std::string::npos && layout.rooms.empty());
    err = layout.parse("#MAXLAYOUT ASCII\r\nroomcount 1\r\nr1 0 x 0\r\n");
    CHECK(err && err.message.find("r1") != std::string::npos);
    err = layout.parse("#MAXLAYOUT ASCII\r\nroomcount 0\r\n");
    CHECK(err && err.message.find("trackcount") != std::string::npos);
    CHECK(layout.parse("roomcount 0"));
}

void testVisibility() {
    // Read by the indent: m01aa_08c's count says 3, four follow; a room
    // with no number; names matched without case.
    const Visibility vis("m01aa_08c 3\r\n  m01aa_08a\r\n  M01aa_07A\r\n  m01aa_07b\r\n  m01aa_06\r\nm01aa_07a\r\n"
                         "m01aa_06 1\r\n  m01aa_08c");
    CHECK(vis.rooms.size() == 3 && vis.rooms[0].sees.size() == 4 && vis.rooms[0].sees[1] == "M01aa_07A");
    const std::vector<std::string> *seen = vis.seenFrom("M01AA_06");
    CHECK(seen && seen->size() == 1 && (*seen)[0] == "m01aa_08c");
    CHECK(vis.seenFrom("m01aa_07a") && vis.seenFrom("m01aa_07a")->empty() && !vis.seenFrom("m02aa_01"));
    CHECK(Visibility("  orphan\r\n").rooms.empty() && Visibility().rooms.empty());
}

bool near(float a, float b) {
    return std::fabs(a - b) < 1e-4f;
}

void testFollowCamera() {
    // Level, looking east: DISTANCE behind what it turns about, which is
    // HEIGHT and Reluva's metre above the feet.
    Area::CameraStyle style;
    style.distance = 3.2f;
    style.pitch = 90;
    style.height = 0.45f;
    CameraPlace c = followCamera(style, {1, 2, 3}, 0);
    CHECK(near(c.forward[0], 1) && near(c.forward[1], 0) && near(c.forward[2], 0));
    CHECK(near(c.eye[0], 1 - 3.2f) && near(c.eye[1], 2) && near(c.eye[2], 3 + 1.45f));
    // Turned to the north.
    c = followCamera(style, {0, 0, 0}, 3.14159265f / 2);
    CHECK(near(c.forward[0], 0) && near(c.forward[1], 1) && near(c.eye[1], -3.2f));
    // A pitch of 0 looks straight down, from above.
    style.pitch = 0;
    c = followCamera(style, {0, 0, 0}, 0);
    CHECK(near(c.forward[2], -1) && near(c.eye[0], 0) && near(c.eye[2], 1.45f + 3.2f));
}

void testKeptOut() {
    // Nothing met: the eye stays where it is.
    const gfx::Vec3 eye{-3, 0, 1};
    const auto none = [](const gfx::Vec3 &, const gfx::Vec3 &) { return std::optional<float>(); };
    gfx::Vec3 kept = keptOut({0, 0, 0}, eye, none);
    CHECK(kept[0] == eye[0] && kept[1] == eye[1] && kept[2] == eye[2]);
    // A wall at x = -2 meets each line a third short of its end, each as
    // long as the way to the eye and 0.35 across it: the eye comes in that
    // third, and up by it over 3 times 0.5.
    const auto wall = [](const gfx::Vec3 &from, const gfx::Vec3 &to) {
        return to[0] < -2 ? std::optional<float>((-2 - from[0]) / (to[0] - from[0])) : std::nullopt;
    };
    kept = keptOut({0, 0, 0}, eye, wall);
    const float in = std::sqrt(9 + 0.35f * 0.35f) / 3;
    CHECK(near(kept[0], -3 + in) && near(kept[1], 0) && near(kept[2], 1 + in / 3 * 0.5f));
}

// An ARE's Map struct as end_m01aa's m01aa.are has it, its north axis given.
GFFStruct makeMapArea(int northAxis, bool pixels) {
    GFFStruct are;
    GFFStruct &map = are.addStruct("Map", 0);
    map.addInt("MapResX", 15);
    map.addInt("NorthAxis", northAxis);
    map.addFloat("WorldPt1X", 15.4f);
    map.addFloat("WorldPt1Y", 16.8f);
    map.addFloat("WorldPt2X", 34.4f);
    map.addFloat("WorldPt2Y", 158);
    if (pixels) {
        map.addInt("MapPt1X", 36);
        map.addInt("MapPt1Y", 83);
        map.addInt("MapPt2X", 412);
        map.addInt("MapPt2Y", 130);
    } else {
        map.addFloat("MapPt1X", 0.0818f);
        map.addFloat("MapPt1Y", 0.3259f);
        map.addFloat("MapPt2X", 0.9364f);
        map.addFloat("MapPt2Y", 0.5074f);
    }
    map.addInt("MapZoom", 1);
    return are;
}

void testAreaMap() {
    AreaMap m;
    CHECK(m.read(makeMapArea(3, false)));
    // The fractions taken as pixels of 440 by 256, rounded.
    CHECK(m.map1[0] == 36 && m.map1[1] == 83 && m.map2[0] == 412 && m.map2[1] == 130);
    CHECK(m.northAxis == 3 && m.resolution == 15 && m.zoom == 1);
    // Its two points fall where it puts them, the world's y along the map's x.
    std::optional<std::array<int, 2>> p = m.pixel(15.4f, 16.8f);
    CHECK(p && (*p)[0] == 36 && (*p)[1] == 83);
    p = m.pixel(34.4f, 158);
    CHECK(p && (*p)[0] == 412 && (*p)[1] == 130);
    // The start room, at the map's top left; north (+y) to the right.
    p = m.pixel(15.42f, 28.22f);
    CHECK(p && (*p)[0] == 66 && (*p)[1] == 83);
    const std::array<float, 2> a = m.place(20, 50);
    const std::array<float, 2> b = m.place(20, 51);
    CHECK(b[0] > a[0] && std::fabs(b[1] - a[1]) < 1e-3f);
    // Off the map.
    CHECK(!m.pixel(15.4f, 300) && !m.pixel(15.4f, -100));
    // The same in pixels, and each other north axis kept to its two points.
    AreaMap q;
    CHECK(q.read(makeMapArea(3, true)) && q.map2[0] == 412);
    for (int axis = 0; axis < 4; ++axis) {
        CHECK(q.read(makeMapArea(axis, true)));
        p = q.pixel(34.4f, 158);
        CHECK(p && (*p)[0] == 412 && (*p)[1] == 130);
    }
    // None without the struct, or with points that don't span it.
    GFFStruct none;
    CHECK(!q.read(none));
    GFFStruct flat;
    GFFStruct &map = flat.addStruct("Map", 0);
    map.addInt("MapPt1X", 36);
    map.addInt("MapPt2X", 36);
    map.addInt("MapPt1Y", 83);
    map.addInt("MapPt2Y", 130);
    CHECK(!q.read(flat));
}

// A wall across x = 1.5 for |y| < 1.5, from (0, 0) to (3, 0): round it by
// the points above, joined, not those below, which are farther.
void testPathPoints() {
    const std::vector<std::array<float, 2>> places{{0, 2}, {3, 2}, {0, -3}, {3, -3}};
    const std::vector<std::vector<uint32_t>> joins{{1}, {0, 9}, {3}, {2}};
    // Each list filled before the next is added, which may move it.
    GFFStruct root(0xffffffffu);
    std::vector<GFFStruct> &points = root.addList("Path_Points");
    uint32_t first = 0;
    for (size_t i = 0; i < places.size(); ++i) {
        GFFStruct &p = points.emplace_back(2);
        p.addDword("Conections", uint32_t(joins[i].size()));
        p.addDword("First_Conection", first);
        p.addFloat("X", places[i][0]);
        p.addFloat("Y", places[i][1]);
        first += uint32_t(joins[i].size());
    }
    std::vector<GFFStruct> &list = root.addList("Path_Conections");
    for (const std::vector<uint32_t> &to : joins)
        for (const uint32_t j : to)
            list.emplace_back(3).addDword("Destination", j);
    PathPoints paths;
    paths.read(root);
    // The join to point 9, which isn't, is left out.
    CHECK(paths.points().size() == 4 && paths.next(1) == std::vector<uint32_t>{0});
    const auto clear = [](const PathPoints::Place &a, const PathPoints::Place &b) {
        if ((a[0] - 1.5f) * (b[0] - 1.5f) > 0 || a[0] == b[0])
            return true;
        const float y = a[1] + (b[1] - a[1]) * (1.5f - a[0]) / (b[0] - a[0]);
        return std::fabs(y) >= 1.5f;
    };
    const std::vector<PathPoints::Place> way = paths.plan({0, 0}, {3, 0}, clear);
    CHECK(way == std::vector<PathPoints::Place>({{0, 2}, {3, 2}, {3, 0}}));
    // Straight where it's clear.
    CHECK(paths.plan({0, 0}, {1, 1}, clear) == std::vector<PathPoints::Place>({{1, 1}}));
    // By one point unjoined, below, which sees both ends.
    PathPoints apart;
    GFFStruct bare(0xffffffffu);
    std::vector<GFFStruct> &lone = bare.addList("Path_Points");
    for (const auto &p : places) {
        GFFStruct &q = lone.emplace_back(2);
        q.addFloat("X", p[0]);
        q.addFloat("Y", p[1]);
    }
    apart.read(bare);
    CHECK(apart.plan({0, 0}, {3, 0}, clear) == std::vector<PathPoints::Place>({{0, -3}, {3, 0}}));
    // No way by the upper two alone, unjoined: each sees one end only.
    PathPoints upper;
    GFFStruct two(0xffffffffu);
    std::vector<GFFStruct> &pair = two.addList("Path_Points");
    for (size_t i = 0; i < 2; ++i) {
        GFFStruct &q = pair.emplace_back(2);
        q.addFloat("X", places[i][0]);
        q.addFloat("Y", places[i][1]);
    }
    upper.read(two);
    CHECK(upper.plan({0, 0}, {3, 0}, clear).empty());
}

void testPlaceableAnimations() {
    CHECK(placeableRestAnimation(0) == "default");
    CHECK(placeableRestAnimation(1) == "open");
    CHECK(placeableRestAnimation(2) == "close");
    CHECK(placeableRestAnimation(5) == "off");
    CHECK(placeableRestAnimation(6) == "default");
    CHECK(placeableRestAnimation(-1) == "default");
    CHECK(placeableChangeAnimation("close", "open") == "close2open");
    CHECK(placeableChangeAnimation("default", "open") == "close2open");
    CHECK(placeableChangeAnimation("open", "close") == "open2close");
    CHECK(placeableChangeAnimation("on", "off") == "on2off");
    CHECK(placeableChangeAnimation("off", "on") == "off2on");
    CHECK(placeableChangeAnimation("on", "default") == "on2off");
    // Into `to` wins over out of `from`.
    CHECK(placeableChangeAnimation("open", "off") == "on2off");
    CHECK(placeableChangeAnimation("open", "dead") == "die");
    CHECK(placeableChangeAnimation("default", "close").empty());
    CHECK(placeableChangeAnimation("open", "open").empty());
}

} // namespace

static const reluva::test::Suite
    kSuite("odyssey.unit.areas",
           {
               {"walkmesh", [](const std::filesystem::path &) { testWalkmesh(); }},
               {"walkmesh rejects", [](const std::filesystem::path &) { testWalkmeshRejects(); }},
               {"layout", [](const std::filesystem::path &) { testLayout(); }},
               {"visibility", [](const std::filesystem::path &) { testVisibility(); }},
               {"follow camera", [](const std::filesystem::path &) { testFollowCamera(); }},
               {"camera kept out", [](const std::filesystem::path &) { testKeptOut(); }},
               {"area map", [](const std::filesystem::path &) { testAreaMap(); }},
               {"path points", [](const std::filesystem::path &) { testPathPoints(); }},
               {"placeable animations", [](const std::filesystem::path &) { testPlaceableAnimations(); }},
           });
