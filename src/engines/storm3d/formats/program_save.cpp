// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/storm3d/formats/program_save.h"

#include "common/text.h"

#include <cstring>
#include <map>
#include <optional>
#include <set>

namespace reluva::storm3d {

namespace {

using Field = BznMap::Field;

// The fields in turn, each checked as the program's reader checks it: its
// type, and its size where the reader knows it (0x4b15f0 and the like). A
// field not as asked stops the reading.
class Fields {
public:
    explicit Fields(const std::vector<Field> &fields) : _fields(fields) {}

    bool bad() const { return !_why.empty(); }
    const std::string &why() const { return _why; }
    size_t at() const { return _at; }
    void seek(size_t at) { _at = at; }
    bool ended() const { return _at >= _fields.size(); }
    const Field &peek(size_t ahead = 0) const { return _fields[std::min(_at + ahead, _fields.size() - 1)]; }

    // Any size when `size` is 0.
    const std::vector<uint8_t> &take(uint8_t type, size_t size, const char *what) {
        static const std::vector<uint8_t> kNone(64, 0);
        if (bad())
            return kNone;
        if (_at >= _fields.size()) {
            _why = std::string("the file ends before ") + what;
            return kNone;
        }
        const Field &f = _fields[_at];
        if (f.type != type || (size != 0 && f.data.size() != size)) {
            _why = "field " + std::to_string(_at) + ": " + what + " wanted type " + std::to_string(type) + " of " +
                   std::to_string(size) + ", found type " + std::to_string(f.type) + " of " +
                   std::to_string(f.data.size());
            return kNone;
        }
        ++_at;
        return f.data;
    }
    bool flag(const char *what = "a bool") { return take(BznMap::kBool, 1, what)[0] != 0; }
    int32_t integer(const char *what = "an int") {
        int32_t v = 0;
        std::memcpy(&v, take(BznMap::kInt, 4, what).data(), 4);
        return v;
    }
    float real(const char *what = "a float") {
        float v = 0;
        std::memcpy(&v, take(BznMap::kFloat, 4, what).data(), 4);
        return v;
    }
    std::string text(size_t size, const char *what = "text") {
        const std::vector<uint8_t> &d = take(BznMap::kText, size, what);
        const auto *p = reinterpret_cast<const char *>(d.data());
        return {p, strnlen(p, size == 0 ? d.size() : size)};
    }
    std::string name(const char *what = "a definition") {
        const std::vector<uint8_t> &d = take(BznMap::kClass, 8, what);
        const auto *p = reinterpret_cast<const char *>(d.data());
        return {p, strnlen(p, 8)};
    }
    const std::vector<uint8_t> &block(size_t size, const char *what = "a block") { return take(0, size, what); }
    void pointer() { take(BznMap::kPointer, 4, "a pointer"); }
    // A pointer's value: an address when saved, what other fields link by.
    uint32_t address(const char *what) {
        uint32_t v = 0;
        std::memcpy(&v, take(BznMap::kPointer, 4, what).data(), 4);
        return v;
    }
    void point() { take(BznMap::kVector, 12, "a point"); }
    void matrix() { take(BznMap::kMatrix, 48, "a matrix"); }
    // v_mag, v_mag_inv, then three points (0x4b0b60).
    void euler() {
        real("v_mag"), real("v_mag_inv");
        point(), point(), point();
    }

private:
    const std::vector<Field> &_fields;
    size_t _at = 0;
    std::string _why;
};

// A queue (QueueManager's): its address, its count and that many handles;
// an oriented one, its end's offset and its length (0x54b980, 0x54d000).
void readQueue(Fields &f, bool oriented) {
    f.block(4, "a queue's address");
    const int32_t n = f.integer("a queue's size");
    for (int32_t k = 0; k < n && !f.bad(); ++k)
        f.integer("a handle in a queue");
    if (oriented) {
        f.point();
        f.real("a queue's length");
    }
}

// A weapon's own fields after shotTimer and mOn, by its classLabel.
void readWeapon(Fields &f, const std::string &kind) {
    f.real("shotTimer"), f.flag("mOn");
    if (kind == "cannon") {
        f.real("minimumShotTimer");
    } else if (kind == "toggleweapon" || kind == "areacannon") {
        f.integer("mOrdnance");
    } else if (kind == "cloakingdevice" || kind == "phasecloakdevice") {
        f.real("m_timeLeft"), f.block(4, "m_cloakState");
    } else if (kind == "detectcloak") {
        f.real("m_detectTimer");
    } else if (kind == "selfdestruct") {
        f.real("Countdown");
    } else if (kind == "wormholegen") {
        f.real("m_lifeTimer"), f.integer("gateWormholeID"), f.integer("exitWormholeID");
    }
}

// The game object's part, the last of every object's record (0x46c140).
void readGameObject(Fields &f, ProgramSave::Object &o, const std::vector<std::string> &weapons) {
    f.point(), f.euler(), f.text(32, "name"), f.flag("isSelected"), f.integer("isVisible"), f.integer("seen");
    f.flag("Invincible");
    f.real("healthRatio");
    o.health = f.real("curHealth");
    o.maxHealth = f.real("maxHealth");
    f.real("specialEnergyRatio");
    o.energy = f.real("curSpecialEnergy");
    f.real("maxSpecialEnergy");
    // Its two orders.
    for (int k = 0; k < 2; ++k) {
        f.block(4, "an order's ArgType"), f.block(4, "an order's what"), f.integer("an order's who");
        f.pointer(), f.integer("an order's param");
    }
    f.pointer(), f.integer("perceivedTeam"), f.block(10, "selectGroup"), f.flag("isHidden"), f.integer("wasVisible");
    f.flag("m_is_destroyed"), f.flag("m_force_onto_map"), f.integer("invalidTargetFlags"), f.flag("reflectMissile");
    f.flag("reflectBeam"), f.flag("avoidMe"), f.flag("disableRender");
    f.integer("WhoShotMe"), f.integer("WhoIShot"), f.real("WhenIShot"), f.integer("LastEnemy"), f.real("WhenLastHit");
    // Its special flag, if any (0x559970).
    if (f.integer("FlagHandle") != 0) {
        f.integer("Restrictions");
        const int32_t odfs = f.integer("NumODFRestrictions");
        for (int32_t k = 0; k < odfs && !f.bad(); ++k)
            f.text(16, "odfRestrict");
        const int32_t handles = f.integer("NumHandleRestrictions");
        for (int32_t k = 0; k < handles && !f.bad(); ++k)
            f.integer("handleRestrict");
    }
    // Its weapons, as many as its definition has (0x500410).
    if (!weapons.empty()) {
        f.flag("isEnabled");
        for (const std::string &w : weapons)
            readWeapon(f, w);
    }
    f.text(64, "raceString");
}

// A craft's own (0x45f6e0): every ship and station's, before the game
// object's.
void readCraft(Fields &f, ProgramSave::Object &o) {
    o.craft = true;
    f.real("curShieldDelay");
    o.crew = f.real("curCrew");
    f.integer("m_nameIndex");
    for (size_t s = 0; s < 5; ++s) {
        f.flag("a system's Active");
        o.systems[s] = f.integer("a system's HitPoints");
        f.real("AdjustedHitPercent"), f.real("ModifiedRepairTime"), f.real("RepairTimeLeft");
        f.real("DisableTimeLeft"), f.flag("PermanentDisable");
    }
    f.real("hullHitPercent"), f.real("criticalHitPercent"), f.flag("manheimState"), f.real("manheimTimer");
    o.specialForces = f.flag("SpecialForces");
    f.flag("CannotDie"), f.point(), f.real("impulseSpeed"), f.real("warpSpeedMultiplier");
    f.real("desired_facing"), f.integer("attack_chain_ID"), f.integer("desired_attack_mode");
    f.flag("m_shield_disabled_last_frame"), f.real("m_shield_disabled_last_value"), f.real("m_self_destruct_radius");
    f.flag("m_blackHoleDeath"), f.point(), f.real("transportDelay"), f.integer("transportDestination");
    f.flag("isTransporting"), f.flag("m_slow_for_formations"), f.flag("m_slow_for_combat"), f.flag("m_formation_move");
    f.integer("queueStage"), f.block(4, "craftSpeedState"), f.integer("decommissionID"), f.real("recycleTimer");
    f.flag("m_dying"), f.real("m_leftoverExplosion");
}

// A producer's (0x459260), before the craft's.
void readProducer(Fields &f) {
    f.name("buildClass"), f.real("buildDoneTime"), f.flag("recrewing"), f.integer("PreviousShip");
    const int32_t n = f.integer("BuildListCount");
    for (int32_t k = 0; k < n && !f.bad(); ++k)
        f.name("BuildQueueClass");
    f.integer("BuildID"), f.integer("NextBuildID");
}

// An object's class's own record, the most derived first, then the game
// object's (0x46b990).
void readObject(Fields &f, ProgramSave::Object &o, const Odf &def, const Odf::Loader &loader) {
    const std::string &c = o.classLabel;
    if (c == "wingman" || c == "craft" || c == "hover" || c == "sensor" || c == "scavenger") {
        readCraft(f, o);
    } else if (c == "freighter") {
        f.real("dilithium"), f.integer("moon"), f.integer("station");
        readCraft(f, o);
    } else if (c == "pod") {
        f.pointer();
        readCraft(f, o);
    } else if (c == "constructionrig") {
        f.matrix(), f.name("dropClass");
        readProducer(f);
        readCraft(f, o);
    } else if (c == "mining") {
        f.integer("dockedShip");
        readQueue(f, true);
        readQueue(f, false);
        readProducer(f);
        readCraft(f, o);
    } else if (c == "research") {
        // A pointer each of its pod hardpoints, which the file doesn't count.
        for (size_t k = 0; k < def.strings("podHardpoints").size() && !f.bad(); ++k)
            f.pointer();
        readProducer(f);
        readCraft(f, o);
    } else if (c == "shipyard" || c == "starbase") {
        if (c == "starbase")
            f.integer("officers");
        f.point(), f.integer("DockedShip");
        // Two more queues with a repairFacility (0x45415f): a shipyard's is
        // on unless its definition says not (its class's 0x45409f), a
        // starbase's off.
        if (def.number("repairFacility", c == "shipyard" ? 1 : 0) != 0) {
            readQueue(f, true);
            readQueue(f, false);
        }
        readQueue(f, false);
        readProducer(f);
        readCraft(f, o);
    } else if (c == "asteroidfield") {
        if (f.flag("have_belt")) {
            f.point(), f.real("m_closest_t_on_path"), f.real("m_asteroid_belt_time");
            f.real("m_asteroid_belt_speed_coefficient");
            if (const int32_t n = f.integer("label_length"); n > 0)
                f.text(size_t(n), "the belt's path");
        }
    } else if (c == "background_obj" || c == "planet_obj") {
        // Only one with a light: the directional light's colour (0x44d970)
        // *(inferred: dlight is the one)*.
        if (text::equalsIgnoreCase(o.head.odf, "dlight"))
            f.real("lightColorRed"), f.real("lightColorGreen"), f.real("lightColorBlue");
    } else if (c == "constplaceholder") {
        f.name("BuildPrjID");
    } else if (c == "ionstorm_obj") {
        f.block(4, "stormState"), f.real("timeLeft"), f.real("m_currentScaleCount");
    } else if (c == "scrap") {
        f.integer("minerID"), f.integer("lastTeamMined");
    } else if (c == "u_ball_obj") {
        f.real("timeLeft"), f.real("m_currentScaleCount");
    } else if (c == "wormhole_obj") {
        f.pointer(), f.block(4, "m_wormHoleState"), f.real("m_disableTimer"), f.real("m_currentScale");
        f.integer("ownerTeam");
        readQueue(f, false);
        readQueue(f, false);
    }
    // Its weapons' kinds, from weapon1 on.
    std::vector<std::string> weapons;
    for (int k = 1; k < 32; ++k) {
        const std::string w = def.string("weapon" + std::to_string(k));
        if (w.empty())
            continue;
        Odf weapon;
        weapons.push_back(weapon.load(w + ".odf", loader) ? std::string() : text::toLower(weapon.string("classLabel")));
    }
    readGameObject(f, o, weapons);
}

// An AI process (CraftProcess, SalvageProcess, StarbaseProcess: 0x424ea0).
ProgramSave::Process readProcess(Fields &f) {
    ProgramSave::Process p;
    auto word = [](const std::vector<uint8_t> &b, size_t at) {
        int32_t v = 0;
        if (b.size() >= at + 4)
            std::memcpy(&v, b.data() + at, 4);
        return v;
    };
    f.pointer(), f.pointer(), f.flag("exited");
    p.owner = f.address("me");
    f.integer("m_this_command");
    p.alert = word(f.block(4, "AlertStatus"), 0);
    p.command = word(f.block(4, "PrimaryCommand"), 0);
    f.block(4, "ReturnToCommand");
    f.block(28, "PostWormholeCommandInfo");
    // ArgType, what, who, the route's last point, param (0x4255f0).
    const std::vector<uint8_t> info = f.block(28, "CurrentCommandInfo");
    if (info.size() == 28)
        std::memcpy(p.destination.data(), info.data() + 12, 12);
    p.target = f.integer("CommandedTarget");
    f.integer("WhoToFireAt"), f.integer("CurrentWeaponNum"), f.flag("MovingToObject");
    p.gotoObject = f.integer("GotoObject");
    f.point(), f.real("ScoutRadius");
    for (int k = 0; k < 7; ++k)
        f.point();
    f.real("CircleRadius"), f.flag("InitPathPlanning"), f.flag("NeedInitAttack"), f.integer("FollowThisCommand");
    f.integer("PrimaryPathNum"), f.real("PlannedPathDistance"), f.integer("CurrentPlannedPathPoint");
    f.flag("BlockedByAsteroids"), f.real("FastTurnStart"), f.flag("AttackingNone"), f.block(4, "TargetRelation");
    f.real("DesiredFace"), f.integer("ManeuverState"), f.integer("AttackPathPos"), f.block(4, "BuildingState");
    f.point(), f.integer("QueueDestination"), f.pointer(), f.pointer(), f.pointer();
    return p;
}

// A shot in flight: the ordnance's own fields, then its class's, by its
// definition's classLabel (0x4e8d50 and each class's) *(from the code:
// no save with a shot in it has been read)*.
void readShot(Fields &f, const Odf::Loader &loader) {
    const std::string name = f.name("a shot's PrjID");
    f.integer("EntityID"), f.matrix(), f.integer("ownerHandle"), f.integer("weaponIndex");
    f.block(10, "OffensiveHardpoint"), f.integer("targetHandle"), f.integer("reflectHandle"), f.point();
    f.block(10, "DefensiveHardpoint"), f.euler(), f.real("lifeTimer"), f.real("dt"), f.flag("m_reflected");
    f.integer("m_team_number");
    Odf def;
    const std::string c = def.load(name + ".odf", loader) ? std::string() : text::toLower(def.string("classLabel"));
    static const std::set<std::string> kBullets = {"artillery", "ionstorm_tp", "micro",  "nanitesordnance",
                                                   "grenade",   "pphaser",     "rfield", "shieldh"};
    static const std::set<std::string> kBeams = {"borgbore",   "containbreach",  "holoemitter",  "phaser",
                                                 "posijammer", "romulanspy",     "remodulation", "warpcoreoverload",
                                                 "minebm",     "psychonicblast", "utribeam"};
    static const std::set<std::string> kToggles = {"esconverter", "shieldinv", "holding_bm", "tractor_bm"};
    static const std::set<std::string> kMissiles = {"myotron",       "photontorpedo", "polerontorpedo",
                                                    "chainpulsar",   "override",      "klingoncommandoteam",
                                                    "manheimeffect", "plasmacannon"};
    if (kBullets.count(c) || c == "transwarpdrive") {
        f.point(), f.point();
    } else if (kBeams.count(c)) {
        f.point(), f.point(), f.point(), f.real("noTargetLifeTimer"), f.flag("m_explosionEffectCreated");
    } else if (kToggles.count(c)) {
        f.point(), f.point();
    } else if (c == "antimine" || c == "gravmine") {
        f.block(4, "m_mineStatus");
    } else if (kMissiles.count(c)) {
        f.real("seekTimer");
    } else if (c == "blackholecreator") {
        f.real("scale"), f.flag("Expanding"), f.flag("Initial"), f.real("Timer");
    } else if (c == "repulsionwave") {
        f.point(), f.real("shot_distance"), f.real("timeElapsed"), f.integer("currentSin");
    } else if (c == "temporal") {
        f.flag("firstTime");
    }
    // The classes' own, after their bases'.
    if (c == "chainpulsar") {
        f.block(4, "m_pulsarState"), f.real("smokeDelay");
        const int32_t n = f.integer("hitCount");
        for (int32_t k = 0; k < n && !f.bad(); ++k)
            f.integer("hitId");
    } else if (c == "override") {
        f.real("timer"), f.block(4, "currentState");
    } else if (c == "holding_bm") {
        f.real("boardingTimer"), f.matrix(), f.flag("m_firstHit");
    } else if (c == "klingoncommandoteam") {
        f.flag("mHasHit"), f.flag("mIsFalling"), f.real("mRotate"), f.real("mTimer"), f.flag("mFirstTime");
        f.real("partySize"), f.matrix();
    } else if (c == "manheimeffect") {
        f.integer("m_cloneHandle");
    } else if (c == "minebm") {
        f.flag("hasHit");
    } else if (c == "plasmacannon") {
        f.block(4, "m_plasmaState");
    } else if (c == "psychonicblast") {
        f.flag("m_alreadyEffected");
    } else if (c == "tractor_bm" || c == "transwarpdrive") {
        f.flag("firstTime");
    } else if (c == "utribeam") {
        f.flag("m_create_ball");
    }
}

// An explosion (0x513510): a fireball's timer, a shockwave's timer and
// radius.
void readExplosion(Fields &f, const Odf::Loader &loader) {
    const std::string name = f.name("an explosion's PrjID");
    f.integer("EntityID"), f.matrix(), f.real("Radius");
    Odf def;
    const std::string c = def.load(name + ".odf", loader) ? std::string() : text::toLower(def.string("classLabel"));
    if (c == "fireballexplode") {
        f.real("Timer");
    } else if (c == "shockwavexplode" || c == "omegaexplode") {
        f.real("Timer"), f.real("FullRadius");
    }
}

// An effect on a unit (0x554850), by its type's name.
void readEffect(Fields &f) {
    const std::string type = f.text(26, "an effect's typeName");
    f.name("weaponID"), f.integer("victimID"), f.flag("mRemoveMe"), f.block(4, "mSystemType"), f.real("mDamage");
    f.integer("mOwnerHandle"), f.integer("mOwnerTeam");
    const bool timed = type.starts_with("Timed") || type == "BoardingParty" || type == "LineOfSightEffect";
    if (timed)
        f.real("mTimeLeft");
    if (type == "BoardingParty") {
        f.real("size"), f.integer("racenumber"), f.integer("team");
    } else if (type == "ConvertEffect") {
        f.block(4, "mVictimSystem"), f.flag("giveEnergy"), f.integer("ord");
    } else if (type == "LineOfSightEffect") {
        f.integer("victimTeam");
    } else if (type == "SlowEffect") {
        f.real("oldMult");
    } else if (type == "TimedChangeTeam") {
        f.integer("oldTeam"), f.integer("oldPerceivedTeam"), f.flag("oldSpecialForces"), f.block(4, "m_type");
    } else if (type == "TimedDisable" || type == "TimedInvincible") {
        f.real("mOldValue"), f.flag("mFirstTime");
    } else if (type == "TimedDrain") {
        f.real("mHitsPerSecond");
    } else if (type == "TimedGiveVision") {
        f.integer("m_teamToGive");
    } else if (type == "TimedHyper") {
        for (int k = 0; k < 6; ++k)
            f.real("a hyper modifier");
    } else if (type == "TimedScrambleInterface") {
        f.real("mOldValue"), f.flag("mFirstTime"), f.integer("m_movementSpeed"), f.real("m_minTime");
        f.real("m_maxTime"), f.real("m_startReturnTime");
    }
}

// A computer player's record (0x419680).
ProgramSave::Computer readComputer(Fields &f) {
    ProgramSave::Computer c;
    c.team = f.integer("TeamID");
    c.computer = f.flag("AIControlled");
    c.enabled = f.flag("Enabled");
    f.flag("UseWormholes"), f.flag("FriendTransport"), f.flag("EnemyTransport"), f.flag("MultipleFire");
    f.real("weaponModifier"), f.real("unmodifiedTimer"), f.real("SpecialWeaponTimer");
    // Its special weapon's bid (0x419440).
    f.real("maxUtility"), f.integer("craftHandle"), f.integer("bestTarget"), f.integer("weaponIndex");
    f.flag("useLocation"), f.point(), f.flag("locked"), f.flag("lockedBefore");
    // [AIP], its build plan (0x41a000).
    f.block(424, "AIPFlatData");
    c.personality = f.text(512, "AIP_Name");
    f.integer("BuildClassCount"), f.integer("DontDeletePtrs"), f.integer("UnitTypeCount"), f.flag("DeletePtrsSwitch");
    const int32_t classes = f.integer("NumClasses");
    for (int32_t k = 0; k < classes && !f.bad(); ++k) {
        f.take(6, 8, "a class's Priority");
        const int32_t units = f.integer("UnitCount");
        for (int32_t u = 0; u < units && !f.bad(); ++u) {
            f.take(6, 8, "Units");
            f.integer("m_base_num");
            f.text(8, "a unit's Name");
        }
    }
    // Lists written only with something in them *(inferred: the save's
    // empty ones have none)*.
    for (const char *what : {"DesiredUnitsData", "ActualUnitsData"})
        if (const int32_t n = f.integer(what); n > 0)
            f.block(size_t(n) * 4, what);
    // [StrategicMap] (0x41cdf0): seven grids of 4 or 8 bytes a cell.
    f.block(200, "FlatData"), f.flag("m_log_threats"), f.flag("m_log_enemy_empire");
    for (size_t bytes : {4, 8, 4, 4, 4, 8, 8}) {
        const int32_t rows = f.integer("a grid's Rows");
        const int32_t columns = f.integer("a grid's Columns");
        if (rows * columns > 0)
            f.block(size_t(rows) * size_t(columns) * bytes, "a grid's Data");
    }
    // AI_Base_Building (0x417f90).
    f.integer("m_base_count"), f.block(40, "m_base_x"), f.block(40, "m_base_z"), f.integer("m_wait_a_minute");
    f.integer("m_current_base"), f.block(6000, "m_location_off_limits"), f.block(40, "m_base_center_id");
    return c;
}

} // namespace

Error ProgramSave::parse(const std::vector<uint8_t> &file, const Odf::Loader &loader) {
    *this = {};
    BznMap all;
    if (Error err = all.readFields(file))
        return err;
    description = all.description;
    Fields f(all.fields);

    // The settings (0x543e0d on).
    map = f.text(16, "msn_filename");
    if (f.flag("missionSave"))
        return Error::fail("a map, not a saved game");
    campaign = f.integer("campaignNumber");
    mission = f.integer("missionNumber");
    runType = f.integer("runType");
    f.text(100, "TerrainName");
    for (int k = 0; k < 6; ++k)
        f.real("a bound");
    if (f.flag("the second bounds"))
        for (int k = 0; k < 6; ++k)
            f.real("a bound");
    f.real("AmbientRed"), f.real("AmbientGreen"), f.real("AmbientBlue");
    f.text(100, "BackgroundArt");
    clock = f.real("start_time");
    techTree = f.text(128, "techTreeFilename");
    race = f.text(128, "raceName");

    // The objects (0x46b990).
    const int32_t count = f.integer("the objects' count");
    std::map<std::string, Odf> definitions;
    for (int32_t k = 0; k < count && !f.bad(); ++k) {
        const size_t first = f.at();
        std::vector<BznMap::Object> head = BznMap::objectsIn(all.fields, first);
        if (head.empty() || head.front().firstField != first)
            return Error::fail("object " + std::to_string(k) + " doesn't start as an object, at field " +
                               std::to_string(first));
        Object o;
        o.head = head.front();
        // The sixth of the seven: its address.
        f.seek(first + 5);
        o.address = f.address("an object's address");
        f.seek(first + 7);
        const std::string key = text::toLower(o.head.odf);
        auto def = definitions.find(key);
        if (def == definitions.end()) {
            Odf d;
            (void)d.load(key + ".odf", loader);
            def = definitions.emplace(key, std::move(d)).first;
        }
        o.classLabel = text::toLower(def->second.string("classLabel"));
        readObject(f, o, def->second, loader);
        if (f.bad())
            return Error::fail(o.head.odf + " (object " + std::to_string(k) + "): " + f.why());
        objects.push_back(std::move(o));
    }

    // [Teams]: nine players, then who sees whose (0x4467e0).
    for (int k = 0; k < 9 && !f.bad(); ++k) {
        Player p;
        p.dilithium = f.real("curScrap");
        p.maxDilithium = f.real("maxScrap");
        p.officers = f.integer("maxPilot");
        p.crew = f.real("curCrew");
        p.maxCrew = f.real("maxCrew");
        p.teamColour = f.integer("TeamColor");
        p.mapColour = f.integer("MapColor");
        const std::vector<uint8_t> &relations = f.block(36, "teamRelation");
        for (size_t r = 0; r < p.relations.size() && relations.size() >= 36; ++r)
            std::memcpy(&p.relations[r], relations.data() + 4 * r, 4);
        f.take(BznMap::kInt, 36, "allyShipAttacks");
        f.take(BznMap::kInt, 36, "allyStationAttacks"), f.take(BznMap::kFloat, 36, "timeOfLastAllyAttack");
        players.push_back(p);
    }
    f.block(324, "giveViewRef");

    // [AiMission]: the mission, with its AI processes (0x401850, 0x4020d0).
    missionClass = f.text(40, "the mission's class");
    f.pointer();
    if (missionClass == "Inst4XMission")
        f.take(BznMap::kBool, 2, "b_array"), f.real("f_array"), f.integer("h_array"), f.integer("i_array");
    scripts = f.text(64, "scriptName");
    rules = f.text(64, "ruleName");
    f.block(64, "missionTitle");
    processes = f.integer("the processes' count");
    for (int k = 0; k < processes && !f.bad(); ++k) {
        f.text(40, "a process's class");
        f.pointer();
        processList.push_back(readProcess(f));
    }
    done = f.flag("done");
    f.real("shutdownTime");
    failed = f.flag("failed");
    f.text(14, "resultName");

    // [AOIs] (0x4345e0) and [AiPaths] (0x432700).
    areas = f.integer("the areas' count");
    for (int k = 0; k < areas && !f.bad(); ++k)
        f.pointer(), f.integer("team"), f.flag("interesting"), f.flag("inside"), f.integer("value"), f.integer("force");
    const int32_t pathCount = f.integer("the paths' count");
    for (int32_t k = 0; k < pathCount && !f.bad(); ++k) {
        BznMap::Path p;
        f.block(4, "a path's old_ptr");
        // A path without a name has no field for it.
        if (const int32_t n = f.integer("a path's name's length"); n > 0)
            p.name = f.text(size_t(n), "a path's name");
        const int32_t points = f.integer("a path's points' count");
        const std::vector<uint8_t> &xyz = f.take(BznMap::kVector, size_t(points) * 12, "a path's points");
        for (int32_t q = 0; q < points && !f.bad(); ++q) {
            BznMap::Vec3 v{};
            std::memcpy(v.data(), xyz.data() + size_t(q) * 12, 12);
            p.points.push_back(v);
        }
        const std::vector<uint8_t> &kind = f.take(0, 4, "pathType");
        std::memcpy(&p.kind, kind.data(), 4);
        f.real("asteroid_belt_speed");
        paths.push_back(std::move(p));
    }

    // Shots in flight, explosions, effects (0x4e8b50, 0x5133b0, 0x554720).
    shots = f.integer("the shots' count");
    for (int k = 0; k < shots && !f.bad(); ++k)
        readShot(f, loader);
    explosions = f.integer("the explosions' count");
    for (int k = 0; k < explosions && !f.bad(); ++k)
        readExplosion(f, loader);
    effects = f.integer("the effects' count");
    for (int k = 0; k < effects && !f.bad(); ++k)
        readEffect(f);

    // [Global AI] (0x431070).
    const int32_t teams = f.integer("NumTeams");
    f.integer("m_calc_statistics_counter"), f.integer("m_strategy_cycle"), f.block(36, "m_team_strength");
    for (int32_t k = 0; k < teams && !f.bad(); ++k)
        computers.push_back(readComputer(f));
    f.integer("map_rows"), f.integer("map_columns"), f.integer("gridsize");

    // The shroud, a word a cell (0x4453c0), and the special flags' next.
    shroudResolution = f.integer("ScannerResolution");
    const std::vector<uint8_t> cells = f.block(0, "ShroudData");
    shroud.resize(cells.size() / 4);
    if (!shroud.empty())
        std::memcpy(shroud.data(), cells.data(), shroud.size() * 4);
    f.integer("SpecialFlagNextHandle");
    if (f.bad())
        return Error::fail(f.why());

    // [CCA_Scripts]: the DLLs' own values, which only their save functions
    // order; then [Ghosts] and [ScriptUtils], found from the file's end:
    // the latter's six fields, and before them a count of ghosts and four
    // fields each.
    f.integer("NumScripts");
    const size_t valuesFrom = f.at();
    const std::vector<Field> &fields = all.fields;
    if (fields.size() < 7 + valuesFrom)
        return Error::fail("the file ends before its tail");
    const size_t tail = fields.size() - 6;
    std::optional<size_t> ghostsAt;
    for (size_t n = 0; 4 * n + 1 <= tail - valuesFrom && !ghostsAt; ++n) {
        const size_t g = tail - 4 * n - 1;
        int32_t value = -1;
        if (fields[g].type == BznMap::kInt && fields[g].data.size() == 4)
            std::memcpy(&value, fields[g].data.data(), 4);
        bool fits = value == int32_t(n);
        for (size_t k = 0; k < n && fits; ++k)
            fits = fields[g + 1 + 4 * k].type == BznMap::kInt && fields[g + 2 + 4 * k].type == BznMap::kMatrix &&
                   fields[g + 3 + 4 * k].data.size() == 16 && fields[g + 4 + 4 * k].type == BznMap::kClass;
        if (fits)
            ghostsAt = g;
    }
    if (!ghostsAt)
        return Error::fail("the ghosts aren't found before the file's tail");
    scriptValues.assign(fields.begin() + long(valuesFrom), fields.begin() + long(*ghostsAt));
    f.seek(*ghostsAt);
    ghosts = f.integer("NumGhosts");
    for (int k = 0; k < ghosts && !f.bad(); ++k)
        f.integer("a ghost's handle"), f.matrix(), f.block(16, "mapColor"), f.name("ObjectClass");
    // [ScriptUtils] (0x436c10).
    difficulty = f.integer("difficultySetting");
    f.flag("cameraReady"), f.integer("cameraCallCount"), f.block(40, "groupNum"), f.block(320, "groupList");
    objectives = f.text(20, "objectivesFile");
    if (f.bad())
        return Error::fail(f.why());
    if (!f.ended())
        return Error::fail("fields left over from " + std::to_string(f.at()));
    return Error::success();
}

} // namespace reluva::storm3d
