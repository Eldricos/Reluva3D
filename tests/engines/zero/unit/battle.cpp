// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero's unit tests: soldiers, weapons and battles, on data made here.

#include "engines/zero/battle/battle.h"
#include "engines/zero/battle/soldier_camera.h"
#include "engines/zero/battle/vectors.h"

#include "tests/engines/zero/unit/chunks.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <string>
#include <utility>

using namespace reluva;
using namespace reluva::zero;
using namespace reluva::zero::testing;

namespace {

void near(float a, float b, float by = 0.01f) {
    CHECK(std::abs(a - b) <= by);
}

// A floor 200 metres wide, and a wall across it at z = 20.
CollisionWorld makeWorld() {
    CollisionWorld world;
    world.addFace({{-100, 0, -100}, {-100, 0, 100}, {100, 0, 100}, {100, 0, -100}}, Stops::kAll, -1);
    world.addFace({{-100, 0, 20}, {-100, 10, 20}, {100, 10, 20}, {100, 0, 20}}, Stops::kAll, 1);
    world.finish();
    return world;
}

void run(Soldier &soldier, const CollisionWorld &world, float seconds, const Controls &controls = {}) {
    constexpr float kStep = 1.0f / 30;
    for (float t = 0; t < seconds - kStep / 2; t += kStep)
        soldier.update(kStep, controls, world);
}

void testSoldier() {
    const CollisionWorld world = makeWorld();
    SoldierClass type;
    Soldier soldier(type, {0, 0, 0}, 0);
    run(soldier, world, 1);
    CHECK(soldier.onGround());
    near(soldier.place()[1], 0, 0.05f);
    Controls controls;
    controls.forward = 1;
    run(soldier, world, 1, controls);
    CHECK(soldier.place()[2] > 7); // at up to 9 metres a second
    near(soldier.place()[0], 0);
    run(soldier, world, 3, controls);
    near(soldier.place()[2], 20 - 0.57f, 0.05f); // and no further than the wall

    // Up, and down again.
    controls = {};
    controls.jump = true;
    run(soldier, world, 0.1f, controls);
    CHECK(soldier.state() == SoldierState::kJump);
    run(soldier, world, 0.3f);
    CHECK(soldier.place()[1] > 1);
    run(soldier, world, 1);
    CHECK(soldier.state() == SoldierState::kStand);

    // A tap crouches, holding it goes flat, and a jump gets up.
    controls = {};
    controls.posture = true;
    run(soldier, world, 0.1f, controls);
    run(soldier, world, 0.1f);
    CHECK(soldier.posture() == Posture::kCrouch);
    run(soldier, world, 0.5f, controls);
    CHECK(soldier.posture() == Posture::kProne);
    run(soldier, world, 0.6f);
    controls = {};
    controls.jump = true;
    run(soldier, world, 0.1f, controls);
    CHECK(soldier.posture() == Posture::kStand);

    CHECK(!soldier.hurt(40));
    near(soldier.health(), 60);
    soldier.heal(10);
    near(soldier.health(), 70);
    CHECK(soldier.hurt(70));
    CHECK(!soldier.alive());
}

void testFall() {
    const CollisionWorld world = makeWorld();
    SoldierClass type;
    Soldier low(type, {0, 2, 0}, 0);
    run(low, world, 2);
    near(low.health(), 100); // slower than 10 metres a second
    Soldier high(type, {0, 6, 0}, 0);
    run(high, world, 2);
    CHECK(high.health() < 100 && high.alive());
    Soldier higher(type, {0, 40, 0}, 0);
    run(higher, world, 4);
    CHECK(!higher.alive());
}

void testJet() {
    const CollisionWorld world = makeWorld();
    SoldierClass type;
    type.jet = SoldierClass::Jet::kHover;
    type.jetJump = 5;
    type.jetCost = 0.5f;
    Soldier soldier(type, {0, 0, 0}, 0);
    run(soldier, world, 1);
    Controls jump;
    jump.jump = true;
    run(soldier, world, 0.1f, jump);
    run(soldier, world, 0.2f);
    run(soldier, world, 0.1f, jump);
    CHECK(soldier.state() == SoldierState::kJet);
    run(soldier, world, 1);
    CHECK(soldier.state() == SoldierState::kJet && soldier.place()[1] > 1);
    run(soldier, world, 1.5f);
    CHECK(soldier.state() != SoldierState::kJet); // the fuel is gone
    near(soldier.jetFuel(), 0);
}

int shotsOf(Weapon &weapon, float seconds, const Weapon::Hold &hold) {
    constexpr float kStep = 1.0f / 30;
    int out = 0;
    for (float t = 0; t < seconds - kStep / 2; t += kStep)
        out += int(weapon.update(kStep, hold).size());
    return out;
}

void testWeapon() {
    WeaponClass type;
    type.kind = WeaponKind::kCannon;
    type.rounds = 5;
    type.single = false;
    type.shotDelay = 0.1f;
    type.reloadTime = 1;
    Weapon weapon(type, 1);
    Weapon::Hold hold;
    hold.pressed = true;
    CHECK(shotsOf(weapon, 1, hold) == 5);
    CHECK(weapon.state() == WeaponState::kReload);
    CHECK(shotsOf(weapon, 10, hold) == 5); // the second clip, and there are no more
    CHECK(weapon.isEmpty());
    CHECK(weapon.addClips(1));

    // What overheats stops until it's cool.
    type.rounds = 0;
    type.heatPerShot = 0.25f;
    type.heatRecovery = 0.5f;
    type.heatThreshold = 0.5f;
    Weapon hot(type, 0);
    CHECK(shotsOf(hot, 0.7f, hold) <= 7);
    CHECK(shotsOf(hot, 0.3f, hold) <= 3);
    CHECK(hot.state() == WeaponState::kOverheat);
    hold.pressed = false;
    shotsOf(hot, 2, hold);
    CHECK(hot.state() == WeaponState::kIdle);

    // Held longer it's stronger, and shoots as it's let go.
    WeaponClass charged = type;
    charged.heatPerShot = 0;
    charged.pressedTime = 1;
    WeaponClass full = charged;
    full.shots = 3;
    charged.charges.push_back({0.9f, full});
    Weapon bow(charged, 0);
    hold.pressed = true;
    CHECK(shotsOf(bow, 1.5f, hold) == 0);
    near(bow.strength(), 1);
    hold.pressed = false;
    CHECK(shotsOf(bow, 0.2f, hold) == 3);
}

// Two sides' soldiers, and something of each kind to fight with.
void writeLevel(const std::filesystem::path &path) {
    const Data classes = join({
        classOf(tag("entc"), "soldier", "red",
                {{"MaxHealth", "100"},
                 {"WeaponName1", "gun"},
                 {"WeaponAmmo1", "2"},
                 {"WeaponName2", "bomb"},
                 {"WeaponAmmo2", "3"},
                 {"WeaponChannel2", "1"},
                 {"WeaponName3", "mines"},
                 {"WeaponAmmo3", "3"},
                 {"WeaponChannel3", "1"}}),
        classOf(tag("entc"), "walkerdroid", "roller",
                {{"HealthType", "droid"}, {"MaxHealth", "100"}, {"WeaponSection", "1"}, {"WeaponName1", "bubble"}}),
        classOf(tag("wpnc"), "cannon", "gun", {{"OrdnanceName", "ray"}, {"RoundsPerClip", "10"}, {"ShotDelay", "0.2"}}),
        classOf(tag("ordc"), "bolt", "ray",
                {{"Velocity", "100"}, {"LifeSpan", "1"}, {"MaxDamage", "30"}, {"DroidScale", "2"}}),
        classOf(tag("wpnc"), "grenade", "bomb", {{"OrdnanceName", "ball"}, {"RoundsPerClip", "1"}}),
        classOf(tag("ordc"), "sticky", "ball",
                {{"Velocity", "15"},
                 {"LifeSpan", "1"},
                 {"Gravity", "1"},
                 {"Rebound", "0.2"},
                 {"Friction", "2"},
                 {"ExplosionExpire", "bang"}}),
        classOf(tag("expc"), "explosion", "bang",
                {{"Damage", "80"},
                 {"DamageRadiusInner", "4"},
                 {"DamageRadiusOuter", "6"},
                 {"Push", "10"},
                 {"PushRadius", "6"}}),
        classOf(tag("wpnc"), "dispenser", "mines", {{"OrdnanceName", "mine"}, {"RoundsPerClip", "1"}}),
        classOf(tag("entc"), "mine", "mine", {{"TriggerRadius", "1"}, {"ExplosionTrigger", "bang"}, {"Gravity", "1"}}),
        classOf(tag("wpnc"), "shield", "bubble", {{"MaxShield", "50"}, {"ShieldOffset", "0 1 0"}}),
    });
    std::filesystem::create_directories(path.parent_path());
    const Data all = chunk(tag("ucfb"), classes);
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char *>(all.data()), std::streamsize(all.size()));
}

int countOf(const std::vector<BattleEvent> &events, BattleEvent::Kind kind) {
    return int(std::count_if(events.begin(), events.end(), [kind](const auto &event) { return event.kind == kind; }));
}

// Everyone keeps to their controls, but for the moves in them.
std::vector<BattleEvent> run(Battle &battle, float seconds) {
    constexpr float kStep = 1.0f / 30;
    std::vector<BattleEvent> out;
    for (float t = 0; t < seconds - kStep / 2; t += kStep) {
        battle.update(kStep);
        const std::vector<BattleEvent> events = battle.takeEvents();
        out.insert(out.end(), events.begin(), events.end());
    }
    return out;
}

void testBattle(const std::filesystem::path &dir) {
    using Kind = BattleEvent::Kind;
    writeLevel(dir / "one.lvl");
    Catalog catalog;
    CHECK(!catalog.open(dir));
    ClassBook book(catalog);
    const CollisionWorld world = makeWorld();
    {
        Battle battle(book, world, 1);
        CHECK(battle.spawn("nobody", 0, 1, {}, 0) == -1);
        const int me = battle.spawn("red", 0, 1, {0, 0, 0}, 0);
        const int you = battle.spawn("red", 0, 2, {0, 0, 10}, 0);
        battle.fighter(me)->controls.fire = true;
        const std::vector<BattleEvent> events = run(battle, 1);
        CHECK(countOf(events, Kind::kImpact) == 1); // a shot each time it's pulled
        near(battle.fighter(you)->body.health(), 70);
        CHECK(battle.shots().empty());
    }
    {
        // A grenade lands beside them, and throws them.
        Battle battle(book, world, 1);
        const int me = battle.spawn("red", 0, 1, {0, 0, 0}, 0);
        const int you = battle.spawn("red", 0, 2, {0, 0, 10}, 0);
        battle.fighter(me)->controls.fireOther = true;
        const std::vector<BattleEvent> events = run(battle, 1.2f);
        CHECK(countOf(events, Kind::kExplosion) == 1);
        CHECK(battle.fighter(you)->body.health() < 70);
        CHECK(battle.fighter(you)->body.state() == SoldierState::kThrown);
        near(battle.fighter(me)->body.health(), 100);
    }
    {
        // A mine waits for the other side.
        Battle battle(book, world, 1);
        const int me = battle.spawn("red", 0, 1, {0, 0, 0}, 0);
        const int you = battle.spawn("red", 0, 2, {0, 0, 10}, 3.14159f);
        battle.fighter(me)->controls.changeOther = 1;
        battle.fighter(me)->controls.fireOther = true;
        run(battle, 1);
        battle.fighter(me)->controls = {};
        CHECK(battle.shots().size() == size_t(1) && battle.shots()[0].resting);
        battle.fighter(you)->controls.forward = 1;
        const std::vector<BattleEvent> events = run(battle, 2);
        CHECK(countOf(events, Kind::kExplosion) == 1);
        CHECK(!battle.fighter(you)->body.alive() || battle.fighter(you)->body.health() < 50);
    }
    {
        // A shield takes it first, then the droid, which this gun hurts twice as much.
        Battle battle(book, world, 1);
        const int me = battle.spawn("red", 0, 1, {0, 0, 0}, 0);
        const int you = battle.spawn("roller", 0, 2, {0, 0, 10}, 0);
        battle.fighter(you)->controls.fireOther = true;
        run(battle, 0.1f);
        CHECK(battle.fighter(you)->shield()->shieldOn());
        battle.fighter(me)->controls.fire = true;
        run(battle, 1);
        near(battle.fighter(you)->shield()->shield(), 20);
        near(battle.fighter(you)->body.health(), 100);
        battle.fighter(me)->controls.fire = false;
        run(battle, 0.1f);
        battle.fighter(me)->controls.fire = true;
        run(battle, 1);
        CHECK(!battle.fighter(you)->shield()->shieldOn());
        near(battle.fighter(you)->body.health(), 80);
    }
}

void testClasses() {
    ObjectClass type;
    type.name = "bow";
    type.base = "cannon";
    for (const auto &[property, value] : Settings{{"MaxPressedTime", "1.5"},
                                                  {"SalvoCount", "1"},
                                                  {"YawSpread", "90"},
                                                  {"NextCharge", "0.5"},
                                                  {"SalvoCount", "2"},
                                                  {"NextCharge", "1"},
                                                  {"OrdnanceName", "big"}})
        type.properties.emplace_back(hashName(property), value);
    const WeaponClass bow = readWeaponClass(type);
    CHECK(bow.kind == WeaponKind::kCannon);
    CHECK(bow.at(0.2f).salvos == 1 && bow.at(0.6f).salvos == 2);
    CHECK(bow.at(1).salvos == 2 && bow.at(1).ordnance == "big");
    near(bow.yawSpread, 1.5708f);

    type.properties = {{hashName("HealthScale"), "2"},
                       {hashName("ArmorScale"), "0.5"},
                       {hashName("Damage"), "10"},
                       {hashName("MaxDamage"), "20"}};
    const OrdnanceClass shot = readOrdnanceClass(type);
    near(shot.scales[0], 2);
    near(shot.scales[2], 2);
    near(shot.scales[3], 0.5f);
    near(shot.damage, 20);

    near(falloff(1, 2, 4), 1);
    near(falloff(3, 2, 4), 0.5f);
    near(falloff(4, 2, 4), 0);
}

void testCamera() {
    const CollisionWorld world = makeWorld();
    SoldierClass type;
    type.firstPersonFov = 1.2f;
    type.thirdPersonFov = 1;
    CameraView &view = type.views[size_t(Posture::kStand)][0];
    view.centre = {0, 1.8f, 0};
    view.offset = {0, 0, 3.5f};
    view.tilt = 0;
    const auto settle = [&](const gfx::Vec3 &place, float yaw, bool firstPerson) {
        const Fighter fighter{0, 0, false, Soldier(type, place, yaw), {}, {-1, -1}, {}, {}};
        SoldierCamera camera;
        camera.update(0.1f, fighter, world, firstPerson);
        return camera;
    };
    // Behind them, by most of the way.
    const SoldierCamera behind = settle({0, 0, 0}, 0, false);
    near(behind.eye()[2], -3.5f * 0.95f, 0.05f);
    near(behind.eye()[1], 1.8f, 0.1f);
    near(behind.fov(), 1);
    // Their back to the wall, it's on their side of that.
    CHECK(settle({0, 0, 18}, 3.14159f, false).eye()[2] < 20);
    const SoldierCamera own = settle({0, 0, 0}, 0, true);
    near(own.eye()[1], Soldier(type, {0, 0, 0}, 0).eye()[1]);
    near(own.fov(), 1.2f);
}

// At any rate the frame cap offers, soldiers and weapons do the same.
void testRates() {
    const CollisionWorld world = makeWorld();
    const SoldierClass type;
    WeaponClass gun;
    gun.kind = WeaponKind::kCannon;
    gun.rounds = 1000;
    gun.single = false;
    gun.shotDelay = 0.13f;
    struct Did {
        float walked = 0;
        float high = 0;
        float turned = 0;
        float flown = 0;
        int shots = 0;
    };
    const auto at = [&](int rate) {
        const float step = 1.0f / float(rate);
        Did out;
        Soldier walker(type, {0, 0, -90}, 0);
        Soldier jumper(type, {0, 0, -90}, 0);
        Weapon weapon(gun, 0);
        for (int i = 0; i < rate * 5; ++i) {
            const float t = float(i) * step;
            Controls controls;
            controls.forward = 1;
            controls.jump = t >= 2 && t < 2.1f;
            jumper.update(step, controls, world);
            out.high = std::max(out.high, jumper.place()[1]);
            controls.jump = false;
            controls.turn = step;
            walker.update(step, controls, world);
            out.shots += int(weapon.update(step, {.pressed = true}).size());
        }
        out.walked = walker.place()[2];
        out.turned = walker.place()[0];
        out.flown = jumper.place()[2];
        return out;
    };
    const Did usual = at(60);
    for (const int rate : {30, 45, 75, 100, 120, 144, 240}) {
        const Did did = at(rate);
        near(did.walked, usual.walked, 0.3f);
        near(did.turned, usual.turned, 0.3f);
        near(did.high, usual.high, 0.1f);
        near(did.flown, usual.flown, 0.5f);
        CHECK(std::abs(did.shots - usual.shots) <= 1);
    }
}

const test::Suite kSuite("zero.unit.battle", {
                                                 {"soldier", [](const auto &) { testSoldier(); }},
                                                 {"fall", [](const auto &) { testFall(); }},
                                                 {"jet", [](const auto &) { testJet(); }},
                                                 {"weapon", [](const auto &) { testWeapon(); }},
                                                 {"rates", [](const auto &) { testRates(); }},
                                                 {"classes", [](const auto &) { testClasses(); }},
                                                 {"camera", [](const auto &) { testCamera(); }},
                                                 {"battle", testBattle},
                                             });

} // namespace
