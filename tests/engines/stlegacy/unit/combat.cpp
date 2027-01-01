// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Legacy's unit tests: weapons and damage (game/combat.h), the
// program's random numbers, a hit through the shields to the hull and
// systems, the recharge and repair, and a duel of made-up crafts in the
// world, to the loser's death and removal.

#include "engines/stlegacy/formats/odf.h"
#include "engines/stlegacy/formats/sol.h"
#include "engines/stlegacy/game/combat.h"
#include "engines/stlegacy/game/world.h"
#include "engines/stlegacy/game_files.h"
#include "engines/stlegacy/missions/interface_trace.h"

#include "tests/engines/stlegacy/mission_dlls.h"
#include "tests/support/test.h"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::stlegacy;
using namespace reluva::stlegacy::testing;

namespace {

bool near(float a, float b, float tolerance = 1e-4f) {
    return std::fabs(a - b) <= tolerance;
}

void writeText(const std::filesystem::path &file, const std::string &s) {
    put(file, std::vector<uint8_t>(s.begin(), s.end()));
}

// The generator's steps, by hand: (state * 0x8e1 + 0x1f) mod 2^32 mod 0x19981595.
void testRandom(const std::filesystem::path &) {
    ProgramRandom r(12345);
    CHECK(r.below(100001) == 59936 && r.state() == 0x1ac2a38u);
    CHECK(r.below(4) == 3 && r.state() == 0xce22eafu);
    // A range of 0 draws nothing.
    CHECK(r.below(0) == 0 && r.state() == 0xce22eafu);
    CHECK(r.below(7) == 2 && r.state() == 0x17783f2fu);
    // The state wraps at 2^32 before the modulus.
    ProgramRandom big(0x19981594u);
    const uint32_t expected = uint32_t((uint64_t(0x19981594u) * 0x8e1u + 0x1fu) % 0x100000000ull % 0x19981595u);
    CHECK(big.below(1) == 0 && big.state() == expected);
    ProgramRandom one(1);
    CHECK(near(one.real(1), 0.02304f, 1e-7f) && near(one.real(10), 3.6971f, 1e-5f));
}

// A system's damage, its disabling and repair.
void testSystems(const std::filesystem::path &) {
    const CombatSettings s;
    ShipSystem sys;
    sys.present = true;
    sys.max = 100;
    sys.current = 100;
    CHECK(sys.damage(70, s) == 0 && sys.current == 30 && !sys.disabled);
    CHECK(near(sys.performance(s), 0.5f));
    // At or under a fifth it is disabled, working at 0.01.
    CHECK(sys.damage(10, s) == 0 && sys.current == 20 && sys.disabled && near(sys.performance(s), 0.01f));
    // It is enabled again at three tenths.
    CHECK(sys.repair(5, s) == 0 && sys.disabled);
    CHECK(sys.repair(5, s) == 0 && sys.current == 30 && !sys.disabled);
    CHECK(near(sys.missing(), 70));
    // What goes past its health passes on; at 0 it takes nothing more, and lacks nothing to repair.
    CHECK(near(sys.damage(45, s), 15) && sys.current == 0);
    CHECK(sys.damage(5, s) == 5 && sys.missing() == 0);
    sys.current = 90;
    CHECK(near(sys.repair(25, s), 15) && sys.current == 100);
}

// A craft of made-up levels: its hull's and shields' 250 and the others' 32.5.
CombatDefinition shielded() {
    CombatDefinition d;
    d.hasHull = true;
    d.hasShields = true;
    d.hasEngines = true;
    d.hasSensors = true;
    d.hasWeapons = true;
    return d;
}

// Hits through the shields, plating and systems, with draws worked by hand.
void testHits(const std::filesystem::path &) {
    const CombatSettings s;
    const HitRules rules;
    CombatDefinition d = shielded();
    CraftCombat c = makeCombat(d, s);
    CHECK(near(c.hull.max, 250) && near(c.shields.maxHitPoints, 250) && near(c.engines.max, 32.5f));
    CHECK(near(hullHitPoints(220, s), 55) && near(shieldHitPoints(2000, s), 500));

    // A phaser's 12 at a third of the energy: 10.75 at the shields. The
    // first draw, 0.02304, under the bleed's 0.05, lets through all but a
    // third (0.333); the second, 0.36971, under a half, puts 0.33859 of
    // half of it on a system, the fourth's 2 the engines.
    Hit hit;
    hit.amount = 12;
    hit.weapon = 1;
    hit.attacker = 7;
    ProgramRandom r(1);
    HitResult got = takeHit(c, d, hit, 2, 3, false, s, rules, r);
    const float through = 10.75f - 0.333f * 10.75f;
    CHECK(got.taken && near(got.shieldsTook, 0.333f * 10.75f) && near(c.shields.hitPoints, 250 - 0.333f * 10.75f));
    CHECK(got.systemHit == 2 && near(c.engines.current, 32.5f - 0.169295f * through));
    CHECK(near(got.hullTook, through) && near(c.hull.current, 250 - through) && !got.killed);

    // Over the bleed's chance, the shields take it all.
    CraftCombat full = makeCombat(d, s);
    ProgramRandom r3(3);
    got = takeHit(full, d, hit, 2, 3, false, s, rules, r3);
    CHECK(near(full.shields.hitPoints, 250 - 10.75f) && got.hullTook == 0 && full.hull.current == 250);
    // Only the bleed's draw made: nothing left for the hull to draw.
    CHECK(r3.state() == 3 * 0x8e1u + 0x1fu && got.systemHit == -1);

    // A torpedo on a hull without shields, its reduction halving it, no
    // system drawn for; and nothing for none, or for one spared.
    CombatDefinition bare;
    bare.hasHull = true;
    bare.randomSystemDamage = false;
    bare.photonHullDamageReduction = 0.5f;
    CraftCombat hull = makeCombat(bare, s);
    Hit photon;
    photon.amount = 40;
    photon.weapon = 2;
    got = takeHit(hull, bare, photon, 2, 3, false, s, rules, r);
    CHECK(near(got.hullTook, 20) && near(hull.hull.current, 230));
    photon.amount = 0;
    CHECK(!takeHit(hull, bare, photon, 2, 3, false, s, rules, r).taken);
    photon.amount = 40;
    CHECK(takeHit(hull, bare, photon, 2, 3, true, s, rules, r).hullTook == 0 && near(hull.hull.current, 230));

    // On the player's team: the retries take a tenth off, hard doubles it.
    HitRules hard;
    hard.retries = 2;
    hard.difficulty = 2;
    CraftCombat player = makeCombat(bare, s);
    Hit pulse;
    pulse.amount = 10;
    pulse.weapon = 1;
    got = takeHit(player, bare, pulse, 1, 2, false, s, hard, r);
    CHECK(near(got.hullTook, 18));
    // Plating at more than a third of the energy turns some away.
    CombatDefinition plated = bare;
    plated.hullPlating = true;
    CraftCombat p = makeCombat(plated, s);
    p.energy = 0.5f;
    got = takeHit(p, plated, pulse, 2, 3, false, s, rules, r);
    CHECK(near(got.hullTook, 10 - (0.5f - 1.0f / 3) * 2.14286f * 0.5f * 10));
    // To its end.
    CraftCombat last = makeCombat(bare, s);
    last.hull.current = 5;
    got = takeHit(last, bare, pulse, 2, 3, false, s, rules, r);
    CHECK(got.killed && near(got.hullTook, 5) && last.hull.current == 0);
}

// The shields' recharge, down and back up, and the systems' repair.
void testRecharge(const std::filesystem::path &) {
    const CombatSettings s;
    CombatDefinition d = shielded();
    d.shieldDisableTime = 4;
    CraftCombat c = makeCombat(d, s);
    // Half down: 25 a second at its level, a third of the energy and half
    // to go: 25 / 6; under attack within the second, three quarters of it.
    c.shields.hitPoints = 125;
    rechargeShields(c, 1, 10, s);
    CHECK(near(c.shields.rate, 25.0f / 6) && near(c.shields.hitPoints, 125 + 25.0f / 6));
    c.lastAttacked = 9.5f;
    c.shields.hitPoints = 125;
    rechargeShields(c, 1, 10, s);
    CHECK(near(c.shields.rate, 0.75f * 25 / 6));
    // Full, they stay so; under 0 they go down to the disable time under 0.
    c.shields.hitPoints = 250;
    rechargeShields(c, 1, 20, s);
    CHECK(c.shields.hitPoints == 250);
    c.shields.hitPoints = -1;
    rechargeShields(c, 1, 20, s);
    CHECK(c.shields.down && c.shields.hitPoints == -4);
    // Down, at the most's rate, until three tenths of their most.
    const float downRate = 25 * (1.0f / 3) * (1 - 0.3f);
    rechargeShields(c, 1, 20, s);
    CHECK(c.shields.down && near(c.shields.hitPoints, -4 + downRate));
    c.shields.hitPoints = 74;
    rechargeShields(c, 1, 20, s);
    CHECK(!c.shields.down);

    // Repair: 4 shared by what each lacks, a fourth to the hull's 10 and the rest to the engines' 30.
    d.repairRate = 4;
    CraftCombat r = makeCombat(d, s);
    r.hull.current -= 10;
    r.engines.current -= 30;
    repairSystems(r, d, 1, s);
    CHECK(near(r.hull.current, 241) && near(r.engines.current, 5.5f));
    r.autoRepair = false;
    repairSystems(r, d, 1, s);
    CHECK(near(r.hull.current, 241));
}

// The beams' damage by how long they are held and how far; a pulse
// cannon's reach and its waits.
void testWeapons(const std::filesystem::path &tmp) {
    const CombatSettings s;
    WeaponDefinition w;
    w.range = 100;
    w.weaponDamage = 5;
    // By its reach, 100, here its range: a hundredth of it squared is the
    // full damage, a little over a quarter and a half the three-quarter's
    // and the half's, and each bound itself the quarter's.
    CHECK(near(beamDamage(w, 0, 100, 100, s), 10) && near(beamDamage(w, 1, 100, 100, s), 20));
    CHECK(near(beamDamage(w, 0, 2600, 100, s), 7.5f) && near(beamDamage(w, 0, 5100, 100, s), 5));
    CHECK(near(beamDamage(w, 0, 2500, 100, s), 2.5f) && near(beamDamage(w, 0, 5000, 100, s), 2.5f));
    CHECK(near(beamDamage(w, 0, 9000, 100, s), 2.5f) && near(beamDamage(w, 0, 100, 10, s), 2.5f));
    // The weapons system's energy: beams held drain 0.5 by poolDiminish 2
    // a second, so 0.5 a half second; to nothing, they and the pulses stop.
    CombatDefinition pool;
    pool.poolDiminish = 2;
    pool.energyReplenish = 1.5f;
    CraftCombat e;
    e.weaponsEnergy = 0.8f;
    e.beamsFiring = true;
    e.pulsesFiring = true;
    CHECK(stepWeaponsEnergy(e, pool, 0.5f, s) && near(e.weaponsEnergy, 0.3f) && e.beamsFiring);
    CHECK(!stepWeaponsEnergy(e, pool, 0.5f, s) && e.weaponsEnergy == 0 && !e.beamsFiring && !e.pulsesFiring);
    // Restored, not held, by 1.5 at a third of the craft's power, its
    // system whole: 0.25 a half second, to 1 at most.
    e.weapons.present = true;
    e.weapons.max = e.weapons.current = 10;
    CHECK(stepWeaponsEnergy(e, pool, 0.5f, s) && near(e.weaponsEnergy, 0.25f));
    e.weaponsEnergy = 0.9f;
    CHECK(stepWeaponsEnergy(e, pool, 0.5f, s) && e.weaponsEnergy == 1);
    // Half its health: its performance 0.5, so 0.125.
    e.weapons.current = 5;
    e.weaponsEnergy = 0;
    CHECK(stepWeaponsEnergy(e, pool, 0.5f, s) && near(e.weaponsEnergy, 0.125f));
    e.weapons.disabled = true;
    CHECK(!stepWeaponsEnergy(e, pool, 0.5f, s) && e.weaponsEnergy == 0);
    // The AI's beams need over 0.75 and 0.2, the player's over 0.2; the
    // pulses over energyPerPulsePhaser, with a beam to hold.
    CHECK(beamsMayFire(0.8f, true, s) && !beamsMayFire(0.75f, true, s) && beamsMayFire(0.75f, false, s));
    CHECK(!beamsMayFire(0.2f, false, s) && beamsMayFire(0.21f, false, s));
    pool.energyPerPulse = 0.06f;
    CHECK(!pulsesMayFire(0.06f, pool) && pulsesMayFire(0.07f, pool));
    pool.phaserBeams = 0;
    CHECK(!pulsesMayFire(0.07f, pool));
    // A way from (0, 0, 0) to (0, 0, 100) passes (3, 4, 50) 5 away, and
    // (3, 4, 120) 20 from its end.
    CHECK(passesWithin({0, 0, 0}, {0, 0, 100}, {3, 4, 50}, 5) &&
          !passesWithin({0, 0, 0}, {0, 0, 100}, {3, 4, 50}, 4.9f));
    CHECK(passesWithin({0, 0, 0}, {0, 0, 100}, {3, 4, 120}, 20.7f) &&
          !passesWithin({0, 0, 0}, {0, 0, 100}, {3, 4, 120}, 20.5f));
    // A reach of 300 with radii of 40 and 60: 400 across, squared 160000.
    CHECK(withinReach(300, 40, 60, 159999) && !withinReach(300, 40, 60, 160000));
    // A wait of 0.2 less a pass of 0.1 leaves 0.1; one overrun, -0.05,
    // counts as nothing, so the pass leaves -0.1.
    CHECK(near(pulseWait(0.2f, 0.1), 0.1f) && near(pulseWait(-0.05f, 0.1), -0.1f));
    // The waits run down by the pass's seconds and the craft's power to
    // its weapons times weaponRateBoost: a pass of 0.1 at a quarter's
    // power counts 0.125, at twice the boost 0.15; none left as it is.
    CombatSettings boosted;
    CHECK(std::fabs(weaponSeconds(0.1f, 0.25f, boosted) - 0.125) < 1e-7);
    boosted.weaponRateBoost = 2;
    CHECK(std::fabs(weaponSeconds(0.1f, 0.25f, boosted) - 0.15) < 1e-7 && weaponSeconds(0, 0.25f, boosted) == 0);
    // The delay 0.3 times one and a draw of 0.05's share, the generator's next.
    w.shotDelay = 0.3f;
    ProgramRandom draws(1);
    const float share = ProgramRandom(1).real(0.05f);
    CHECK(near(pulseDelay(w, draws), float(0.3 * (1 + double(share)))) && draws.state() != 1);

    // Made-up definitions: a craft's systems and weapons, a beam's,
    // a pulse's by its shot's class, and a torpedo's; a cannon of another
    // class's, and a missing one, left out.
    const std::filesystem::path game = tmp / "game";
    writeText(game / "odf" / "ships" / "duelist.odf",
              "classLabel = \"Craft\"\r\nhasHull = 1\r\nhasShields = 1\r\nhullLevel = 400\r\n"
              "shieldsLevel = 800\r\nshieldRechargeRateModifier = 0.5\r\nrepairRate = 2\r\n"
              "hasHullPlating = 1\r\nreceivesRandomSystemDamage = 0\r\nweaponsEnergyReplenishRate = 0.7\r\n"
              "weaponPoolDiminishRate = 1.6\r\nenergyPerPulsePhaser = 0.05\r\nweapon1 = \"beam\"\r\n"
              "weapon2 = \"pulse\"\r\nweapon3 = \"tube\"\r\nweapon4 = \"warp\"\r\nweapon5 = \"none\"\r\n");
    writeText(game / "odf" / "other" / "beam.odf",
              "classLabel = \"cannon\"\r\nweaponType = phaser\r\nrange = 200\r\nweaponDamage = 4\r\n"
              "fireArc = 60\r\nlifeSpan = 1.5\r\nshotDelay = 2\r\nhitChance = 0.9\r\n");
    writeText(game / "odf" / "other" / "pulse.odf",
              "classLabel = \"cannon\"\r\nweaponType = phaser\r\nordName = \"pulse_shot\"\r\nrange = 150\r\n");
    writeText(game / "odf" / "other" / "pulse_shot.odf", "classLabel = \"pphaser\"\r\nshotSpeed = 900\r\n");
    writeText(game / "odf" / "other" / "tube.odf",
              "classLabel = \"launcher\"\r\nweaponType = photon\r\nweaponDamage = 50\r\nshotSpeed = 300\r\n"
              "lifeSpan = 6\r\n");
    writeText(game / "odf" / "other" / "warp.odf", "classLabel = \"Warp\"\r\n");
    writeText(game / "config.cfg", "cfg_baseHullHitPoints = 300\r\ncfg_HARD_DAMAGE = 3\r\ng_weaponsDiminish = 0.3\r\n"
                                   "g_AiEnergyThreshold = 0.6\r\ncfg_minWeaponEnergyToFirePhasers = 0.15\r\n");
    GameFiles files;
    CHECK(!files.open(game));
    OdfObject o;
    CHECK(!files.readOdf("duelist", o));
    const CombatDefinition d = readCombatDefinition(files, o);
    CHECK(d.hasHull && d.hasShields && !d.hasEngines && d.hullLevel == 400 && d.shieldsLevel == 800);
    CHECK(d.shieldRechargeRateModifier == 0.5f && d.repairRate == 2 && d.hullPlating && !d.randomSystemDamage);
    CHECK(near(d.energyReplenish, 0.7f) && near(d.poolDiminish, 1.6f) && near(d.energyPerPulse, 0.05f));
    CHECK(d.weapons.size() == 3);
    if (d.weapons.size() == 3) {
        const WeaponDefinition &beam = d.weapons[0];
        CHECK(beam.kind == WeaponKind::kPhaser && beam.range == 200 && beam.weaponDamage == 4);
        CHECK(beam.fireArc == 60 && beam.lifeSpan == 1.5f && beam.shotDelay == 2 && near(beam.hitChance, 0.9f));
        CHECK(d.weapons[1].kind == WeaponKind::kPulse && d.weapons[1].shotSpeed == 900);
        CHECK(d.weapons[2].kind == WeaponKind::kPhoton && d.weapons[2].weaponDamage == 50);
    }
    const CombatSettings read = readCombatSettings(files);
    CHECK(read.baseHullHitPoints == 300 && read.hardDamage == 3 && read.easyDamage == 0.5f);
    CHECK(near(read.weaponsDiminish, 0.3f) && near(read.aiEnergyThreshold, 0.6f) &&
          near(read.minWeaponEnergyToFirePhasers, 0.15f));
    const CraftCombat c = makeCombat(d, read);
    CHECK(near(c.hull.max, 60) && near(c.shields.system.max, 60 * 0.13f) && near(c.shields.maxHitPoints, 200));
}

// Two made-up crafts 50 apart, facing each other: the first's beam, its
// weapons at the most level, 2000, on the second, whose hull it ends in
// its third cycle; the second begins dying the cycle after, is removed
// once its three seconds are gone, and gone the cycle after that.
void testDuel(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    writeText(game / "odf" / "ships" / "hunter.odf",
              "classLabel = \"Craft\"\r\nhasHull = 1\r\nweaponsLevel = 2000\r\nweapon1 = \"lance\"\r\n");
    writeText(game / "odf" / "ships" / "prey.odf",
              "classLabel = \"Craft\"\r\nhasHull = 1\r\nhullLevel = 100\r\nreceivesRandomSystemDamage = 0\r\n");
    writeText(game / "odf" / "other" / "lance.odf",
              "classLabel = \"cannon\"\r\nweaponType = phaser\r\nrange = 100\r\nweaponDamage = 10\r\n"
              "fireArc = 90\r\nlifeSpan = 2\r\nshotDelay = 1\r\n");
    GameFiles files;
    CHECK(!files.open(game));
    World world;
    world.spawn(files, SolMap{});
    // Each spawn may move the others: their ids are kept, not the objects.
    const GameObject *a = world.spawnObject(files, "hunter", 1, {0, 0, 0});
    const int32_t hunter = a ? a->id : 0;
    const GameObject *b = world.spawnObject(files, "prey", 2, {0, 0, 50});
    const int32_t prey = b ? b->id : 0;
    CHECK(hunter && prey);
    if (!hunter || !prey)
        return;
    GameObject *h = world.find(hunter);
    GameObject *p = world.find(prey);
    faceAlong(h->transform, {0, 0, 1});
    faceAlong(p->transform, {0, 0, -1});
    CHECK(near(p->combat.hull.max, 25));
    // The player's, its beam fired by its key, to shoot the next cycle.
    world.playerCraft = hunter;
    h->combat.target = prey;
    h->combat.firingPhasers = true;
    const std::vector<SolPath> paths;
    // Then 0.4 of 10 * 2 * (1 + its seconds held) a cycle, a
    // twenty-fifth of its reach squared away (250): 12, then 16.
    world.step(0.5f, paths);
    CHECK(world.hitsTaken().empty() && h->combat.shots.empty() && h->combat.beamsFiring && !h->combat.firingPhasers);
    world.step(0.5f, paths);
    CHECK(world.hitsTaken().size() == 1 && near(world.hitsTaken()[0].result.hullTook, 12));
    CHECK(near(h->combat.weaponsEnergy, 0.75f));
    world.step(0.5f, paths);
    CHECK(world.hitsTaken().size() == 1 && world.hitsTaken()[0].result.killed);
    p = world.find(prey);
    CHECK(p && p->dead && !p->removed && !p->combat.dying);
    // A hit on the dead is passed over.
    Hit late;
    late.target = prey;
    late.amount = 5;
    ProgramRandom r;
    CHECK(!world.hit(late, world.hitRules, r).taken);
    world.step(1, paths);
    CHECK(p->combat.dying && p->combat.dyingTimer == 3);
    for (int i = 0; i < 3; ++i)
        world.step(1, paths);
    CHECK(!p->removed && p->combat.dyingTimer == 0);
    world.step(1, paths);
    CHECK(p->removed && !p->gone);
    world.step(1, paths);
    CHECK(!world.find(prey));
    // With the world's weapons not dealing hits, nothing is taken.
    World quiet;
    quiet.spawn(files, SolMap{});
    quiet.weaponsHit = false;
    a = quiet.spawnObject(files, "hunter", 1, {0, 0, 0});
    const int32_t quietHunter = a ? a->id : 0;
    b = quiet.spawnObject(files, "prey", 2, {0, 0, 50});
    const int32_t quietPrey = b ? b->id : 0;
    CHECK(quietHunter && quietPrey);
    if (!quietHunter || !quietPrey)
        return;
    GameObject *qa = quiet.find(quietHunter);
    faceAlong(qa->transform, {0, 0, 1});
    quiet.playerCraft = quietHunter;
    qa->combat.target = quietPrey;
    qa->combat.firingPhasers = true;
    for (int i = 0; i < 4; ++i)
        quiet.step(0.5f, paths);
    CHECK(quiet.hitsTaken().empty() && quiet.find(quietPrey)->combat.hull.current == 25);
    CHECK(qa->combat.shots.size() == 1 && near(qa->combat.weaponsEnergy, 0.25f));
    // Its energy gone the next cycle, its beam is let go; then restored
    // by a third of the rate 1, 0.5 of a second.
    quiet.step(0.5f, paths);
    CHECK(qa->combat.shots.empty() && !qa->combat.beamsFiring && qa->combat.weaponsEnergy == 0);
    quiet.step(0.5f, paths);
    CHECK(near(qa->combat.weaponsEnergy, 0.5f / 3));
}

// The fight's lines in a trace, read back and compared: the hits in
// turn, the deaths by pass, and the hulls and shields at their passes.
void testTrace(const std::filesystem::path &) {
    TracedHit h;
    h.target = int32_t(0x80010279u);
    h.amount = 1.5f;
    h.attacker = int32_t(0x80018038u);
    h.weapon = 1;
    h.state = 0x22c676c;
    CHECK(traceHitLine(h) == "hit 0x80010279 1.5 system 0 kind 0 by 0x80018038 weapon 1 state 0x22c676c");
    CHECK(traceDiedLine(int32_t(0x80010279u)) == "died 0x80010279");
    CHECK(traceHullLine(int32_t(0x80010279u), 880.25f, true, 660) == "hull 0x80010279 880.25 shields 660");
    CHECK(traceHullLine(int32_t(0x80018038u), 2800, false, 0) == "hull 0x80018038 2800");
    const std::string hosted = "hull 0x80010279 880 shields 660\nhull 0x80018038 2800\npass 1 0.1\n" + traceHitLine(h) +
                               "\npass 2 0.1\n" + traceHitLine(h) + "\ndied 0x80010279\n" + "pass 3 0.1\n";
    const InterfaceTrace t = readTrace(hosted);
    CHECK(t.hits.size() == 2 && t.deaths.size() == 1 && t.hulls.size() == 2);
    if (t.hits.size() == 2 && t.deaths.size() == 1 && t.hulls.size() == 2) {
        const TracedHit &got = t.hits[1].second;
        CHECK(t.hits[0].first == 1 && t.hits[1].first == 2 && got.target == h.target && got.amount == 1.5f);
        CHECK(got.attacker == h.attacker && got.weapon == 1 && got.state == 0x22c676c && got.kind == 0);
        CHECK(t.deaths[0] == std::make_pair(uint64_t(2), int32_t(0x80010279u)));
        const InterfaceTrace::Hull &hull = t.hulls.at({1, int32_t(0x80010279u)});
        CHECK(hull.hull == 880 && hull.hasShields && hull.shields == 660);
        CHECK(!t.hulls.at({1, int32_t(0x80018038u)}).hasShields);
    }
    const TraceComparison same = compareTraces(t, t);
    CHECK(same.hostedHits == 2 && same.sameHits == 2 && same.sameDeaths == 1 && same.nearHulls == 2);
    // Its shields a point off, the death a pass late, and a hit missing.
    const std::string native = "hull 0x80010279 880 shields 659\nhull 0x80018038 2800\npass 1 0.1\n" + traceHitLine(h) +
                               "\npass 2 0.1\npass 3 0.1\ndied 0x80010279\n";
    const TraceComparison c = compareTraces(t, readTrace(native));
    CHECK(c.hostedHits == 2 && c.nativeHits == 1 && c.sameHits == 1 && c.hostedDeaths == 1);
    CHECK(c.nativeDeaths == 1 && c.sameDeaths == 0 && c.bothHulls == 2 && c.nearHulls == 1);
    CHECK(c.hullFurthest == 1 && c.hullFurthestPass == 1);

    // A craft's flight: its place, its axes and its velocity, read back;
    // compared for the crafts the program moved only, the one that stays
    // put left out.
    TracedFlight f;
    f.id = int32_t(0x80018038u);
    f.at = {1, 2, 3};
    f.forward = {0, 0, 1};
    f.up = {0, 1, 0};
    f.velocity = {0, 0, 50};
    CHECK(traceFlightLine(f) == "flight 0x80018038 at 1 2 3 forward 0 0 1 up 0 1 0 velocity 0 0 50");
    TracedFlight still = f;
    still.id = int32_t(0x80010279u);
    const auto flown = [&](const std::array<float, 3> &second, const std::array<float, 3> &third) {
        std::string out;
        TracedFlight g = f;
        for (const std::array<float, 3> &at : {f.at, second, third}) {
            g.at = at;
            out += traceFlightLine(g) + "\n" + traceFlightLine(still) + "\npass 1 0.1\n";
        }
        return readTrace(out);
    };
    const InterfaceTrace program = flown({1, 2, 8}, {1, 2, 13});
    CHECK(program.flights.size() == 6 && program.flights.at({2, f.id}).at[2] == 8);
    CHECK(program.flights.at({1, f.id}).velocity[2] == 50 && program.flights.at({1, f.id}).up[1] == 1);
    // A third pass 0.6 off, past kTraceTolerance.
    const TraceComparison fc = compareTraces(program, flown({1, 2.4f, 8}, {1, 2.6f, 13}));
    CHECK(fc.flights.size() == 1 && fc.flights.count(f.id));
    if (fc.flights.count(f.id)) {
        const TraceComparison::Flight &got = fc.flights.at(f.id);
        CHECK(got.first == 1 && got.both == 3 && got.near == 2 && got.apart == 3);
        CHECK(std::fabs(got.furthest - 0.6) < 1e-6);
    }
}

} // namespace

static const reluva::test::Suite kSuite("stlegacy.unit.combat", {
                                                                    {"the program's random numbers", testRandom},
                                                                    {"a ship's systems", testSystems},
                                                                    {"hits", testHits},
                                                                    {"recharge and repair", testRecharge},
                                                                    {"weapons", testWeapons},
                                                                    {"a duel", testDuel},
                                                                    {"the fight's trace", testTrace},
                                                                });
