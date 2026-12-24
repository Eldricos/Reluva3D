// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LEGO Island's unit tests: the data viewer placing an animation's nodes
// in time (docs/engines/legoisland/formats/obj.md), on keys made here.

#include "engines/legoisland/pages/scene.h"

#include "common/maths.h"
#include "tests/support/test.h"

#include <cmath>

using namespace reluva;
using namespace reluva::legoisland;

namespace {

WdbKey key(uint32_t time, float a, float b, float c, float d = 0) {
    WdbKey k;
    k.time = time;
    k.flags = 1;
    k.value = {a, b, c, d};
    return k;
}

bool near(float a, float b) {
    return std::fabs(a - b) < 1e-4f;
}

// Before the first key its value, after the last the last's, between two
// the way from one to the other; a turn round the sphere as its keys are written.
void testKeys(const std::filesystem::path &) {
    const std::vector<WdbKey> moves = {key(1000, 0, 0, 0), key(3000, 4, 2, -2)};
    CHECK(near(keyValue(moves, 0)[0], 0) && near(keyValue(moves, 5000)[0], 4));
    const std::array<float, 4> half = keyValue(moves, 2000);
    CHECK(near(half[0], 2) && near(half[1], 1) && near(half[2], -1));

    // A quarter turn about y, then halfway: an eighth.
    const float s = std::sqrt(0.5f);
    const std::vector<WdbKey> turns = {key(0, 1, 0, 0, 0), key(1000, s, 0, s, 0)};
    const std::array<float, 4> q = keyValue(turns, 500, true);
    CHECK(near(q[0], maths::cos(0.3926991f)) && near(q[2], maths::sin(0.3926991f)));
    // The same quarter turn written negated goes the long way round, as the
    // game turns: three-eighths of a turn the other way at halfway.
    const std::vector<WdbKey> flipped = {key(0, 1, 0, 0, 0), key(1000, -s, 0, -s, 0)};
    const std::array<float, 4> longWay = keyValue(flipped, 500, true);
    CHECK(near(longWay[0], maths::cos(1.1780972f)) && near(longWay[2], -maths::sin(1.1780972f)));
    // Flag 2 on the next key takes it negated: the shorter way again.
    std::vector<WdbKey> other = flipped;
    other[1].flags = 2;
    const std::array<float, 4> shortWay = keyValue(other, 500, true);
    CHECK(near(shortWay[0], maths::cos(0.3926991f)) && near(shortWay[2], maths::sin(0.3926991f)));
    // Flag 4 on it holds the turn until then, and jumps to it.
    std::vector<WdbKey> held = turns;
    held[1].flags = 4;
    CHECK(near(keyValue(held, 999, true)[0], 1) && near(keyValue(held, 1000, true)[0], s));
    CHECK(keyValue({}, 10)[0] == 0);
}

// A child moves with its parent, turned by it; a showing key hides it from its time on.
void testPlaces(const std::filesystem::path &) {
    WdbAnimNode root;
    root.name = "-ROOT";
    WdbAnimNode parent;
    parent.name = "CAR";
    parent.translation = {key(0, 10, 0, 0), key(1000, 20, 0, 0)};
    const float s = std::sqrt(0.5f);
    parent.rotation = {key(0, s, 0, s, 0)}; // a quarter turn about y
    WdbAnimNode child;
    child.name = "WHEEL";
    child.translation = {key(0, 1, 0, 0)};
    child.morph = {key(600, 0, 0, 0)};
    parent.children.push_back(child);
    root.children.push_back(parent);

    NodePlaces places;
    placeNodes(root, 500, places);
    const gfx::Mat4 *car = places.find("car");
    CHECK(car && near((*car)[12], 15));
    const gfx::Mat4 *wheel = places.find("Wheel");
    // One along x, turned a quarter about y, is one along +z: the game turns
    // the other way round from a right-handed reading (formats/wdb.md).
    CHECK(wheel && near((*wheel)[12], 15) && near((*wheel)[14], 1));
    CHECK(places.isShown("WHEEL") && !places.find("TIRE"));
    placeNodes(root, 700, places);
    CHECK(!places.isShown("wheel") && places.isShown("car"));
    CHECK(findNode(root, "wheel") && findNode(root, "wheel")->name == "WHEEL" && !findNode(root, "tire"));
}

} // namespace

static const reluva::test::Suite kSuite("legoisland.unit.scene",
                                        {
                                            {"keys", [](const std::filesystem::path &t) { testKeys(t); }},
                                            {"places", [](const std::filesystem::path &t) { testPlaces(t); }},
                                        });
