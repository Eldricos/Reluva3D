// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Starfleet Command's unit tests: the battle as read from the running
// program's memory, and the pilot's first choices from it.

#include "common/events.h"
#include "engines/sfc/host/battle.h"
#include "engines/sfc/host/pilot.h"

#include "tests/support/test.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

// Where the game keeps a battle (docs/engines/sfc/games/sfc2/systems/battle.md),
// and room for the objects the test makes.
constexpr uint32_t kWorld = 0x83fea0;
constexpr uint32_t kTeamsPointer = 0x8872d4;
constexpr uint32_t kRelationsPointer = 0x86a758;
constexpr uint32_t kHeap = 0x1000000;
constexpr uint32_t kShipKind = 0x71bd3c;

void writeFloat(x86::Cpu &cpu, uint32_t a, float v) {
    cpu.write32(a, std::bit_cast<uint32_t>(v));
}

// A battle of three ships: the player's (1024, slot 0, at 0,0 facing +x),
// a neutral (1025, slot 1, 30 ahead) and an enemy (1026, slot 2, 37
// degrees to the right at range 5, which the player has targeted), with
// the teams' table: slot 1 neutral (5) and slot 2 an enemy (6) to slot 0.
// Each ship's systems: whole, its phasers charged 3 of 4, its speed 10 of 31.
struct Fixture {
    x86::Cpu cpu{32u << 20};
    uint32_t next = kHeap;

    uint32_t allocate(uint32_t size) {
        const uint32_t a = next;
        next += (size + 15) & ~15u;
        return a;
    }
    void ship(int id, int slot, float x, float y, int target) {
        const uint32_t a = allocate(0xb00);
        const uint32_t systems = allocate(0x920);
        cpu.write32(a + 0xac8, systems);
        writeFloat(cpu, systems + 0x6fc, 3.0f);
        writeFloat(cpu, systems + 0x700, 4.0f);
        writeFloat(cpu, systems + 0x754 + 0x18, 10.0f);
        writeFloat(cpu, systems + 0x754 + 0x1c, 31.0f);
        writeFloat(cpu, systems + 0x8bc + 0x18, 1.0f);
        cpu.write32(a, kShipKind);
        cpu.write32(a + 0x18, 3);
        cpu.write32(a + 0x28, uint32_t(target));
        writeFloat(cpu, a + 0x34, x);
        writeFloat(cpu, a + 0x38, y);
        cpu.write32(a + 0x60, uint32_t(slot));
        writeFloat(cpu, a + 0x98, 1.0f);
        writeFloat(cpu, a + 0xa0, 0.0f);
        cpu.write32(kWorld + 0x30 + 4 * uint32_t(id), a);
    }
    // A ship's shields (the player's by default), nine boxes a facing, and
    // weapons on its mounts, the photon tubes holding what a shot takes or nothing.
    void arm(const int (&shield)[6], const std::vector<int> &weapons, bool armed = true, uint32_t id = 1024) {
        const uint32_t systems = cpu.read32(cpu.read32(kWorld + 0x30 + 4 * id) + 0xac8);
        const uint32_t group = allocate(0x80);
        cpu.write32(systems + 0x584 + 4 * 28, group);
        for (uint32_t i = 0; i < 6; ++i) {
            const uint32_t facing = allocate(0x20);
            cpu.write32(facing + 0x10, uint32_t(shield[i]));
            cpu.write32(facing + 0x14, 0x480);
            cpu.write32(group + 0x5c + 4 * i, facing);
        }
        for (uint32_t i = 0; i < weapons.size(); ++i) {
            const uint32_t mount = allocate(0x40);
            cpu.write32(mount + 0xc, uint32_t(weapons[i]));
            writeFloat(cpu, mount + 0x38, 4.0f);
            writeFloat(cpu, mount + 0x3c, armed ? 4.0f : 1.5f);
            cpu.write32(systems + 0x584 + 4 * (52 + i), mount);
        }
    }
    Fixture() {
        cpu.write32(kWorld + 0x24, 1024);
        const uint32_t teams = allocate(0x6204);
        cpu.write32(teams + 0x6200, 0);
        cpu.write32(kTeamsPointer, teams);
        const uint32_t relations = allocate(0x100);
        const uint32_t row = allocate(0x100);
        cpu.write32(relations + 0x54, row);
        cpu.write32(row + 0x10 + 4 * 1, 5);
        cpu.write32(row + 0x10 + 4 * 2, 6);
        cpu.write32(kRelationsPointer, relations);
        ship(1024, 0, 0.0f, 0.0f, 1026);
        ship(1025, 1, 300.0f, 0.0f, -1);
        ship(1026, 2, 40.0f, -30.0f, 1024);
    }
};

void testObjects() {
    Fixture f;
    const sfc::Battle battle(f.cpu);
    CHECK(battle.running());
    CHECK(battle.playerId() == 1024);
    const auto objects = battle.objects();
    CHECK(objects.size() == 3);
    const sfc::Battle::Object me = battle.object(1024);
    const sfc::Battle::Object delegate = battle.object(1025);
    const sfc::Battle::Object enemy = battle.object(1026);
    CHECK(me.ship && me.relation == 1 && me.friendly());
    CHECK(delegate.relation == 5 && !delegate.friendly() && !delegate.hostile());
    CHECK(enemy.relation == 6 && enemy.hostile());
    CHECK(me.target == 1026);
    CHECK(me.mounts.empty() && me.shieldMax[0] == 0);
    CHECK(me.health == 1.0f && me.phaserCharge == 3.0f && me.phaserCapacity == 4.0f);
    CHECK(me.speed == 10.0f && me.maxSpeed == 31.0f);
    CHECK(std::fabs(sfc::Battle::range(me, delegate) - 30.0f) < 0.01f);
    CHECK(battle.object(1027).address == 0);
    CHECK(enemy.called("#1026") && !enemy.called("#1025") && !enemy.called("#1026x") && !enemy.called("#"));
}

// What the pilot pressed in its first frames, or in so many from a later one.
std::vector<sfc::Pilot::Action> fly(sfc::Pilot &pilot, uint64_t frames, uint64_t from = 1) {
    std::vector<sfc::Pilot::Action> got;
    for (uint64_t frame = from; frame < from + frames; ++frame)
        if (auto a = pilot.step(frame))
            got.push_back(*a);
    return got;
}

bool pressed(const std::vector<sfc::Pilot::Action> &got, uint32_t key) {
    for (const auto &a : got)
        if (a.key == key)
            return true;
    return false;
}

// The pilot's first inputs: red alert and the nearest enemy chosen;
// then, the enemy forward on the right at range 5, the helm's follow,
// the right-forward shield reinforced, the speed raised and a shot.
void testPilot() {
    Fixture f;
    sfc::Pilot pilot(f.cpu);
    const auto got = fly(pilot, 20);
    CHECK(got.size() >= 6);
    if (got.size() < 6)
        return;
    CHECK(got[0].key == 'r');
    CHECK(got[1].key == '`');
    CHECK(pressed(got, key::kKpMultiply));
    CHECK(pressed(got, key::kKp0 + 9));
    CHECK(pressed(got, 's'));
    CHECK(pressed(got, 'z'));
}

// Of the two shields the enemy is between, the weaker is reinforced: at
// 37 degrees to the right, the forward one when it's down to four boxes.
void testWeakerShield() {
    Fixture f;
    f.arm({4 * 128, 0x480, 0x480, 0x480, 0x480, 0x480}, {0, 33});
    sfc::Pilot pilot(f.cpu);
    const auto got = fly(pilot, 20);
    CHECK(pressed(got, key::kKp0 + 8));
    CHECK(!pressed(got, key::kKp0 + 9));
    const sfc::Battle::Object me = sfc::Battle(f.cpu).object(1024);
    CHECK(me.shield[0] == 4 * 128 && me.shieldMax[0] == 0x480);
    CHECK(me.mounts.size() == 2 && me.mounts[0].weapon == 0 && me.mounts[1].weapon == 33);
}

// Each weapon by its reach: photons (31) aren't fired at range 40, nor
// phasers that aren't charged; Ph-1s (76) are, charged.
void testReach() {
    CHECK(sfc::Battle::weaponRange(0) == 31.0f);
    CHECK(sfc::Battle::weaponRange(33) == 76.0f);
    CHECK(sfc::Battle::weaponRange(7) == 0.0f);
    Fixture f;
    const int whole[6] = {0x480, 0x480, 0x480, 0x480, 0x480, 0x480};
    f.arm(whole, {0});
    const uint32_t enemy = f.cpu.read32(kWorld + 0x30 + 4 * 1026);
    writeFloat(f.cpu, enemy + 0x34, 400.0f);
    writeFloat(f.cpu, enemy + 0x38, 0.0f);
    sfc::Pilot pilot(f.cpu);
    CHECK(!pressed(fly(pilot, 20), 'z'));

    Fixture g;
    g.arm(whole, {33});
    const uint32_t far = g.cpu.read32(kWorld + 0x30 + 4 * 1026);
    writeFloat(g.cpu, far + 0x34, 400.0f);
    writeFloat(g.cpu, far + 0x38, 0.0f);
    sfc::Pilot phasers(g.cpu);
    CHECK(pressed(fly(phasers, 20), 'z'));
}

// A photon tube is fired once armed, at an enemy ahead and in reach, and
// not before.
void testPhotonArmed() {
    const int whole[6] = {0x480, 0x480, 0x480, 0x480, 0x480, 0x480};
    Fixture f;
    f.arm(whole, {0, 0}, false);
    CHECK(sfc::Battle(f.cpu).object(1024).photonsArmed == 0);
    sfc::Pilot arming(f.cpu);
    CHECK(!pressed(fly(arming, 20), 'z'));
    Fixture g;
    g.arm(whole, {0, 0});
    CHECK(sfc::Battle(g.cpu).object(1024).photonsArmed == 2);
    sfc::Pilot armed(g.cpu);
    CHECK(pressed(fly(armed, 20), 'z'));
}

// Armed hellbores hold the phasers' fire until the enemy is within 9,
// where their hits are heaviest; charging, they hold nothing.
void testHellboreHeld() {
    CHECK(sfc::Battle::weaponRange(9) == 41.0f);
    const int whole[6] = {0x480, 0x480, 0x480, 0x480, 0x480, 0x480};
    const auto at = [&](float x, bool armed) {
        Fixture f;
        f.arm(whole, {9, 33}, armed);
        CHECK(sfc::Battle(f.cpu).object(1024).hellboresArmed == (armed ? 1 : 0));
        const uint32_t enemy = f.cpu.read32(kWorld + 0x30 + 4 * 1026);
        writeFloat(f.cpu, enemy + 0x34, x);
        writeFloat(f.cpu, enemy + 0x38, 0.0f);
        sfc::Pilot pilot(f.cpu);
        return pressed(fly(pilot, 20), 'z');
    };
    CHECK(!at(300.0f, true));
    CHECK(at(50.0f, true));
    CHECK(at(300.0f, false));
}

// A ship whose hellbores are charging keeps to a quarter of its speed;
// armed, it goes as fast as it can.
void testHellboreArming() {
    const int whole[6] = {0x480, 0x480, 0x480, 0x480, 0x480, 0x480};
    const auto keys = [&](bool armed) {
        Fixture f;
        f.arm(whole, {9}, armed);
        CHECK(sfc::Battle(f.cpu).object(1024).hellbores == 1);
        const uint32_t enemy = f.cpu.read32(kWorld + 0x30 + 4 * 1026);
        writeFloat(f.cpu, enemy + 0x34, 400.0f);
        writeFloat(f.cpu, enemy + 0x38, 0.0f);
        sfc::Pilot pilot(f.cpu);
        return fly(pilot, 20);
    };
    const auto charging = keys(false);
    CHECK(pressed(charging, 'a') && !pressed(charging, 's'));
    const auto armed = keys(true);
    CHECK(pressed(armed, 's') && !pressed(armed, 'a'));
}

// Disruptors drain at full speed as hellbores do, so charging they hold
// the ship to a quarter of its speed; armed, they hold fire until the
// target is within 9, where an overloaded shot can go, unless it's a body
// or the shot isn't overloaded.
void testDisruptors() {
    CHECK(sfc::Battle::weaponRange(5) == 41.0f);
    const int whole[6] = {0x480, 0x480, 0x480, 0x480, 0x480, 0x480};
    const auto keys = [&](float x, bool armed) {
        Fixture f;
        f.arm(whole, {5, 5}, armed);
        const sfc::Battle::Object me = sfc::Battle(f.cpu).object(1024);
        CHECK(me.disruptors == 2 && me.disruptorsArmed == (armed ? 2 : 0));
        const uint32_t enemy = f.cpu.read32(kWorld + 0x30 + 4 * 1026);
        writeFloat(f.cpu, enemy + 0x34, x);
        writeFloat(f.cpu, enemy + 0x38, 0.0f);
        sfc::Pilot pilot(f.cpu);
        return fly(pilot, 20);
    };
    const auto charging = keys(600.0f, false);
    CHECK(pressed(charging, 'a') && !pressed(charging, 's') && !pressed(charging, 'z'));
    CHECK(pressed(keys(50.0f, true), 'z'));
    const auto far = keys(300.0f, true);
    CHECK(!pressed(far, 'z') && pressed(far, 's'));
    // Not overloaded, a shot holds 2 and goes from 41: nothing is held.
    {
        Fixture f;
        f.arm(whole, {5}, true);
        const uint32_t systems = f.cpu.read32(f.cpu.read32(kWorld + 0x30 + 4 * 1024) + 0xac8);
        const uint32_t mount = f.cpu.read32(systems + 0x584 + 4 * 52);
        writeFloat(f.cpu, mount + 0x38, 2.0f);
        writeFloat(f.cpu, mount + 0x3c, 2.0f);
        const uint32_t enemy = f.cpu.read32(kWorld + 0x30 + 4 * 1026);
        writeFloat(f.cpu, enemy + 0x34, 300.0f);
        writeFloat(f.cpu, enemy + 0x38, 0.0f);
        sfc::Pilot pilot(f.cpu);
        CHECK(pressed(fly(pilot, 20), 'z'));
    }
    // A body is orbited from beyond 9, so there the disruptors hold nothing.
    Fixture f;
    f.arm(whole, {5}, true);
    const uint32_t base = f.cpu.read32(kWorld + 0x30 + 4 * 1026);
    writeFloat(f.cpu, base + 0x2c, 150.0f);
    writeFloat(f.cpu, base + 0x34, 300.0f);
    writeFloat(f.cpu, base + 0x38, 0.0f);
    sfc::Pilot pilot(f.cpu);
    CHECK(pressed(fly(pilot, 20), 'z'));
}

// Held off between 15 and 30: within 15 it lets the target go to run
// out; between, it fires; beyond 30 it holds fire. A fighter nearer is
// passed over for a ship farther off, picked with T.
void testStandOff() {
    const auto place = [](Fixture &f, uint32_t id, float x, float radius) {
        const uint32_t a = f.cpu.read32(kWorld + 0x30 + 4 * id);
        writeFloat(f.cpu, a + 0x2c, radius);
        writeFloat(f.cpu, a + 0x34, x);
        writeFloat(f.cpu, a + 0x38, 0.0f);
    };
    const auto keys = [&](float x) {
        Fixture f;
        place(f, 1026, x, 15.0f);
        sfc::Pilot pilot(f.cpu);
        pilot.standOff(15.0f, 30.0f);
        return fly(pilot, 40);
    };
    const auto close = keys(100.0f);
    CHECK(pressed(close, '\\') && !pressed(close, 'z'));
    CHECK(pressed(keys(200.0f), 'z'));
    CHECK(!pressed(keys(400.0f), 'z'));
    Fixture f;
    place(f, 1026, 200.0f, 15.0f);
    f.ship(1027, 2, 170.0f, 0.0f, 1024);
    place(f, 1027, 170.0f, 3.0f);
    const uint32_t me = f.cpu.read32(kWorld + 0x30 + 4 * 1024);
    f.cpu.write32(me + 0x28, 1027);
    sfc::Pilot pilot(f.cpu);
    pilot.standOff(15.0f, 30.0f);
    const auto passedOver = fly(pilot, 40);
    CHECK(pressed(passedOver, 't') && !pressed(passedOver, 'z'));
}

// Facing +x and told to pass a place to the north, or the south, on the
// way to a ship, it calls up the 2D map (TAB) and clicks it 50 above, or
// below, the ship's place there, not before the map has had 20 frames to
// come up; never the view.
void testMapHelm() {
    const auto steer = [](float y) {
        Fixture f;
        f.cpu.write32(f.cpu.read32(kWorld + 0x30 + 4 * 1024) + 0x28, 0xffffffff);
        const uint32_t neutral = f.cpu.read32(kWorld + 0x30 + 4 * 1025);
        for (uint32_t i = 0; i < 7; ++i)
            f.cpu.write8(neutral + 0x13c + i, uint8_t("DefSat"[i]));
        sfc::Pilot pilot(f.cpu);
        pilot.approach("DefSat");
        pilot.via(0.0f, y);
        uint64_t map = 0;
        std::vector<std::pair<uint64_t, sfc::Pilot::Action>> clicks;
        for (uint64_t frame = 1; frame < 200; ++frame)
            if (auto a = pilot.step(frame)) {
                if (a->key == key::kTab && map == 0)
                    map = frame;
                if (a->key == 0)
                    clicks.emplace_back(frame, *a);
            }
        return std::make_pair(map, clicks);
    };
    for (const auto &[y, clickY] : {std::pair{3000.0f, 78}, std::pair{-3000.0f, 178}}) {
        const auto [map, clicks] = steer(y);
        CHECK(map > 0 && !clicks.empty());
        CHECK(clicks.front().first >= map + 20);
        CHECK(std::all_of(clicks.begin(), clicks.end(),
                          [&](const auto &c) { return c.second.x == 87 && c.second.y == clickY; }));
    }
}

// At 10 of its 31 it speeds up to fight; held to 8 it slows instead, and
// a hold from a later frame changes nothing before it.
void testSpeedCap() {
    const auto keys = [](uint64_t from, float most) {
        Fixture f;
        sfc::Pilot pilot(f.cpu);
        if (most > 0)
            pilot.speedCap(from, most);
        return fly(pilot, 40);
    };
    const auto free = keys(0, 0.0f);
    CHECK(pressed(free, 's') && !pressed(free, 'a'));
    const auto held = keys(0, 8.0f);
    CHECK(pressed(held, 'a') && !pressed(held, 's'));
    const auto later = keys(1000, 8.0f);
    CHECK(pressed(later, 's') && !pressed(later, 'a'));
}

// An enemy close astern: the aft shield reinforced, the speed lowered to
// turn tighter, and no photon fired, its tubes bearing forward.
void testAstern() {
    Fixture f;
    const int whole[6] = {0x480, 0x480, 0x480, 0x480, 0x480, 0x480};
    f.arm(whole, {0});
    const uint32_t me = f.cpu.read32(kWorld + 0x30 + 4 * 1024);
    writeFloat(f.cpu, f.cpu.read32(me + 0xac8) + 0x754 + 0x18, 31.0f);
    const uint32_t enemy = f.cpu.read32(kWorld + 0x30 + 4 * 1026);
    writeFloat(f.cpu, enemy + 0x34, -50.0f);
    writeFloat(f.cpu, enemy + 0x38, 0.0f);
    sfc::Pilot pilot(f.cpu);
    const auto got = fly(pilot, 20);
    CHECK(pressed(got, key::kKpMultiply));
    CHECK(pressed(got, key::kKp0 + 2));
    CHECK(pressed(got, 'a'));
    CHECK(!pressed(got, 'z'));
}

// An asteroid dead ahead at 150: the way 15 degrees off still passes it
// within 70, so the nearest clear way is 30 off; one off the path blocks
// nothing.
void testClearCourse() {
    Fixture f;
    const uint32_t rock = f.allocate(0x100);
    f.cpu.write32(rock, 0x71acf8);
    writeFloat(f.cpu, rock + 0x34, 150.0f);
    writeFloat(f.cpu, rock + 0x38, 0.0f);
    f.cpu.write32(kWorld + 0x30 + 4 * 5, rock);
    const sfc::Battle battle(f.cpu);
    const sfc::Battle::Object me = battle.object(1024);
    const sfc::Battle::Object asteroid = battle.object(5);
    CHECK(asteroid.asteroid && !asteroid.ship && !me.asteroid);
    CHECK(std::fabs(std::fabs(sfc::Pilot::clearCourse(me, {asteroid}, 0.0f)) - 30.0f) < 0.01f);
    sfc::Battle::Object aside = asteroid;
    aside.y = 200.0f;
    CHECK(sfc::Pilot::clearCourse(me, {aside}, 0.0f) == 0.0f);
    CHECK(sfc::Pilot::clearCourse(me, {}, 40.0f) == 40.0f);
    // A planet 400 ahead and 200 aside, its radius 150, blocks the way an
    // asteroid there leaves clear.
    sfc::Battle::Object planet = aside;
    planet.asteroid = false;
    planet.ship = true;
    planet.x = 400.0f;
    CHECK(sfc::Pilot::clearCourse(me, {planet}, 0.0f) == 0.0f);
    planet.radius = 150.0f;
    CHECK(sfc::Pilot::clearCourse(me, {planet}, 0.0f) != 0.0f);
}

// A capture follows the ship named and engages the tractor beam (J, then
// ENGAGE) once within range 3, not before, and only once.
void testCapture() {
    Fixture f;
    const uint32_t prize = f.cpu.read32(kWorld + 0x30 + 4 * 1026);
    for (uint32_t i = 0; i < 9; ++i)
        f.cpu.write8(prize + 0x13c + i, uint8_t("FSPh-126"[i]));
    const auto tractor = [](const std::vector<sfc::Pilot::Action> &actions) {
        int presses = 0;
        int engages = 0;
        for (const auto &a : actions) {
            presses += a.key == 'j';
            engages += a.key == 0 && a.x == 57 && a.y == 380;
        }
        return std::make_pair(presses, engages);
    };
    sfc::Pilot far(f.cpu);
    far.capture("FSPh-126");
    CHECK(tractor(fly(far, 100)) == std::make_pair(0, 0));
    writeFloat(f.cpu, prize + 0x34, 20.0f);
    writeFloat(f.cpu, prize + 0x38, -10.0f);
    sfc::Pilot near(f.cpu);
    near.capture("FSPh-126");
    CHECK(tractor(fly(near, 200)) == std::make_pair(1, 1));
}

// A ship towed is fired on only when asked: with the phasers empty, Z
// for an armed plasma torpedo once the beam holds it.
void testTowFire() {
    const auto fires = [](bool asked) {
        Fixture f;
        const int whole[6] = {0x480, 0x480, 0x480, 0x480, 0x480, 0x480};
        f.arm(whole, {12});
        const uint32_t player = f.cpu.read32(kWorld + 0x30 + 4 * 1024);
        writeFloat(f.cpu, f.cpu.read32(player + 0xac8) + 0x6fc, 0.0f);
        const uint32_t prize = f.cpu.read32(kWorld + 0x30 + 4 * 1026);
        for (uint32_t i = 0; i < 9; ++i)
            f.cpu.write8(prize + 0x13c + i, uint8_t("IKF Kargo"[i]));
        writeFloat(f.cpu, prize + 0x34, 20.0f);
        writeFloat(f.cpu, prize + 0x38, -10.0f);
        CHECK(sfc::Battle(f.cpu).object(1024).heavyArmed == 1);
        sfc::Pilot pilot(f.cpu);
        pilot.capture("IKF Kargo");
        if (asked)
            pilot.fireWhileTowing();
        return pressed(fly(pilot, 200), 'z');
    };
    CHECK(!fires(false));
    CHECK(fires(true));
}

// An ESG is taken offline by its panel while no enemy is near its
// sphere's edge, all the weapons saved as group 1 first and selected again
// after; and brought online by its radius button and fired once an
// enemy ship, or an enemy's drone, comes within the band round radius 1,
// and left online with one within 12 beyond the edge.
void testEsg() {
    const auto clicked = [](const std::vector<sfc::Pilot::Action> &actions, int x, int y) {
        return std::any_of(actions.begin(), actions.end(),
                           [&](const sfc::Pilot::Action &a) { return a.key == 0 && a.down && a.x == x && a.y == y; });
    };
    // The enemy put out at range 30, beyond what keeps the sphere online.
    const auto esg = [](Fixture &f, bool online) {
        const int whole[6] = {0x480, 0x480, 0x480, 0x480, 0x480, 0x480};
        f.arm(whole, {17});
        writeFloat(f.cpu, f.cpu.read32(kWorld + 0x30 + 4 * 1026) + 0x34, 300.0f);
        const uint32_t player = f.cpu.read32(kWorld + 0x30 + 4 * 1024);
        const uint32_t mount = f.cpu.read32(f.cpu.read32(player + 0xac8) + 0x584 + 4 * 52);
        f.cpu.write8(mount + 0x100, 2);
        f.cpu.write8(mount + 0x45, online ? 1 : 0);
    };
    {
        Fixture f;
        esg(f, true);
        const sfc::Battle::Object me = sfc::Battle(f.cpu).object(1024);
        CHECK(me.mounts.size() == 1 && me.mounts[0].radius == 1 && me.mounts[0].online);
        sfc::Pilot pilot(f.cpu);
        pilot.esgMount(60, 291);
        const std::vector<sfc::Pilot::Action> got = fly(pilot, 500);
        CHECK(std::any_of(got.begin(), got.end(), [](const sfc::Pilot::Action &a) { return a.key == '1' && a.ctrl; }));
        CHECK(clicked(got, 60, 291) && clicked(got, 122, 381) && !clicked(got, 118, 455));
        CHECK(std::any_of(got.begin(), got.end(), [](const sfc::Pilot::Action &a) { return a.key == '1' && !a.ctrl; }));
    }
    const auto fires = [&](Fixture &f) {
        sfc::Pilot pilot(f.cpu);
        pilot.esgMount(60, 291);
        const std::vector<sfc::Pilot::Action> got = fly(pilot, 500);
        return clicked(got, 118, 455) && !clicked(got, 122, 381);
    };
    {
        Fixture f;
        esg(f, false);
        CHECK(!fires(f));
        const uint32_t enemy = f.cpu.read32(kWorld + 0x30 + 4 * 1026);
        writeFloat(f.cpu, enemy + 0x34, 12.0f);
        writeFloat(f.cpu, enemy + 0x38, -9.0f);
        CHECK(fires(f));
    }
    {
        Fixture f;
        esg(f, false);
        const uint32_t drone = f.allocate(0x80);
        f.cpu.write32(drone, 0x71c824);
        writeFloat(f.cpu, drone + 0x34, 15.0f);
        f.cpu.write32(drone + 0x60, 2);
        f.cpu.write32(kWorld + 0x30 + 4 * 1027, drone);
        CHECK(sfc::Battle(f.cpu).object(1027).seeker && sfc::Battle(f.cpu).object(1027).hostile());
        CHECK(fires(f));
    }
    {
        Fixture f;
        esg(f, true);
        writeFloat(f.cpu, f.cpu.read32(kWorld + 0x30 + 4 * 1026) + 0x34, 50.0f);
        sfc::Pilot pilot(f.cpu);
        pilot.esgMount(60, 291);
        CHECK(!clicked(fly(pilot, 500), 122, 381));
    }
}

// Each ESG is managed by its own place in the weapons display, in mount
// order: both Shift-clicked out of group 1 first, then, with two online and
// no enemy near, the first taken offline, then the second.
void testTwoEsgs() {
    Fixture f;
    const int whole[6] = {0x480, 0x480, 0x480, 0x480, 0x480, 0x480};
    f.arm(whole, {17, 17});
    writeFloat(f.cpu, f.cpu.read32(kWorld + 0x30 + 4 * 1026) + 0x34, 300.0f);
    const uint32_t player = f.cpu.read32(kWorld + 0x30 + 4 * 1024);
    const uint32_t systems = f.cpu.read32(player + 0xac8);
    for (uint32_t i = 0; i < 2; ++i) {
        const uint32_t mount = f.cpu.read32(systems + 0x584 + 4 * (52 + i));
        f.cpu.write8(mount + 0x100, 2);
        f.cpu.write8(mount + 0x45, 1);
    }
    sfc::Pilot pilot(f.cpu);
    pilot.esgMount(118, 283);
    pilot.esgMount(90, 305);
    std::vector<int> mounts;
    std::vector<int> outOfGroup;
    for (const sfc::Pilot::Action &a : fly(pilot, 500))
        if (a.key == 0 && a.down && (a.x == 118 || a.x == 90))
            (a.shift ? outOfGroup : mounts).push_back(a.x);
    CHECK(outOfGroup == std::vector<int>({118, 90}));
    // The test's memory doesn't take the clicks, so the first is clicked again after its settle.
    CHECK(mounts.size() >= 2 && mounts[0] == 118);
    f.cpu.write8(f.cpu.read32(systems + 0x584 + 4 * 52) + 0x45, 0);
    sfc::Pilot later(f.cpu);
    later.esgMount(118, 283);
    later.esgMount(90, 305);
    mounts.clear();
    for (const sfc::Pilot::Action &a : fly(later, 500))
        if (a.key == 0 && a.down && !a.shift && (a.x == 118 || a.x == 90))
            mounts.push_back(a.x);
    CHECK(!mounts.empty() && mounts[0] == 90 &&
          std::none_of(mounts.begin(), mounts.end(), [](int x) { return x == 118; }));
}

// A boarding follows the ship named and sends the marines from the
// security officer's panel (CAPTURE, ALL MARINES) once within range 4, not
// before; with the ship gone, the next named is boarded.
void testBoard() {
    Fixture f;
    const uint32_t prize = f.cpu.read32(kWorld + 0x30 + 4 * 1026);
    for (uint32_t i = 0; i < 9; ++i)
        f.cpu.write8(prize + 0x13c + i, uint8_t("ISC Tr #1"[i]));
    const auto sent = [](const std::vector<sfc::Pilot::Action> &actions) {
        int security = 0;
        int marines = 0;
        for (const auto &a : actions) {
            security += a.key == 0 && a.x == 183 && a.y == 75;
            marines += a.key == 0 && a.x == 88 && a.y == 217;
        }
        return std::make_pair(security, marines);
    };
    sfc::Pilot far(f.cpu);
    far.board("ISC Tr #1");
    CHECK(sent(fly(far, 100)) == std::make_pair(0, 0));
    writeFloat(f.cpu, prize + 0x34, 20.0f);
    writeFloat(f.cpu, prize + 0x38, -10.0f);
    sfc::Pilot near(f.cpu);
    near.board("ISC Tr #1");
    near.board("ISC Tr #2");
    CHECK(sent(fly(near, 200)) == std::make_pair(1, 1));
    // The panel given time to open between its clicks: in one go, CAPTURE
    // and ALL MARINES fell on the helm's panel.
    sfc::Pilot settled(f.cpu);
    settled.board("ISC Tr #1");
    std::vector<uint64_t> clicked;
    for (uint64_t frame = 1; frame < 200; ++frame)
        if (auto a = settled.step(frame);
            a && a->key == 0 &&
            ((a->x == 183 && a->y == 75) || (a->x == 45 && a->y == 43) || (a->x == 88 && a->y == 217)))
            clicked.push_back(frame);
    CHECK(clicked.size() == 3 && clicked[1] >= clicked[0] + 10 && clicked[2] >= clicked[1] + 10);
    // With a place to pass first, it steers for that by clicks, nothing
    // targeted: a target held is let go first (DeSelect, \), no click till then.
    sfc::Pilot round(f.cpu);
    round.board("ISC Tr #1");
    round.via(0.0f, 3000.0f);
    const auto letGo = fly(round, 200);
    CHECK(pressed(letGo, '\\') && std::none_of(letGo.begin(), letGo.end(), [](const auto &a) { return a.key == 0; }));
    const uint32_t me = f.cpu.read32(kWorld + 0x30 + 4 * 1024);
    f.cpu.write32(me + 0x28, 0xffffffff);
    sfc::Pilot round2(f.cpu);
    round2.board("ISC Tr #1");
    round2.via(0.0f, 3000.0f);
    const auto steering = fly(round2, 200);
    CHECK(sent(steering) == std::make_pair(0, 0));
    CHECK(std::none_of(steering.begin(), steering.end(), [](const auto &a) { return a.key == 't'; }));
    CHECK(std::any_of(steering.begin(), steering.end(), [](const auto &a) { return a.key == 0; }));
    f.cpu.write32(me + 0x28, 1026);
    // Its shield up, the marines sent again 600 frames on; told to unshield
    // it, fired on instead, and none sent while the shield holds.
    const int up[6] = {9 * 128, 9 * 128, 9 * 128, 9 * 128, 9 * 128, 9 * 128};
    f.arm(up, {}, true, 1026);
    sfc::Pilot again(f.cpu);
    again.board("ISC Tr #1");
    const auto sentAgain = fly(again, 1000);
    CHECK(sent(sentAgain) == std::make_pair(2, 2) && !pressed(sentAgain, 'z'));
    sfc::Pilot unshield(f.cpu);
    unshield.board("ISC Tr #1");
    unshield.unshield(4.0f);
    const auto fired = fly(unshield, 1000);
    CHECK(sent(fired) == std::make_pair(0, 0) && pressed(fired, 'z'));
    // Seen down once while out of reach, it's closed on and boarded though
    // the shield's back up, unfired on.
    const int down[6] = {};
    f.arm(down, {}, true, 1026);
    writeFloat(f.cpu, prize + 0x34, 100.0f);
    fly(unshield, 1);
    f.arm(up, {}, true, 1026);
    writeFloat(f.cpu, prize + 0x34, 20.0f);
    const auto closed = fly(unshield, 200);
    CHECK(sent(closed) == std::make_pair(1, 1) && !pressed(closed, 'z'));
    // Not fired on while the marines are at work, though the shield's up.
    CHECK(!pressed(fly(unshield, 300), 'z'));
    // Taken and gone: the second isn't there, so it fights on.
    f.cpu.write32(kWorld + 0x30 + 4 * 1026, 0);
    CHECK(sent(fly(near, 400)) == std::make_pair(0, 0));
}

// A ship to board that has yet to come is waited for, not passed over:
// boarded once it comes, as Massacre's transport from its station.
void testBoardLater() {
    Fixture f;
    const uint32_t prize = f.cpu.read32(kWorld + 0x30 + 4 * 1026);
    writeFloat(f.cpu, prize + 0x34, 20.0f);
    writeFloat(f.cpu, prize + 0x38, -10.0f);
    const auto sent = [](const std::vector<sfc::Pilot::Action> &actions) {
        return std::any_of(actions.begin(), actions.end(),
                           [](const auto &a) { return a.key == 0 && a.x == 88 && a.y == 217; });
    };
    sfc::Pilot pilot(f.cpu);
    pilot.board("ISC Tr #1");
    CHECK(!sent(fly(pilot, 200)));
    for (uint32_t i = 0; i < 9; ++i)
        f.cpu.write8(prize + 0x13c + i, uint8_t("ISC Tr #1"[i]));
    CHECK(sent(fly(pilot, 200)));
}

// A ship bombarded is fired on only from about the range given, never
// boarded: the planet and starbase that destroy what comes closer.
void testBombard() {
    Fixture f;
    const uint32_t prize = f.cpu.read32(kWorld + 0x30 + 4 * 1026);
    for (uint32_t i = 0; i < 9; ++i)
        f.cpu.write8(prize + 0x13c + i, uint8_t("ISC Tr #1"[i]));
    writeFloat(f.cpu, prize + 0x34, 20.0f);
    writeFloat(f.cpu, prize + 0x38, -10.0f);
    const int up[6] = {9 * 128, 9 * 128, 9 * 128, 9 * 128, 9 * 128, 9 * 128};
    f.arm(up, {}, true, 1026);
    const auto marines = [](const std::vector<sfc::Pilot::Action> &actions) {
        return std::any_of(actions.begin(), actions.end(),
                           [](const auto &a) { return a.key == 0 && a.x == 88 && a.y == 217; });
    };
    sfc::Pilot close(f.cpu);
    close.bombard("ISC Tr #1", 2.0f);
    const auto there = fly(close, 1000);
    CHECK(pressed(there, 'z') && !marines(there));
    sfc::Pilot afar(f.cpu);
    afar.bombard("ISC Tr #1", 30.0f);
    const auto outOfReach = fly(afar, 1000);
    CHECK(!pressed(outOfReach, 'z') && !marines(outOfReach));
}

// A ship to attack is picked with T and fought though the game counts it
// neutral (the delegate, relation 5), before the enemy targeted; with none
// of that name left, the enemy is fought.
void testAttack() {
    Fixture f;
    const uint32_t neutral = f.cpu.read32(kWorld + 0x30 + 4 * 1025);
    for (uint32_t i = 0; i < 7; ++i)
        f.cpu.write8(neutral + 0x13c + i, uint8_t("DefSat"[i]));
    const uint32_t me = f.cpu.read32(kWorld + 0x30 + 4 * 1024);
    // Within T's reach and nothing in the way, the helm takes it there: no clicks on the view.
    writeFloat(f.cpu, neutral + 0x38, 300.0f);
    sfc::Pilot going(f.cpu);
    going.attack("DefSat");
    const auto steering = fly(going, 200);
    CHECK(pressed(steering, 't') && !pressed(steering, 'z'));
    CHECK(std::none_of(steering.begin(), steering.end(), [](const auto &a) { return a.key == 0; }));
    // Beyond T's reach, it's flown to by clicks, nothing targeted.
    f.cpu.write32(me + 0x28, 0xffffffff);
    writeFloat(f.cpu, neutral + 0x38, 1000.0f);
    sfc::Pilot far(f.cpu);
    far.attack("DefSat");
    const auto clicked = fly(far, 200);
    CHECK(std::any_of(clicked.begin(), clicked.end(), [](const auto &a) { return a.key == 0; }));
    CHECK(!pressed(clicked, 't') && !pressed(clicked, 'z'));
    // Come up to, it's picked with T, and once targeted fought.
    writeFloat(f.cpu, neutral + 0x34, 4.0f);
    writeFloat(f.cpu, neutral + 0x38, 0.0f);
    sfc::Pilot near(f.cpu);
    near.attack("DefSat");
    const auto picking = fly(near, 200);
    CHECK(pressed(picking, 't') && !pressed(picking, 'z'));
    f.cpu.write32(me + 0x28, 1025);
    CHECK(pressed(fly(near, 200), 'z'));
    // None of that name left, the enemy is fought.
    f.cpu.write32(kWorld + 0x30 + 4 * 1025, 0);
    f.cpu.write32(me + 0x28, 1026);
    const uint32_t enemy = f.cpu.read32(kWorld + 0x30 + 4 * 1026);
    writeFloat(f.cpu, enemy + 0x34, 4.0f);
    writeFloat(f.cpu, enemy + 0x38, -3.0f);
    sfc::Pilot after(f.cpu);
    after.attack("DefSat");
    const auto onward = fly(after, 200);
    CHECK(!pressed(onward, 't') && pressed(onward, 'z'));
}

// The object to hail: in reach and targeted, the communications icon
// clicked, then the hail and its offer in their place, three clicks in
// all and no nearest enemy chosen till then; out of reach, flown to by
// clicks if it's a body standing still, else followed by the helm.
void testHail() {
    Fixture f;
    f.cpu.write32(f.cpu.read32(kWorld + 0x30 + 4 * 1024) + 0x28, 1025);
    sfc::Pilot pilot(f.cpu);
    pilot.hail("#1025");
    const auto got = fly(pilot, 400);
    std::vector<std::pair<int, int>> clicks;
    for (const auto &a : got) {
        if (clicks.size() < 3)
            CHECK(a.key != '`');
        if (a.key == 0)
            clicks.emplace_back(a.x, a.y);
    }
    CHECK(clicks.size() == 3);
    if (clicks.size() == 3) {
        CHECK(clicks[0] == std::make_pair(183, 114));
        CHECK(clicks[1] == std::make_pair(85, 212) && clicks[2] == clicks[1]);
    }

    Fixture g;
    const uint32_t relay = g.cpu.read32(kWorld + 0x30 + 4 * 1025);
    writeFloat(g.cpu, relay + 0x2c, 70.0f);
    writeFloat(g.cpu, relay + 0x34, 3000.0f);
    writeFloat(g.cpu, g.cpu.read32(relay + 0xac8) + 0x754 + 0x18, 0.0f);
    g.cpu.write32(g.cpu.read32(kWorld + 0x30 + 4 * 1024) + 0x28, 0xffffffff);
    sfc::Pilot far(g.cpu);
    far.hail("#1025");
    const auto flown = fly(far, 100);
    CHECK(pressed(flown, 's'));
    CHECK(!pressed(flown, '`'));

    // One under way is picked with T and followed by the helm, not flown to by clicks.
    Fixture h;
    writeFloat(h.cpu, h.cpu.read32(kWorld + 0x30 + 4 * 1025) + 0x34, 3000.0f);
    const uint32_t me = h.cpu.read32(kWorld + 0x30 + 4 * 1024);
    h.cpu.write32(me + 0x28, 0xffffffff);
    sfc::Pilot chasing(h.cpu);
    chasing.hail("#1025");
    const auto picking = fly(chasing, 100);
    CHECK(pressed(picking, 't'));
    CHECK(std::none_of(picking.begin(), picking.end(), [](const auto &a) { return a.key == 0; }));
    h.cpu.write32(me + 0x28, 1025);
    const auto following = fly(chasing, 100);
    CHECK(pressed(following, key::kKpMultiply) && !pressed(following, '`'));

    // One smaller than a body is followed too, standing still: Dilithium
    // Dance's cargo, the view left turned by the box before.
    Fixture c;
    const uint32_t box = c.cpu.read32(kWorld + 0x30 + 4 * 1025);
    writeFloat(c.cpu, box + 0x34, 3000.0f);
    writeFloat(c.cpu, c.cpu.read32(box + 0xac8) + 0x754 + 0x18, 0.0f);
    const uint32_t mine = c.cpu.read32(kWorld + 0x30 + 4 * 1024);
    c.cpu.write32(mine + 0x28, 1025);
    sfc::Pilot cargo(c.cpu);
    cargo.hail("#1025");
    const auto toBox = fly(cargo, 100);
    CHECK(pressed(toBox, key::kKpMultiply) && !pressed(toBox, '`'));

    // Told to hail from nearer, for all hails or this one, it doesn't hail
    // from range 30, within kHailReach.
    for (const bool own : {false, true})
        for (const float from : {0.0f, 10.0f}) {
            Fixture k;
            const uint32_t body = k.cpu.read32(kWorld + 0x30 + 4 * 1025);
            writeFloat(k.cpu, body + 0x34, 300.0f);
            writeFloat(k.cpu, body + 0x38, 0.0f);
            writeFloat(k.cpu, k.cpu.read32(body + 0xac8) + 0x754 + 0x18, 0.0f);
            k.cpu.write32(k.cpu.read32(kWorld + 0x30 + 4 * 1024) + 0x28, 1025);
            sfc::Pilot near(k.cpu);
            near.hail("#1025", 0, own ? from : 0.0f);
            if (from > 0 && !own)
                near.hailFrom(from);
            const auto given = fly(near, 400);
            const bool clicked = std::any_of(given.begin(), given.end(),
                                             [](const auto &a) { return a.key == 0 && a.x == 183 && a.y == 114; });
            CHECK(clicked == (from == 0));
        }

    // Given two, it hails the second once done with the first: the target
    // let go to fly by clicks, or, while the helm follows the first, the
    // second picked with T to be followed in turn.
    for (const bool followed : {false, true}) {
        Fixture n;
        const uint32_t first = n.cpu.read32(kWorld + 0x30 + 4 * 1025);
        const uint32_t second = n.cpu.read32(kWorld + 0x30 + 4 * 1026);
        writeFloat(n.cpu, second + 0x2c, 70.0f);
        writeFloat(n.cpu, second + 0x34, 3000.0f);
        writeFloat(n.cpu, n.cpu.read32(second + 0xac8) + 0x754 + 0x18, 0.0f);
        const uint32_t player = n.cpu.read32(kWorld + 0x30 + 4 * 1024);
        n.cpu.write32(player + 0x28, 1025);
        sfc::Pilot turn(n.cpu);
        turn.hail("#1025");
        turn.hail("#1026");
        if (followed) {
            const uint32_t x = n.cpu.read32(first + 0x34);
            writeFloat(n.cpu, first + 0x34, 3000.0f);
            CHECK(pressed(fly(turn, 100), key::kKpMultiply));
            n.cpu.write32(first + 0x34, x);
        }
        const auto given = fly(turn, 400);
        const auto hailed = std::find_if(given.begin(), given.end(),
                                         [](const auto &a) { return a.key == 0 && a.x == 85 && a.y == 212; });
        CHECK(hailed != given.end());
        const auto after = [&](uint32_t key) {
            return hailed != given.end() &&
                   std::any_of(hailed + 1, given.end(), [&](const auto &a) { return a.key == key; });
        };
        CHECK(after('\\') == !followed);
        CHECK(after('t') == followed);
    }

    // A hail given a frame waits for it.
    Fixture w;
    w.cpu.write32(w.cpu.read32(kWorld + 0x30 + 4 * 1024) + 0x28, 1025);
    sfc::Pilot waiting(w.cpu);
    waiting.hail("#1025", 500);
    const auto comms = [](const auto &a) { return a.key == 0 && a.x == 183 && a.y == 114; };
    const auto before = fly(waiting, 400);
    CHECK(std::none_of(before.begin(), before.end(), comms));
    const auto from = fly(waiting, 400, 500);
    CHECK(std::any_of(from.begin(), from.end(), comms));
}

// The ship to approach waits while a ship to attack is left whole: picked
// with T near, not flown to.
void testAttackFirst() {
    Fixture f;
    const uint32_t neutral = f.cpu.read32(kWorld + 0x30 + 4 * 1025);
    for (uint32_t i = 0; i < 7; ++i)
        f.cpu.write8(neutral + 0x13c + i, uint8_t("DefSat"[i]));
    writeFloat(f.cpu, neutral + 0x34, 4.0f);
    const uint32_t planet = f.cpu.read32(kWorld + 0x30 + 4 * 1026);
    for (uint32_t i = 0; i < 8; ++i)
        f.cpu.write8(planet + 0x13c + i, uint8_t("Organia"[i]));
    writeFloat(f.cpu, planet + 0x34, -300.0f);
    f.cpu.write32(f.cpu.read32(kWorld + 0x30 + 4 * 1024) + 0x28, 0xffffffff);
    sfc::Pilot pilot(f.cpu);
    pilot.attack("DefSat");
    pilot.approach("Organia");
    const auto got = fly(pilot, 200);
    CHECK(pressed(got, 't'));
    CHECK(std::none_of(got.begin(), got.end(), [](const auto &a) { return a.key == 0; }));
}

// The ship to capture waits while a ship to attack is left whole: no
// tractor beam engaged beside it.
void testAttackBeforeCapture() {
    Fixture f;
    const uint32_t guard = f.cpu.read32(kWorld + 0x30 + 4 * 1025);
    for (uint32_t i = 0; i < 7; ++i)
        f.cpu.write8(guard + 0x13c + i, uint8_t("Rapier"[i]));
    const uint32_t prize = f.cpu.read32(kWorld + 0x30 + 4 * 1026);
    for (uint32_t i = 0; i < 9; ++i)
        f.cpu.write8(prize + 0x13c + i, uint8_t("FSPh-126"[i]));
    writeFloat(f.cpu, prize + 0x34, 20.0f);
    writeFloat(f.cpu, prize + 0x38, -10.0f);
    const auto engaged = [](const std::vector<sfc::Pilot::Action> &actions) {
        return std::any_of(actions.begin(), actions.end(), [](const auto &a) { return a.key == 'j'; });
    };
    sfc::Pilot guarded(f.cpu);
    guarded.attack("Rapier");
    guarded.capture("FSPh-126");
    CHECK(!engaged(fly(guarded, 200)));
    f.cpu.write32(kWorld + 0x30 + 4 * 1025, 0);
    sfc::Pilot free(f.cpu);
    free.attack("Rapier");
    free.capture("FSPh-126");
    CHECK(engaged(fly(free, 200)));
}

// A ship to board waits until each ship to attack has come and gone:
// Massacre's station, until the transport it launches is stopped.
void testAttackBeforeBoard() {
    Fixture f;
    const uint32_t prize = f.cpu.read32(kWorld + 0x30 + 4 * 1026);
    for (uint32_t i = 0; i < 9; ++i)
        f.cpu.write8(prize + 0x13c + i, uint8_t("ISC Tr #1"[i]));
    writeFloat(f.cpu, prize + 0x34, 20.0f);
    writeFloat(f.cpu, prize + 0x38, -10.0f);
    const auto sent = [](const std::vector<sfc::Pilot::Action> &actions) {
        return std::any_of(actions.begin(), actions.end(),
                           [](const auto &a) { return a.key == 0 && a.x == 88 && a.y == 217; });
    };
    // Not yet come: not boarded.
    sfc::Pilot early(f.cpu);
    early.attack("Rapier");
    early.board("ISC Tr #1");
    CHECK(!sent(fly(early, 200)));
    // Come, then gone: boarded.
    const uint32_t guard = f.cpu.read32(kWorld + 0x30 + 4 * 1025);
    for (uint32_t i = 0; i < 7; ++i)
        f.cpu.write8(guard + 0x13c + i, uint8_t("Rapier"[i]));
    sfc::Pilot later(f.cpu);
    later.attack("Rapier");
    later.board("ISC Tr #1");
    CHECK(!sent(fly(later, 200)));
    f.cpu.write32(kWorld + 0x30 + 4 * 1025, 0);
    CHECK(sent(fly(later, 200)));
}

// A ship to attack after the boardings waits till every ship to board is
// taken: Massacre's transport, once its station is boarded.
void testAttackAfterBoard() {
    Fixture f;
    const uint32_t neutral = f.cpu.read32(kWorld + 0x30 + 4 * 1025);
    for (uint32_t i = 0; i < 7; ++i)
        f.cpu.write8(neutral + 0x13c + i, uint8_t("DefSat"[i]));
    writeFloat(f.cpu, neutral + 0x34, 4.0f);
    writeFloat(f.cpu, neutral + 0x38, 0.0f);
    const uint32_t prize = f.cpu.read32(kWorld + 0x30 + 4 * 1026);
    for (uint32_t i = 0; i < 9; ++i)
        f.cpu.write8(prize + 0x13c + i, uint8_t("ISC Tr #1"[i]));
    writeFloat(f.cpu, prize + 0x34, 20.0f);
    writeFloat(f.cpu, prize + 0x38, -10.0f);
    f.cpu.write32(f.cpu.read32(kWorld + 0x30 + 4 * 1024) + 0x28, 1025);
    sfc::Pilot pilot(f.cpu);
    pilot.attackAfter("DefSat");
    pilot.board("ISC Tr #1");
    // DefSat targeted and within reach, but the boarding comes first.
    CHECK(!pressed(fly(pilot, 200), 'z'));
    // The prize gone, DefSat is fought.
    f.cpu.write32(kWorld + 0x30 + 4 * 1026, 0);
    fly(pilot, 10);
    CHECK(pressed(fly(pilot, 200), 'z'));
}

// A body to orbit is picked with T and orbited (the keypad's .), and the
// enemy fought from there; once that enemy dies the body is fired on at
// any charge, as Orion Moon's base is open just after.
void testOrbit() {
    Fixture f;
    const uint32_t moon = f.cpu.read32(kWorld + 0x30 + 4 * 1025);
    for (uint32_t i = 0; i < 5; ++i)
        f.cpu.write8(moon + 0x13c + i, uint8_t("Moon"[i]));
    writeFloat(f.cpu, moon + 0x2c, 80.0f);
    const uint32_t me = f.cpu.read32(kWorld + 0x30 + 4 * 1024);
    sfc::Pilot pilot(f.cpu);
    pilot.orbit("Moon");
    const auto picking = fly(pilot, 200);
    CHECK(pressed(picking, 't') && !pressed(picking, key::kKpPeriod));
    f.cpu.write32(me + 0x28, 1025);
    CHECK(pressed(fly(pilot, 200, 201), key::kKpPeriod));
    f.cpu.write32(me + 0x28, 1026);
    CHECK(pressed(fly(pilot, 200, 401), 'z'));
    // Its phasers at an eighth, the enemy gone: the body is picked and fired on.
    const uint32_t systems = f.cpu.read32(me + 0xac8);
    writeFloat(f.cpu, systems + 0x6fc, 0.5f);
    f.cpu.write32(kWorld + 0x30 + 4 * 1026, 0);
    CHECK(pressed(fly(pilot, 100, 601), 't'));
    f.cpu.write32(me + 0x28, 1025);
    CHECK(pressed(fly(pilot, 100, 701), 'z'));
}

// With the way dead astern, the turn keeps the side it began though the
// bearing changes side as the ship yaws.
void testTurnAstern() {
    Fixture f;
    const uint32_t planet = f.cpu.read32(kWorld + 0x30 + 4 * 1026);
    for (uint32_t i = 0; i < 8; ++i)
        f.cpu.write8(planet + 0x13c + i, uint8_t("Organia"[i]));
    writeFloat(f.cpu, planet + 0x34, -300.0f);
    writeFloat(f.cpu, planet + 0x38, 5.0f);
    f.cpu.write32(f.cpu.read32(kWorld + 0x30 + 4 * 1024) + 0x28, 0xffffffff);
    const auto side = [](const std::vector<sfc::Pilot::Action> &actions) {
        int right = 0;
        int left = 0;
        for (const auto &a : actions)
            if (a.key == 0) {
                right += a.x > 500;
                left += a.x < 500;
            }
        return std::make_pair(right, left);
    };
    sfc::Pilot pilot(f.cpu);
    pilot.approach("Organia");
    const auto first = side(fly(pilot, 40));
    CHECK((first.first > 0) != (first.second > 0));
    writeFloat(f.cpu, planet + 0x38, -5.0f);
    const auto then = side(fly(pilot, 200));
    CHECK(then.first + then.second > 0);
    CHECK(first.first ? then.second == 0 : then.first == 0);
}

// A tow is turned toward the map's nearest side by ROTATE: with the map's
// corners at (1500, -1400) and (-1400, 1500), the south, to the right of
// a ship facing east; none before the beam has held a while.
void testTow() {
    Fixture f;
    const uint32_t prize = f.cpu.read32(kWorld + 0x30 + 4 * 1026);
    for (uint32_t i = 0; i < 9; ++i)
        f.cpu.write8(prize + 0x13c + i, uint8_t("FSPh-126"[i]));
    writeFloat(f.cpu, prize + 0x34, 20.0f);
    writeFloat(f.cpu, prize + 0x38, -10.0f);
    const float corners[2][2] = {{1500.0f, -1400.0f}, {-1400.0f, 1500.0f}};
    for (uint32_t i = 0; i < 2; ++i) {
        const uint32_t edge = f.allocate(0x100);
        f.cpu.write32(edge, 0x71b664);
        writeFloat(f.cpu, edge + 0x34, corners[i][0]);
        writeFloat(f.cpu, edge + 0x38, corners[i][1]);
        f.cpu.write32(kWorld + 0x30 + 4 * i, edge);
    }
    const auto turns = [](const std::vector<sfc::Pilot::Action> &actions, int x) {
        int n = 0;
        for (const auto &a : actions)
            n += a.key == 0 && a.x == x && a.y == 447;
        return n;
    };
    sfc::Pilot early(f.cpu);
    early.capture("FSPh-126");
    CHECK(turns(fly(early, 200), 181) == 0);
    sfc::Pilot late(f.cpu);
    late.capture("FSPh-126");
    const auto got = fly(late, 800);
    CHECK(turns(got, 181) == 1 && turns(got, 132) == 0);
}

// Red alert is pressed again when the phasers don't charge after it, as
// when the mission began at red alert; not when they're full.
void testRedAlertAgain() {
    const auto alerts = [](float charge) {
        Fixture f;
        const uint32_t me = f.cpu.read32(kWorld + 0x30 + 4 * 1024);
        writeFloat(f.cpu, f.cpu.read32(me + 0xac8) + 0x6fc, charge);
        sfc::Pilot pilot(f.cpu);
        int count = 0;
        for (const auto &a : fly(pilot, 200))
            count += a.key == 'r';
        return count;
    };
    CHECK(alerts(0.0f) == 2);
    CHECK(alerts(4.0f) == 1);
    // Begun full, then low and not charging: pressed again at a later look.
    Fixture f;
    const uint32_t me = f.cpu.read32(kWorld + 0x30 + 4 * 1024);
    const uint32_t charge = f.cpu.read32(me + 0xac8) + 0x6fc;
    writeFloat(f.cpu, charge, 4.0f);
    sfc::Pilot pilot(f.cpu);
    int count = 0;
    for (const auto &a : fly(pilot, 300))
        count += a.key == 'r';
    writeFloat(f.cpu, charge, 1.0f);
    for (uint64_t frame = 301; frame <= 1200; ++frame)
        if (const auto a = pilot.step(frame))
            count += a->key == 'r';
    CHECK(count == 2);
}

// Nothing to fly: no player's object, no input.
void testNoBattle() {
    x86::Cpu cpu(32u << 20);
    sfc::Pilot pilot(cpu);
    CHECK(!sfc::Battle(cpu).running());
    CHECK(!pilot.step(1));
}

} // namespace

static const reluva::test::Suite
    kSuite("sfc.unit.battle",
           {
               {"objects", [](const std::filesystem::path &) { testObjects(); }},
               {"pilot", [](const std::filesystem::path &) { testPilot(); }},
               {"weaker shield", [](const std::filesystem::path &) { testWeakerShield(); }},
               {"reach", [](const std::filesystem::path &) { testReach(); }},
               {"photon armed", [](const std::filesystem::path &) { testPhotonArmed(); }},
               {"hellbore held", [](const std::filesystem::path &) { testHellboreHeld(); }},
               {"hellbore arming", [](const std::filesystem::path &) { testHellboreArming(); }},
               {"disruptors", [](const std::filesystem::path &) { testDisruptors(); }},
               {"astern", [](const std::filesystem::path &) { testAstern(); }},
               {"stand off", [](const std::filesystem::path &) { testStandOff(); }},
               {"speed cap", [](const std::filesystem::path &) { testSpeedCap(); }},
               {"fire while towing", [](const std::filesystem::path &) { testTowFire(); }},
               {"esg", [](const std::filesystem::path &) { testEsg(); }},
               {"two esgs", [](const std::filesystem::path &) { testTwoEsgs(); }},
               {"map helm", [](const std::filesystem::path &) { testMapHelm(); }},
               {"clear course", [](const std::filesystem::path &) { testClearCourse(); }},
               {"capture", [](const std::filesystem::path &) { testCapture(); }},
               {"tow", [](const std::filesystem::path &) { testTow(); }},
               {"board", [](const std::filesystem::path &) { testBoard(); }},
               {"board later", [](const std::filesystem::path &) { testBoardLater(); }},
               {"bombard", [](const std::filesystem::path &) { testBombard(); }},
               {"attack", [](const std::filesystem::path &) { testAttack(); }},
               {"hail", [](const std::filesystem::path &) { testHail(); }},
               {"attack first", [](const std::filesystem::path &) { testAttackFirst(); }},
               {"attack before capture", [](const std::filesystem::path &) { testAttackBeforeCapture(); }},
               {"attack before board", [](const std::filesystem::path &) { testAttackBeforeBoard(); }},
               {"attack after board", [](const std::filesystem::path &) { testAttackAfterBoard(); }},
               {"orbit", [](const std::filesystem::path &) { testOrbit(); }},
               {"turn astern", [](const std::filesystem::path &) { testTurnAstern(); }},
               {"red alert again", [](const std::filesystem::path &) { testRedAlertAgain(); }},
               {"no battle", [](const std::filesystem::path &) { testNoBattle(); }},
           });
