// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero's unit tests: vehicles, fixed guns, and what else a map puts in a battle.

#include "engines/zero/battle/fixtures.h"
#include "engines/zero/battle/vectors.h"

#include "tests/engines/zero/unit/chunks.h"
#include "tests/support/test.h"

#include <cmath>
#include <fstream>
#include <memory>
#include <string>
#include <utility>

using namespace reluva;
using namespace reluva::zero;
using namespace reluva::zero::testing;

namespace {

constexpr float kStep = 1.0f / 30;
constexpr std::array<float, kHealthTypes> kPlain{1, 1, 1, 1, 1};

gfx::Mat4 at(float x, float y, float z) {
    return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x, y, z, 1};
}

// Balls of 2 metres for a model, a metre up, by name and how far to the left.
Data ballsFor(const std::string &model, const std::vector<std::pair<std::string, float>> &balls = {{"p_body", 0.0f}}) {
    Data all = chunk(tag("INFO"), text(model));
    for (const auto &[name, x] : balls)
        all = join({all, chunk(tag("NAME"), text(name)), chunk(tag("PRNT"), text("root")),
                    chunk(tag("XFRM"), floats({1, 0, 0, 0, 1, 0, 0, 0, 1, x, 1, 0})),
                    chunk(tag("DATA"), join({u32s({0}), floats({2, 2, 2})}))});
    return chunk(tag("prim"), all);
}

struct Level {
    explicit Level(const std::filesystem::path &dir) {
        const Settings gun = {{"WeaponName", "gun"}, {"WeaponAmmo", "2"}};
        Settings tank = {{"GeometryName", "tank"}, {"MaxHealth", "500"},      {"ForwardSpeed", "10"},
                         {"SetAltitude", "0.5"},   {"PitchLimits", "-20 20"}, {"YawLimits", "0 0"},
                         {"ExplosionName", "bang"}};
        tank.insert(tank.end(), gun.begin(), gun.end());
        const Data all = chunk(
            tag("ucfb"),
            join({classOf(tag("entc"), "soldier", "man", {{"MaxHealth", "100"}}), ballsFor("tank"),
                  classOf(tag("entc"), "hover", "tank", tank),
                  classOf(tag("entc"), "hover", "bike",
                          {{"GeometryName", "tank"},
                           {"MaxHealth", "100"},
                           {"VelocitySpring", "20"},
                           {"VelocityDamp", "4"},
                           {"OmegaXSpring", "3"},
                           {"OmegaXDamp", "2.5"},
                           {"OmegaZSpring", "5"},
                           {"OmegaZDamp", "2"},
                           {"LevelSpring", "10"},
                           {"AddSpringBody", "0 0.7 1.5 1.4"},
                           {"BodyOmegaXSpringFactor", "-2"},
                           {"AddSpringBody", "-0.5 0.7 -1 1.4"},
                           {"AddSpringBody", "0.5 0.7 -1 1.4"}}),
                  classOf(tag("entc"), "flyer", "plane",
                          {{"GeometryName", "tank"},
                           {"MaxHealth", "300"},
                           {"MinSpeed", "10"},
                           {"MidSpeed", "20"},
                           {"MaxSpeed", "30"},
                           {"TakeoffHeight", "5"},
                           {"TakeoffTime", "1"},
                           {"LandingTime", "2"},
                           {"LandingSpeed", "5"}}),
                  classOf(tag("entc"), "commandhover", "base",
                          {{"GeometryName", "tank"},
                           {"MaxHealth", "900"},
                           {"SpawnPointLocation", "8 0 0 90"},
                           {"ValueBleed", "10"},
                           {"Value_ATK_Empire", "7"}}),
                  classOf(
                      tag("entc"), "powerupstation", "medic",
                      {{"GeometryName", "tank"}, {"MaxHealth", "80"}, {"PowerupDelay", "1"}, {"SoldierHealth", "15"}}),
                  classOf(tag("entc"), "commandarmedanimatedbuilding", "keeper",
                          {{"GeometryName", "tank"},
                           {"MaxHealth", "900"},
                           {"BUILDINGSECTION", "TURRET1"},
                           {"AutoFire", "1"},
                           {"WeaponName", "dome"}}),
                  classOf(tag("entc"), "commandarmedanimatedbuilding", "feeder",
                          {{"GeometryName", "tank"},
                           {"MaxHealth", "900"},
                           {"BUILDINGSECTION", "TURRET1"},
                           {"AutoFire", "1"},
                           {"WeaponName", "feed"}}),
                  ballsFor("legs", {{"p_left", 5.0f}, {"p_right", -5.0f}}),
                  classOf(tag("entc"), "walker", "strider",
                          {{"GeometryName", "legs"},
                           {"MaxHealth", "300"},
                           {"TowCableCollision", "p_left 0.5 0 1"},
                           {"TowCableCollision", "p_right -0.5 0 1"}}),
                  classOf(tag("entc"), "hover", "tug",
                          {{"GeometryName", "tank"},
                           {"MaxHealth", "500"},
                           {"ForwardSpeed", "20"},
                           {"Acceleration", "20"},
                           {"SetAltitude", "0.5"},
                           {"PitchLimits", "-20 20"},
                           {"YawLimits", "0 0"},
                           {"WeaponName", "winch"},
                           {"WeaponAmmo", "5"}}),
                  classOf(tag("wpnc"), "towcableweapon", "winch", {{"OrdnanceName", "cable"}, {"ShotDelay", "0.2"}}),
                  classOf(
                      tag("ordc"), "towcable", "cable",
                      {{"Velocity", "250"}, {"CableLength", "40"}, {"InitialCableLength", "60"}, {"MaxDamage", "50"}}),
                  classOf(tag("wpnc"), "shield", "dome", {{"ShieldRadius", "60 30"}}),
                  classOf(tag("wpnc"), "repair", "feed", {{"LockOnRange", "50"}}),
                  classOf(tag("wpnc"), "cannon", "gun", {{"OrdnanceName", "bolt"}, {"ShotDelay", "0.2"}}),
                  classOf(tag("ordc"), "bolt", "bolt",
                          {{"Velocity", "100"}, {"LifeSpan", "2"}, {"MaxDamage", "40"}, {"Damage", "40"}}),
                  classOf(tag("expc"), "explosion", "bang", {{"Damage", "10"}, {"DamageRadius", "1"}})}));
        std::filesystem::create_directories(dir);
        std::ofstream(dir / "level.lvl", std::ios::binary)
            .write(reinterpret_cast<const char *>(all.data()), std::streamsize(all.size()));
        CHECK(!catalog.open(dir));
        book = std::make_unique<ClassBook>(catalog);
        world.addFace({{-400, 0, -400}, {-400, 0, 400}, {400, 0, 400}, {400, 0, -400}}, Stops::kAll, -1);
        world.finish();
        battle = std::make_unique<Battle>(*book, world, 1);
        battle->setRelation(1, 1, Relation::kFriend);
        battle->setRelation(2, 2, Relation::kFriend);
        battle->setRelation(1, 2, Relation::kEnemy);
        battle->setRelation(2, 1, Relation::kEnemy);
    }

    void run(float seconds) const {
        for (float t = 0; t < seconds - kStep / 2; t += kStep)
            battle->update(kStep);
    }

    Catalog catalog;
    std::unique_ptr<ClassBook> book;
    CollisionWorld world;
    std::unique_ptr<Battle> battle;
};

void testRide(const std::filesystem::path &dir) {
    const Level level(dir);
    Battle &battle = *level.battle;
    const int tank = battle.addVehicle("tank", 0, 1, at(0, 0, 0));
    CHECK(tank >= 0);
    CHECK(battle.addVehicle("man", 0, 1, at(0, 0, 0)) < 0);
    Fighter &man = *battle.fighter(battle.spawn("man", 0, 1, {3, 0, 0}, 0));
    Fighter &enemy = *battle.fighter(battle.spawn("man", 0, 2, {0, 0, 30}, 0));
    level.run(0.5f);
    CHECK(battle.vehicleBeside(man) == tank);
    CHECK(battle.vehicleBeside(enemy) < 0);
    CHECK(!battle.mayEnter(enemy, *battle.vehicle(tank)));

    man.controls.use = true;
    level.run(0.1f);
    CHECK(man.vehicle == tank && battle.vehicle(tank)->driver() == man.id);
    CHECK(man.body.state() == SoldierState::kRide);

    // Hidden inside it, and it's what the enemy sees.
    CHECK(!battle.target(man.id).has_value());
    CHECK(battle.target(tank)->team == 1);

    // Its gun hits what's ahead, and not the tank.
    const float whole = battle.vehicle(tank)->health();
    man.controls = {};
    man.controls.fire = true;
    level.run(2);
    CHECK(enemy.body.health() < 100);
    CHECK(battle.vehicle(tank)->health() == whole);

    man.controls = {};
    man.controls.forward = 1;
    level.run(2);
    CHECK(battle.vehicle(tank)->place()[2] > 8);
    CHECK(std::abs(man.body.place()[2] - battle.vehicle(tank)->place()[2]) < 3);

    man.controls = {};
    man.controls.use = true;
    level.run(0.1f);
    CHECK(man.vehicle < 0 && battle.vehicle(tank)->isEmpty());
    level.run(1);
    CHECK(man.body.alive() && man.body.onGround());
}

// One ball ahead bears as much as the two behind, by the factors they have untold.
void testSprings(const std::filesystem::path &dir) {
    const Level level(dir);
    const VehicleClass *type = level.book->vehicle("bike", 0);
    CHECK(type && type->springs.size() == 3);
    CHECK(type->springs[0].pitch == -2 && type->springs[0].roll == 0);
    CHECK(type->springs[1].pitch == 1 && type->springs[1].roll == 1 && type->springs[2].roll == -1);
    CHECK(std::abs(type->springs[0].length - 0.7f) < 0.001f);
    const Vehicle &bike = *level.battle->vehicle(level.battle->addVehicle("bike", 0, 1, at(0, 0.5f, 0)));
    level.run(4);
    CHECK(bike.frame()[5] > 0.99f);
    CHECK(bike.place()[1] > -0.7f && bike.place()[1] < 1.5f);
}

// At any rate the frame cap offers, vehicles do the same.
void testRates(const std::filesystem::path &dir) {
    struct Did {
        gfx::Vec3 driven{};
        gfx::Vec3 flown{};
        float health = 0;
    };
    const auto driveAt = [&](int rate) {
        const Level level(dir);
        Battle &battle = *level.battle;
        const int tank = battle.addVehicle("tank", 0, 1, at(0, 0, 0));
        const int plane = battle.addVehicle("plane", 0, 1, at(60, 0, 0));
        Fighter &driver = *battle.fighter(battle.spawn("man", 0, 1, {3, 0, 0}, 0));
        Fighter &pilot = *battle.fighter(battle.spawn("man", 0, 1, {63, 0, 0}, 0));
        CHECK(battle.enter(driver, tank) && battle.enter(pilot, plane));
        const float step = 1.0f / float(rate);
        for (int i = 0; i < rate * 6; ++i) {
            driver.controls.forward = 1;
            driver.controls.turn = i < rate * 2 ? 0.3f * step : 0;
            pilot.controls.jump = i < rate / 5;
            pilot.controls.look = i > rate * 4 ? 0.1f * step : 0;
            battle.update(step);
        }
        return Did{battle.vehicle(tank)->place(), battle.vehicle(plane)->place(), battle.vehicle(tank)->health()};
    };
    const Did usual = driveAt(60);
    for (const int rate : {30, 45, 75, 100, 120, 144, 240}) {
        const Did did = driveAt(rate);
        CHECK(did.health == usual.health);
        for (size_t i = 0; i < 3; ++i)
            CHECK(std::abs(did.driven[i] - usual.driven[i]) < 0.1f && std::abs(did.flown[i] - usual.flown[i]) < 0.3f);
    }
}

void testBreak(const std::filesystem::path &dir) {
    const Level level(dir);
    Battle &battle = *level.battle;
    const int tank = battle.addVehicle("tank", 0, 1, at(0, 0, 0));
    Fighter &man = *battle.fighter(battle.spawn("man", 0, 1, {3, 0, 0}, 0));
    level.run(0.3f);
    CHECK(battle.enter(man, tank));
    CHECK(!battle.hurtVehicle(*battle.vehicle(tank), 499, kPlain, -1));
    battle.takeEvents();
    CHECK(battle.hurtVehicle(*battle.vehicle(tank), 2, kPlain, -1));
    CHECK(!man.body.alive() && man.vehicle < 0);
    int gone = 0;
    for (const BattleEvent &event : battle.takeEvents())
        gone += event.kind == BattleEvent::Kind::kVehicleGone && event.vehicle == tank;
    CHECK(gone == 1);
    level.run(11);
    CHECK(battle.vehicle(tank) == nullptr);
}

void testFlight(const std::filesystem::path &dir) {
    const Level level(dir);
    Battle &battle = *level.battle;
    battle.setFlyHeights(-1e6f, 40, 60);
    const int plane = battle.addVehicle("plane", 0, 1, at(0, 0, 0));
    Fighter &man = *battle.fighter(battle.spawn("man", 0, 1, {3, 0, 0}, 0));
    level.run(0.3f);
    CHECK(battle.enter(man, plane));
    man.controls.jump = true;
    level.run(0.1f);
    CHECK(battle.vehicle(plane)->flight() == Flight::kTakingOff);
    man.controls.jump = false;
    level.run(5);
    CHECK(battle.vehicle(plane)->flight() == Flight::kFlying);
    // As high as the map lets the computer's go.
    for (int i = 0; i < 300; ++i) {
        man.controls.look = 0.02f;
        battle.update(kStep);
    }
    CHECK(battle.vehicle(plane)->place()[1] <= 40.01f);
    CHECK(battle.vehicle(plane)->place()[1] > 30);
}

void testRecharge(const std::filesystem::path &dir) {
    const Level level(dir);
    Battle &battle = *level.battle;
    const int medic = battle.addVehicle("medic", 0, 0, at(0, 0, 0));
    Fighter &man = *battle.fighter(battle.spawn("man", 0, 1, {3, 0, 0}, 0));
    Fighter &far = *battle.fighter(battle.spawn("man", 0, 1, {30, 0, 0}, 0));
    battle.hurt(man, 50, kPlain, 0, -1, {0, 0, 1});
    battle.hurt(far, 50, kPlain, 0, -1, {0, 0, 1});
    battle.recharge(*battle.vehicle(medic));
    CHECK(std::abs(man.body.health() - 65) < 0.5f);
    CHECK(std::abs(far.body.health() - 50) < 0.5f);
    CHECK(!battle.mayEnter(man, *battle.vehicle(medic)));
}

// Shots stop at a dome from outside, as long as what feeds it lives.
void testDome(const std::filesystem::path &dir) {
    const Level level(dir);
    Battle &battle = *level.battle;
    const int keeper = battle.addVehicle("keeper", 0, 2, at(0, 0, 0));
    const int feeder = battle.addVehicle("feeder", 0, 2, at(30, 0, 0));
    CHECK(battle.vehicle(keeper)->seats().empty());
    Fighter &man = *battle.fighter(battle.spawn("man", 0, 1, {0, 0, -100}, 0));
    level.run(0.1f);
    CHECK(battle.vehicle(keeper)->dome && battle.vehicle(keeper)->dome->shieldHeight == 30);
    CHECK(battle.vehicle(feeder)->dome == nullptr);
    CHECK(!battle.hurtVehicle(*battle.vehicle(feeder), 1, kPlain, man.id));
    battle.hurtVehicle(*battle.vehicle(feeder), 1e6f, kPlain, man.id);
    level.run(0.1f);
    CHECK(battle.vehicle(keeper)->alive() && !battle.vehicle(keeper)->dome);
}

// One tank and a walker of two legs, ten metres apart across the way.
void testCable(const std::filesystem::path &dir) {
    const Level level(dir);
    Battle &battle = *level.battle;
    const int strider = battle.addVehicle("strider", 0, 2, at(5, 0, 25));
    const int tug = battle.addVehicle("tug", 0, 1, at(0, 0, 0));
    Fighter &man = *battle.fighter(battle.spawn("man", 0, 1, {3, 0, 0}, 0));
    level.run(0.3f);
    CHECK(battle.enter(man, tug));
    const auto fire = [&] {
        man.controls = {};
        man.controls.fire = true;
        level.run(0.3f);
        man.controls = {};
    };
    fire();
    CHECK(battle.shots().size() == 1);
    CHECK(battle.shots()[0].stuckTo == strider && battle.shots()[0].coils.size() == 1);

    // It can't shoot another, and hurts nothing yet.
    fire();
    CHECK(battle.shots().size() == 1);
    CHECK(battle.vehicle(strider)->health() == 300);

    // Too far off it's let go.
    man.controls.forward = -1;
    for (int i = 0; i < 40 && !battle.shots().empty(); ++i)
        level.run(0.5f);
    CHECK(battle.shots().empty());
    CHECK(length(minus(battle.vehicle(tug)->place(), battle.vehicle(strider)->place())) > 39);
}

// Ten frames of nothing, by a name.
Animation still(const char *name) {
    Animation out;
    out.name = hashAnimationName(name);
    out.frames = 10;
    return out;
}

void testTrap(const std::filesystem::path &dir) {
    const Level level(dir);
    VehicleClass type;
    type.kind = VehicleClass::Kind::kBuilding;
    type.maxHealth = 100;
    MotionClass &motion = type.motion.emplace();
    motion.act = "trigger";
    motion.mend = "reset";
    motion.isTrap = true;
    motion.strikesAt = 0.1f;
    type.walk.animations = {still("trigger"), still("reset")};
    Vehicle trap(1, type, *level.book, at(0, 0, 0));
    const auto run = [&](int frames) {
        for (int i = 0; i < frames; ++i)
            trap.update(kStep, nullptr, level.world, std::nullopt);
        return trap.takeEvents();
    };
    CHECK(trap.act() && !trap.act());
    CHECK(run(2) == std::vector{VehicleEvent::kAct});
    CHECK(run(3) == std::vector{VehicleEvent::kTrap});
    CHECK(trap.alive() && trap.isSprung());
    CHECK(run(10).empty());
    CHECK(!trap.alive() && !trap.act());
    CHECK(!trap.rebuild(60) && trap.rebuild(60));
    CHECK(trap.alive() && !trap.isSprung() && trap.act());

    // A machine is only at rest again.
    type.motion->isTrap = false;
    Vehicle machine(2, type, *level.book, at(0, 0, 0));
    CHECK(machine.act());
    for (int i = 0; i < 12; ++i)
        machine.update(kStep, nullptr, level.world, std::nullopt);
    CHECK(machine.alive() && machine.act());
}

void testSpawns(const std::filesystem::path &dir) {
    const Level level(dir);
    WorldObject object;
    object.type = "com_item_vehicle_spawn";
    object.place = at(50, 0, 0);
    for (const auto &[name, value] : Settings{{"SpawnTime", "2"}, {"ClassAllATK", "tank"}, {"ClassImpDEF", "base"}})
        object.properties.emplace_back(hashName(name), value);
    const VehicleSpawn read = readVehicleSpawn(object);
    CHECK(read.classes[size_t(Side::kAlliance)][1] == "tank");
    CHECK(read.classes[size_t(Side::kEmpire)][2] == "base");
    CHECK(read.classes[size_t(Side::kEmpire)][1].empty());
    CHECK(read.delay == 2);
}

void testMovingPost(const std::filesystem::path &dir) {
    const Level level(dir);
    Battle &battle = *level.battle;
    CommandPost post(std::make_shared<const PostSetup>());
    CHECK(post.isGone() && post.team() == 0);
    Vehicle &base = *battle.vehicle(battle.addVehicle("base", 0, 2, at(50, 0, 0)));
    post.become(base);
    CHECK(!post.isGone() && post.team() == 2 && post.bleedValue() == 10);
    CHECK(post.attackValue(Side::kEmpire) == 7);
    CHECK(post.spawns().size() == 1 && std::abs(post.spawns()[0].place[0] - 58) < 0.1f);
    std::array<int, kTeams> near{};
    near[1] = 9;
    CHECK(post.update(100, near) == CommandPost::Change::kNone);
    battle.hurtVehicle(base, 1000, kPlain, -1);
    post.follow(&base);
    CHECK(post.isGone() && post.team() == 0 && post.spawns().empty());
}

const test::Suite kSuite("zero.unit.vehicles", {
                                                   {"ride", testRide},
                                                   {"springs", testSprings},
                                                   {"rates", testRates},
                                                   {"break", testBreak},
                                                   {"flight", testFlight},
                                                   {"recharge", testRecharge},
                                                   {"dome", testDome},
                                                   {"cable", testCable},
                                                   {"trap", testTrap},
                                                   {"spawns", testSpawns},
                                                   {"moving-post", testMovingPost},
                                               });

} // namespace
