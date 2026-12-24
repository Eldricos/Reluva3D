// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/storm3d/formats/program_save.h"

#include "common/text.h"

#include <cmath>
#include <cstring>
#include <deque>
#include <map>
#include <optional>
#include <set>

namespace reluva::storm3d {

namespace {

using Field = BznMap::Field;

// A field's bytes from a value.
std::vector<uint8_t> bytesOf(const void *from, size_t size) {
    const auto *p = static_cast<const uint8_t *>(from);
    return {p, p + size};
}

// What a field holds where nothing else is given for it: the program's
// own values for an object or process that's at rest, not 0
// *(save_writer: the program's saves)*.
std::optional<std::vector<uint8_t>> defaultOf(std::string_view what) {
    auto word = [](int32_t v) { return bytesOf(&v, 4); };
    auto real = [](float v) { return bytesOf(&v, 4); };
    static const std::map<std::string_view, std::vector<uint8_t>> kDefaults = {
        {"v_mag_inv", real(1e30f)},
        {"WhenIShot", real(-10000)},
        {"WhenLastHit", real(-10000)},
        {"m_shield_disabled_last_value", real(-1)},
        {"m_self_destruct_radius", real(-1)},
        {"transportDestination", word(-1)},
        {"decommissionID", word(-1)},
        {"a system's Active", {1}},
        {"InitPathPlanning", {1}},
        {"NeedInitAttack", {1}},
        {"FastTurnStart", real(1)},
        {"CircleRadius", real(10)},
        {"m_force_onto_map", {1}},
        {"m_formation_move", {1}},
        {"isEnabled", {1}},
        {"NextBuildID", word(1)},
        {"TargetRelation", word(2)},
        {"PrimaryCommand", word(2)},
        {"maxUtility", real(-1)},
        {"unmodifiedTimer", real(5)},
        {"weaponModifier", real(1)},
        {"DontDeletePtrs", word(1)},
        {"UnitTypeCount", word(600)},
        {"m_wait_a_minute", word(10)},
        {"m_current_base", word(-1)},
        {"m_currentScale", real(1)},
        {"asteroid_belt_speed", real(0.01f)},
    };
    auto d = kDefaults.find(what);
    return d == kDefaults.end() ? std::nullopt : std::optional(d->second);
}

// The values of the fields to write, by name: each name's in turn.
class Values {
public:
    void add(std::string_view what, std::vector<uint8_t> data) { _named[std::string(what)].push_back(std::move(data)); }
    void integer(std::string_view what, int32_t v) { add(what, bytesOf(&v, 4)); }
    void real(std::string_view what, float v) { add(what, bytesOf(&v, 4)); }
    void flag(std::string_view what, bool v) { add(what, {uint8_t(v ? 1 : 0)}); }
    void text(std::string_view what, std::string_view v) { add(what, std::vector<uint8_t>(v.begin(), v.end())); }
    void point(std::string_view what, const std::array<float, 3> &v) { add(what, bytesOf(v.data(), 12)); }
    bool empty(std::string_view what) const {
        auto named = _named.find(what);
        return named == _named.end() || named->second.empty();
    }
    std::optional<std::vector<uint8_t>> next(std::string_view what) {
        auto named = _named.find(what);
        if (named == _named.end() || named->second.empty())
            return std::nullopt;
        std::vector<uint8_t> data = std::move(named->second.front());
        named->second.pop_front();
        return data;
    }

private:
    std::map<std::string, std::deque<std::vector<uint8_t>>, std::less<>> _named;
};

// The fields in turn, each checked as the program's reader checks it: its
// type, and its size where the reader knows it (0x4b15f0 and the like). A
// field not as asked stops the reading. Writing, the same walk makes each
// field instead, its value the one given by its name, else its default,
// else 0; so a file written is read back field for field.
class Fields {
public:
    explicit Fields(const std::vector<Field> &fields) : _fields(&fields) {}
    explicit Fields(std::deque<Field> &out) : _out(&out) {}

    // The values the fields written take, until the next.
    void use(Values *values) { _values = values; }
    // Each field read as "name: value", into `trace`.
    void traceInto(std::vector<std::string> *trace) { _trace = trace; }

    bool writing() const { return _out != nullptr; }
    bool bad() const { return !_why.empty(); }
    const std::string &why() const { return _why; }
    size_t at() const { return _at; }
    void seek(size_t at) { _at = at; }
    bool ended() const { return _at >= _fields->size(); }

    // Any size when `size` is 0.
    const std::vector<uint8_t> &take(uint8_t type, size_t size, const char *what) {
        static const std::vector<uint8_t> kNone(64, 0);
        if (bad())
            return kNone;
        if (_out) {
            Field f{type, {}};
            if (auto given = _values ? _values->next(what) : std::nullopt)
                f.data = std::move(*given);
            else if (auto d = defaultOf(what))
                f.data = std::move(*d);
            if (size != 0)
                f.data.resize(size, 0);
            _out->push_back(std::move(f));
            return _out->back().data;
        }
        if (_at >= _fields->size()) {
            _why = std::string("the file ends before ") + what;
            return kNone;
        }
        const Field &f = (*_fields)[_at];
        if (f.type != type || (size != 0 && f.data.size() != size)) {
            _why = "field " + std::to_string(_at) + ": " + what + " wanted type " + std::to_string(type) + " of " +
                   std::to_string(size) + ", found type " + std::to_string(f.type) + " of " +
                   std::to_string(f.data.size());
            return kNone;
        }
        ++_at;
        if (_trace)
            _trace->push_back(std::string(what) + ": " + shown(f));
        return f.data;
    }
    // A field written as it is.
    void put(const Field &f) { _out->push_back(f); }
    bool flag(const char *what) { return take(BznMap::kBool, 1, what)[0] != 0; }
    int32_t integer(const char *what) {
        int32_t v = 0;
        std::memcpy(&v, take(BznMap::kInt, 4, what).data(), 4);
        return v;
    }
    float real(const char *what) {
        float v = 0;
        std::memcpy(&v, take(BznMap::kFloat, 4, what).data(), 4);
        return v;
    }
    std::string text(size_t size, const char *what) {
        const std::vector<uint8_t> &d = take(BznMap::kText, size, what);
        const auto *p = reinterpret_cast<const char *>(d.data());
        return {p, strnlen(p, size == 0 ? d.size() : size)};
    }
    std::string name(const char *what) {
        const std::vector<uint8_t> &d = take(BznMap::kClass, 8, what);
        const auto *p = reinterpret_cast<const char *>(d.data());
        return {p, strnlen(p, 8)};
    }
    const std::vector<uint8_t> &block(size_t size, const char *what) { return take(0, size, what); }
    // A pointer's value: an address when saved, what other fields link by.
    uint32_t address(const char *what) {
        uint32_t v = 0;
        std::memcpy(&v, take(BznMap::kPointer, 4, what).data(), 4);
        return v;
    }
    std::array<float, 3> point(const char *what) {
        std::array<float, 3> v{};
        std::memcpy(v.data(), take(BznMap::kVector, 12, what).data(), 12);
        return v;
    }
    void matrix(const char *what) { take(BznMap::kMatrix, 48, what); }
    // v_mag, v_mag_inv, then three points (0x4b0b60).
    void euler() {
        real("v_mag"), real("v_mag_inv");
        point("velocity"), point("omega"), point("accel");
    }

private:
    static std::string shown(const Field &f) {
        auto word = [&f](size_t at) {
            uint32_t v = 0;
            std::memcpy(&v, f.data.data() + at, 4);
            return v;
        };
        auto real = [&f](size_t at) {
            float v = 0;
            std::memcpy(&v, f.data.data() + at, 4);
            return double(v);
        };
        switch (f.type) {
        case BznMap::kBool:
            return std::to_string(int(f.data[0]));
        case BznMap::kInt:
            return std::to_string(int32_t(word(0)));
        case BznMap::kFloat:
            return text::format("%g", real(0));
        case BznMap::kText:
        case BznMap::kClass:
            return "\"" +
                   std::string(reinterpret_cast<const char *>(f.data.data()),
                               strnlen(reinterpret_cast<const char *>(f.data.data()), f.data.size())) +
                   "\"";
        case BznMap::kVector:
            if (f.data.size() == 12)
                return text::format("(%g, %g, %g)", real(0), real(4), real(8));
            break;
        case BznMap::kPointer:
            return text::format("%08x", word(0));
        default:
            break;
        }
        std::string hex;
        for (size_t k = 0; k < std::min<size_t>(f.data.size(), 32); ++k)
            hex += text::format("%02x", f.data[k]);
        return std::to_string(f.data.size()) + " bytes " + hex;
    }

    const std::vector<Field> *_fields = nullptr;
    std::deque<Field> *_out = nullptr;
    Values *_values = nullptr;
    std::vector<std::string> *_trace = nullptr;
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
        f.point("endOffset");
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
    o.place = f.point("pos");
    f.real("v_mag"), f.real("v_mag_inv");
    o.velocity = f.point("velocity");
    f.point("omega"), f.point("accel");
    f.text(32, "name"), f.flag("isSelected");
    o.visible = uint32_t(f.integer("isVisible"));
    o.seen = uint32_t(f.integer("seen"));
    f.flag("Invincible");
    f.real("healthRatio");
    o.health = f.real("curHealth");
    o.maxHealth = f.real("maxHealth");
    f.real("specialEnergyRatio");
    o.energy = f.real("curSpecialEnergy");
    o.maxEnergy = f.real("maxSpecialEnergy");
    // Its two orders.
    for (int k = 0; k < 2; ++k) {
        f.block(4, "an order's ArgType"), f.block(4, "an order's what"), f.integer("an order's who");
        f.address("an order's where"), f.integer("an order's param");
    }
    o.process = f.address("undefptr");
    f.integer("perceivedTeam"), f.block(10, "selectGroup"), f.flag("isHidden"), f.integer("wasVisible");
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
    o.race = f.text(64, "raceString");
}

// A craft's own (0x45f6e0): every ship and station's, before the game
// object's.
void readCraft(Fields &f, ProgramSave::Object &o) {
    o.craft = true;
    f.real("curShieldDelay");
    o.crew = f.real("curCrew");
    o.nameIndex = f.integer("m_nameIndex");
    for (size_t s = 0; s < 5; ++s) {
        const bool active = f.flag("a system's Active");
        if (s == 1)
            o.enginesActive = active;
        o.systems[s] = f.integer("a system's HitPoints");
        f.real("AdjustedHitPercent"), f.real("ModifiedRepairTime"), f.real("RepairTimeLeft");
        f.real("DisableTimeLeft"), f.flag("PermanentDisable");
    }
    f.real("hullHitPercent"), f.real("criticalHitPercent"), f.flag("manheimState"), f.real("manheimTimer");
    o.specialForces = f.flag("SpecialForces");
    f.flag("CannotDie"), f.point("last_avoidance_force"), f.real("impulseSpeed"), f.real("warpSpeedMultiplier");
    f.real("desired_facing"), f.integer("attack_chain_ID"), f.integer("desired_attack_mode");
    f.flag("m_shield_disabled_last_frame"), f.real("m_shield_disabled_last_value"), f.real("m_self_destruct_radius");
    f.flag("m_blackHoleDeath"), f.point("m_blackHoleCenter"), f.real("transportDelay"),
        f.integer("transportDestination");
    f.flag("isTransporting"), f.flag("m_slow_for_formations"), f.flag("m_slow_for_combat"), f.flag("m_formation_move");
    f.integer("queueStage");
    std::memcpy(&o.speedState, f.block(4, "craftSpeedState").data(), 4);
    f.integer("decommissionID"), f.real("recycleTimer");
    f.flag("m_dying"), f.real("m_leftoverExplosion");
}

// A producer's (0x459260), before the craft's.
void readProducer(Fields &f, ProgramSave::Object &o) {
    o.building = f.name("buildClass");
    o.buildDone = f.real("buildDoneTime");
    f.flag("recrewing"), f.integer("PreviousShip");
    const int32_t n = f.integer("BuildListCount");
    for (int32_t k = 0; k < n && !f.bad(); ++k)
        o.queued.push_back(f.name("BuildQueueClass"));
    f.integer("BuildID"), f.integer("NextBuildID");
}

// An object's class's own record, the most derived first, then the game
// object's (0x46b990).
void readObject(Fields &f, ProgramSave::Object &o, const Odf &def, const Odf::Loader &loader) {
    const std::string &c = o.classLabel;
    if (c == "wingman" || c == "craft" || c == "hover" || c == "sensor" || c == "scavenger") {
        readCraft(f, o);
    } else if (c == "freighter") {
        o.cargo = f.real("dilithium");
        o.moon = f.integer("moon");
        o.station = f.integer("station");
        readCraft(f, o);
    } else if (c == "pod") {
        o.podStation = f.address("a pod's station");
        readCraft(f, o);
    } else if (c == "constructionrig") {
        // Its matrix's last row is where.
        const std::vector<uint8_t> &drop = f.take(BznMap::kMatrix, 48, "dropMat");
        std::memcpy(o.site.data(), drop.data() + 36, 12);
        f.name("dropClass");
        readProducer(f, o);
        readCraft(f, o);
    } else if (c == "mining") {
        f.integer("dockedShip");
        readQueue(f, true);
        readQueue(f, false);
        readProducer(f, o);
        readCraft(f, o);
    } else if (c == "research") {
        // A pointer each of its pod hardpoints, which the file doesn't count.
        for (size_t k = 0; k < def.strings("podHardpoints").size() && !f.bad(); ++k)
            o.pods.push_back(f.address("a pod"));
        readProducer(f, o);
        readCraft(f, o);
    } else if (c == "shipyard" || c == "starbase") {
        if (c == "starbase")
            f.integer("officers");
        f.point("RallyPoint"), f.integer("DockedShip");
        // Two more queues with a repairFacility (0x45415f): a shipyard's is
        // on unless its definition says not (its class's 0x45409f), a
        // starbase's off.
        if (def.number("repairFacility", c == "shipyard" ? 1 : 0) != 0) {
            readQueue(f, true);
            readQueue(f, false);
        }
        readQueue(f, false);
        readProducer(f, o);
        readCraft(f, o);
    } else if (c == "asteroidfield") {
        if (f.flag("have_belt")) {
            o.beltOffset = f.point("m_closest_offset");
            o.beltClosest = f.real("m_closest_t_on_path");
            o.beltTime = f.real("m_asteroid_belt_time");
            o.beltSpeed = f.real("m_asteroid_belt_speed_coefficient");
            if (const int32_t n = f.integer("label_length"); n > 0)
                o.beltPath = f.text(size_t(n), "the belt's path");
        }
    } else if (c == "background_obj" || c == "planet_obj") {
        // Only one with a light: the directional light's colour (0x44d970)
        // *(inferred: dlight is the one)*.
        if (text::equalsIgnoreCase(o.head.odf, "dlight"))
            o.lightColour = {f.real("lightColorRed"), f.real("lightColorGreen"), f.real("lightColorBlue")};
    } else if (c == "constplaceholder") {
        f.name("BuildPrjID");
    } else if (c == "ionstorm_obj") {
        f.block(4, "stormState"), f.real("timeLeft"), f.real("m_currentScaleCount");
    } else if (c == "scrap") {
        f.integer("minerID"), f.integer("lastTeamMined");
    } else if (c == "u_ball_obj") {
        f.real("timeLeft"), f.real("m_currentScaleCount");
    } else if (c == "wormhole_obj") {
        f.address("a wormhole's other"), f.block(4, "m_wormHoleState"), f.real("m_disableTimer"),
            f.real("m_currentScale");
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
    f.address("fMission"), f.address("fOwner"), f.flag("exited");
    p.owner = f.address("me");
    p.serial = f.integer("m_this_command");
    p.alert = word(f.block(4, "AlertStatus"), 0);
    p.command = word(f.block(4, "PrimaryCommand"), 0);
    p.returnTo = word(f.block(4, "ReturnToCommand"), 0);
    f.block(28, "PostWormholeCommandInfo");
    // ArgType, what, who, the route's last point, param (0x4255f0).
    const std::vector<uint8_t> info = f.block(28, "CurrentCommandInfo");
    if (info.size() == 28)
        std::memcpy(p.destination.data(), info.data() + 12, 12);
    p.argument = word(info, 0);
    p.target = f.integer("CommandedTarget");
    p.fireAt = f.integer("WhoToFireAt");
    f.integer("CurrentWeaponNum"), f.flag("MovingToObject");
    p.gotoObject = f.integer("GotoObject");
    f.point("GotoObjectLastPosition"), f.real("ScoutRadius");
    for (const char *what : {"StartScoutPosition", "ScoutHuntTarget", "OffsetToTarget", "WhereIAmHeadingNow",
                             "CurrentGoal", "VelocityAtGoal", "CircleThisSpot"})
        f.point(what);
    f.real("CircleRadius"), f.flag("InitPathPlanning"), f.flag("NeedInitAttack"), f.integer("FollowThisCommand");
    f.integer("PrimaryPathNum"), f.real("PlannedPathDistance"), f.integer("CurrentPlannedPathPoint");
    f.flag("BlockedByAsteroids"), f.real("FastTurnStart"), f.flag("AttackingNone"), f.block(4, "TargetRelation");
    p.heading = f.real("DesiredFace");
    f.integer("ManeuverState"), f.integer("AttackPathPos");
    p.buildingState = word(f.block(4, "BuildingState"), 0);
    f.point("InitialFleePosition");
    p.queueDestination = f.integer("QueueDestination");
    p.route = f.address("PrimaryPathPtr");
    f.address("PlannedPathPtr"), f.address("QueueManagerPtr");
    return p;
}

// A shot in flight: the ordnance's own fields, then its class's, by its
// definition's classLabel (0x4e8d50 and each class's) *(from the code:
// no save with a shot in it has been read)*.
void readShot(Fields &f, const Odf::Loader &loader) {
    const std::string name = f.name("a shot's PrjID");
    f.integer("EntityID"), f.matrix("a shot's matrix"), f.integer("ownerHandle"), f.integer("weaponIndex");
    f.block(10, "OffensiveHardpoint"), f.integer("targetHandle"), f.integer("reflectHandle"), f.point("a shot's point");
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
        f.point("a bullet's point"), f.point("a bullet's point");
    } else if (kBeams.count(c)) {
        f.point("a beam's point"), f.point("a beam's point"), f.point("a beam's point"), f.real("noTargetLifeTimer"),
            f.flag("m_explosionEffectCreated");
    } else if (kToggles.count(c)) {
        f.point("a beam's point"), f.point("a beam's point");
    } else if (c == "antimine" || c == "gravmine") {
        f.block(4, "m_mineStatus");
    } else if (kMissiles.count(c)) {
        f.real("seekTimer");
    } else if (c == "blackholecreator") {
        f.real("scale"), f.flag("Expanding"), f.flag("Initial"), f.real("Timer");
    } else if (c == "repulsionwave") {
        f.point("a wave's point"), f.real("shot_distance"), f.real("timeElapsed"), f.integer("currentSin");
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
        f.real("boardingTimer"), f.matrix("a beam's matrix"), f.flag("m_firstHit");
    } else if (c == "klingoncommandoteam") {
        f.flag("mHasHit"), f.flag("mIsFalling"), f.real("mRotate"), f.real("mTimer"), f.flag("mFirstTime");
        f.real("partySize"), f.matrix("a party's matrix");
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
    f.integer("EntityID"), f.matrix("an explosion's matrix"), f.real("Radius");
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
    c.weaponModifier = f.real("weaponModifier");
    f.real("unmodifiedTimer");
    c.specialTimer = f.real("SpecialWeaponTimer");
    // Its special weapon's bid (0x419440).
    f.real("maxUtility"), f.integer("craftHandle"), f.integer("bestTarget"), f.integer("weaponIndex");
    f.flag("useLocation"), f.point("location"), f.flag("locked"), f.flag("lockedBefore");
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

// A text field's bytes: `s`, nul-padded to `size`.
std::vector<uint8_t> padded(std::string_view s, size_t size) {
    std::vector<uint8_t> b(s.begin(), s.end());
    b.resize(std::max(size, b.size() + 1), 0);
    return b;
}

// The values of an object's fields, from what's kept of it and its
// definition, `def` (the program's saves: a craft's systems, speeds and
// name are its definition's).
void valuesOf(const ProgramSave::Object &o, const Odf &def, const Odf::Loader &loader, Values &v) {
    v.text("an object's definition", o.head.odf);
    v.integer("an object's handle", int32_t(o.head.handle));
    v.point("an object's position", o.head.position);
    v.integer("an object's team", o.head.team);
    v.add("an object's label", padded(o.head.label, 40));
    v.add("an object's address", bytesOf(&o.address, 4));
    v.add("an object's matrix", bytesOf(o.head.transform.data(), 48));
    v.real("lightColorRed", o.lightColour[0]), v.real("lightColorGreen", o.lightColour[1]);
    v.real("lightColorBlue", o.lightColour[2]);
    // A producer's, a freighter's, a construction ship's.
    v.text("buildClass", o.building);
    v.real("buildDoneTime", o.buildDone);
    // An asteroid field's belt, its path's name counted without a nul.
    v.flag("have_belt", !o.beltPath.empty());
    v.point("m_closest_offset", o.beltOffset);
    v.real("m_closest_t_on_path", o.beltClosest);
    v.real("m_asteroid_belt_time", o.beltTime);
    v.real("m_asteroid_belt_speed_coefficient", o.beltSpeed);
    v.integer("label_length", int32_t(o.beltPath.size()));
    v.text("the belt's path", o.beltPath);
    v.integer("BuildListCount", int32_t(o.queued.size()));
    for (const std::string &q : o.queued)
        v.text("BuildQueueClass", q);
    v.real("dilithium", o.cargo);
    v.integer("moon", o.moon);
    v.integer("station", o.station);
    v.add("a pod's station", bytesOf(&o.podStation, 4));
    for (const uint32_t pod : o.pods)
        v.add("a pod", bytesOf(&pod, 4));
    std::array<float, 12> drop = {1, 0, 0, 0, 1, 0, 0, 0, 1, o.site[0], o.site[1], o.site[2]};
    v.add("dropMat", bytesOf(drop.data(), 48));
    // Its queues' own addresses, which nothing else in the file names
    // but must differ: after its own, as no other object's is so near.
    for (uint32_t k = 0; k < 4; ++k) {
        const uint32_t queue = o.address + 0x400 + 0x10 * k;
        v.add("a queue's address", bytesOf(&queue, 4));
    }
    // A craft's: its systems in the program's order, each's chance of a
    // hit and its repair's seconds a hit point.
    v.real("curCrew", o.crew);
    v.integer("m_nameIndex", o.nameIndex);
    static const char *const kSystems[] = {"shieldGenerator", "engines", "weapons", "lifeSupport", "sensors"};
    for (size_t k = 0; k < std::size(kSystems); ++k) {
        const std::string system = kSystems[k];
        const double hits = def.number(system + "HitPoints");
        // One it hasn't is off, its repair time whole.
        v.flag("a system's Active", hits > 0);
        v.integer("a system's HitPoints", o.systems[k]);
        v.real("AdjustedHitPercent", float(def.number(system + "HitPercent")));
        v.real("ModifiedRepairTime", float(def.number(system + "RepairTime") / std::max(hits, 1.0)));
    }
    v.real("hullHitPercent", float(def.number("hullHitPercent")));
    v.real("criticalHitPercent", float(def.number("criticalHitPercent")));
    v.flag("SpecialForces", o.specialForces);
    if (Odf physics; !def.string("physicsFile").empty() && !physics.load(def.string("physicsFile"), loader)) {
        const double impulse = physics.number("impulseSpeed");
        v.real("impulseSpeed", float(impulse));
        v.real("warpSpeedMultiplier", impulse > 0 ? float(physics.number("warpSpeed") / impulse) : 0);
    }
    // Its matrix's front row's heading.
    v.real("desired_facing", std::atan2(o.head.transform[6], o.head.transform[8]));
    v.add("craftSpeedState", bytesOf(std::array<int32_t, 1>{o.speedState}.data(), 4));
    const float speed = std::hypot(o.velocity[0], o.velocity[1], o.velocity[2]);
    const bool moving = speed > 1e-3f;
    // The game object's.
    v.point("pos", o.place == std::array<float, 3>{} ? o.head.position : o.place);
    v.real("v_mag", speed);
    v.real("v_mag_inv", moving ? 1 / speed : 1e30f);
    v.point("velocity", o.velocity);
    v.text("name", def.string("unitName"));
    v.integer("isVisible", int32_t(o.visible));
    v.integer("seen", int32_t(o.seen));
    v.integer("wasVisible", int32_t(o.visible));
    v.real("healthRatio", o.maxHealth > 0 ? o.health / o.maxHealth : 0);
    v.real("curHealth", o.health);
    v.real("maxHealth", o.maxHealth);
    v.real("specialEnergyRatio", o.maxEnergy > 0 ? o.energy / o.maxEnergy : 0);
    v.real("curSpecialEnergy", o.energy);
    v.real("maxSpecialEnergy", o.maxEnergy);
    v.add("undefptr", bytesOf(&o.process, 4));
    v.integer("perceivedTeam", o.head.team);
    // What others steer round: what its definition says, else all but the
    // scenery that's only seen *(inferred from the saves)*.
    const std::string &c = o.classLabel;
    const bool scenery = c == "nebula_obj" || c == "background_obj" || c == "planet_obj";
    v.flag("avoidMe", def.number("avoidMe", scenery ? 0 : 1) != 0);
    v.text("raceString", o.race);
}

// An AI process's, from its unit's order: CurrentCommandInfo holds the
// order's ArgType, code, target, its route's last point and param
// (0x4255f0); for a unit stopped, {0, 2, 0, its place, 0}.
void valuesOf(const ProgramSave::Process &p, Values &v) {
    v.text("a process's class", p.kind);
    v.add("a process's address", bytesOf(&p.address, 4));
    v.add("fOwner", bytesOf(&p.owner, 4));
    v.add("me", bytesOf(&p.owner, 4));
    v.add("AlertStatus", bytesOf(&p.alert, 4));
    v.add("PrimaryCommand", bytesOf(&p.command, 4));
    v.add("ReturnToCommand", bytesOf(&p.returnTo, 4));
    const int32_t what = p.command == 0 ? 2 : p.command;
    const int32_t argument = p.argument != 0 ? p.argument : p.target != 0 ? 2 : what == 3 ? 1 : 0;
    std::array<int32_t, 7> info{argument, what, p.target != 0 ? p.target : p.gotoObject};
    std::memcpy(&info[3], p.destination.data(), 12);
    v.add("CurrentCommandInfo", bytesOf(info.data(), 28));
    v.integer("CommandedTarget", p.target);
    v.integer("m_this_command", p.serial);
    // Its stance to its target: 0, an enemy's; 2 with none.
    v.add("TargetRelation", bytesOf(std::array<int32_t, 1>{p.target != 0 ? 0 : 2}.data(), 4));
    v.integer("GotoObject", p.gotoObject);
    v.flag("MovingToObject", p.gotoObject != 0);
    v.point("WhereIAmHeadingNow", p.at);
    v.point("CurrentGoal", p.at);
    v.real("DesiredFace", p.heading);
    v.add("BuildingState", bytesOf(&p.buildingState, 4));
    v.integer("QueueDestination", p.queueDestination);
    v.add("PrimaryPathPtr", bytesOf(&p.route, 4));
}

// A computer player's (save_writer: the program's values for a team; its
// plans and maps are left for it to make again).
void valuesOf(const ProgramSave::Computer &c, const std::array<float, 6> &area, Values &v) {
    v.integer("TeamID", c.team);
    v.flag("AIControlled", c.computer);
    v.flag("Enabled", c.enabled);
    v.real("weaponModifier", c.weaponModifier);
    v.real("SpecialWeaponTimer", c.specialTimer);
    // The personality before any file's laid over it (0x41a920): 100 at
    // +0x88, -99999 for each goal's two limits.
    std::vector<uint8_t> flat(424, 0);
    const int32_t period = 100;
    const int32_t none = -99999;
    std::memcpy(flat.data() + 0x88, &period, 4);
    for (size_t at = 0xc0; at < 0xf8; at += 4)
        std::memcpy(flat.data() + at, &none, 4);
    v.add("AIPFlatData", flat);
    v.text("AIP_Name", c.personality.empty() ? "NO AIP YET!" : c.personality);
    for (const char *what : {"DesiredUnitsData", "ActualUnitsData"}) {
        v.integer(what, 600);
        v.add(what, std::vector<uint8_t>(600 * 4, 0));
    }
    // The strategic map's: its grids 400 across (strategic_AI_config.txt),
    // as many as cover the map, the 1000 one's too.
    const int32_t rows = int32_t(std::ceil((area[5] - area[4]) / 400));
    const int32_t columns = int32_t(std::ceil((area[1] - area[0]) / 400));
    std::vector<uint8_t> flatMap(200, 0);
    const float wide = 1000;
    std::memcpy(flatMap.data(), &wide, 4);
    for (size_t at = 4; at <= 0x18; at += 4) {
        const int32_t resolution = 400;
        std::memcpy(flatMap.data() + at, &resolution, 4);
    }
    std::memcpy(flatMap.data() + 0x1c, &rows, 4);
    std::memcpy(flatMap.data() + 0x20, &columns, 4);
    const double relaxation = 0.8;
    const int32_t cycles = 2;
    std::memcpy(flatMap.data() + 0x28, &relaxation, 8);
    std::memcpy(flatMap.data() + 0x30, &cycles, 4);
    v.add("FlatData", flatMap);
    for (size_t bytes : {4, 8, 4, 4, 4, 8, 8}) {
        const float size = bytes == 4 && v.empty("a grid's Rows") ? 1000 : 400;
        const int32_t r = int32_t(std::ceil((area[5] - area[4]) / size));
        const int32_t k = int32_t(std::ceil((area[1] - area[0]) / size));
        v.integer("a grid's Rows", r);
        v.integer("a grid's Columns", k);
        v.add("a grid's Data", std::vector<uint8_t>(size_t(std::max(r * k, 0)) * bytes, 0));
    }
}

// The whole file in the program's order (0x543be0), read into `into`, or,
// writing, made from `from`'s values.
Error walk(Fields &f, ProgramSave &into, const ProgramSave *from, const std::vector<Field> &read,
           const Odf::Loader &loader) {
    Values top;
    if (from) {
        top.text("msn_filename", from->map);
        top.integer("campaignNumber", from->campaign);
        top.integer("missionNumber", from->mission);
        top.integer("runType", from->runType);
        top.text("TerrainName", from->terrain);
        for (float b : from->area)
            top.real("a bound", b);
        top.real("AmbientRed", from->light[0]), top.real("AmbientGreen", from->light[1]);
        top.real("AmbientBlue", from->light[2]);
        top.text("BackgroundArt", from->background);
        top.real("start_time", from->clock);
        top.text("techTreeFilename", from->techTree);
        top.text("raceName", from->race);
        top.integer("the objects' count", int32_t(from->objects.size()));
        for (const ProgramSave::Player &p : from->players) {
            top.real("curScrap", p.dilithium), top.real("maxScrap", p.maxDilithium);
            top.integer("maxPilot", p.officers);
            top.real("curCrew", p.crew), top.real("maxCrew", p.maxCrew);
            top.integer("TeamColor", p.teamColour), top.integer("MapColor", p.mapColour);
            top.add("teamRelation", bytesOf(p.relations.data(), 36));
        }
        top.text("the mission's class", from->missionClass);
        top.add("the mission's address", bytesOf(&from->missionAddress, 4));
        top.text("scriptName", from->scripts);
        top.text("ruleName", from->rules);
        top.text("missionTitle", from->title);
        top.integer("the processes' count", int32_t(from->processList.size()));
        top.flag("done", from->done);
        top.flag("failed", from->failed);
        top.integer("the paths' count", int32_t(from->paths.size()));
        for (size_t k = 0; k < from->paths.size(); ++k) {
            const BznMap::Path &p = from->paths[k];
            const uint32_t address = k < from->pathAddresses.size() ? from->pathAddresses[k] : 0;
            top.add("a path's old_ptr", bytesOf(&address, 4));
            // Its name's length without a nul, nor one in its field.
            top.integer("a path's name's length", int32_t(p.name.size()));
            if (!p.name.empty())
                top.text("a path's name", p.name);
            top.integer("a path's points' count", int32_t(p.points.size()));
            top.add("a path's points", bytesOf(p.points.data(), p.points.size() * 12));
            top.add("pathType", bytesOf(&p.kind, 4));
            top.real("asteroid_belt_speed", p.speed);
        }
        top.integer("NumTeams", 9);
        top.add("m_team_strength",
                std::vector<uint8_t>(bytesOf(std::array<int32_t, 9>{1, 1, 1, 1, 1, 1, 1, 1, 1}.data(), 36)));
        const int32_t rows = int32_t(std::ceil((from->area[5] - from->area[4]) / 400));
        const int32_t columns = int32_t(std::ceil((from->area[1] - from->area[0]) / 400));
        top.integer("map_rows", rows), top.integer("map_columns", columns), top.integer("gridsize", 400);
        top.integer("ScannerResolution", from->shroudResolution);
        top.add("ShroudData", bytesOf(from->shroud.data(), from->shroud.size() * 4));
        top.integer("SpecialFlagNextHandle", 1);
        top.integer("difficultySetting", from->difficulty);
        top.text("objectivesFile", from->objectives);
    }
    f.use(&top);

    // The settings (0x543e0d on).
    into.map = f.text(16, "msn_filename");
    if (f.flag("missionSave"))
        return Error::fail("a map, not a saved game");
    into.campaign = f.integer("campaignNumber");
    into.mission = f.integer("missionNumber");
    into.runType = f.integer("runType");
    into.terrain = f.text(100, "TerrainName");
    for (float &b : into.area)
        b = f.real("a bound");
    if (f.flag("the second bounds"))
        for (int k = 0; k < 6; ++k)
            f.real("a bound");
    into.light[0] = f.real("AmbientRed"), into.light[1] = f.real("AmbientGreen");
    into.light[2] = f.real("AmbientBlue");
    into.background = f.text(100, "BackgroundArt");
    into.clock = f.real("start_time");
    into.techTree = f.text(128, "techTreeFilename");
    into.race = f.text(128, "raceName");

    // The objects (0x46b990): each its header, then its class's record.
    const int32_t count = f.integer("the objects' count");
    std::map<std::string, Odf> definitions;
    auto definitionOf = [&](const std::string &odf) -> const Odf & {
        const std::string key = text::toLower(odf);
        auto def = definitions.find(key);
        if (def == definitions.end()) {
            Odf d;
            (void)d.load(key + ".odf", loader);
            def = definitions.emplace(key, std::move(d)).first;
        }
        return def->second;
    };
    for (int32_t k = 0; k < count && !f.bad(); ++k) {
        Values one;
        if (from) {
            const ProgramSave::Object &given = from->objects[size_t(k)];
            valuesOf(given, definitionOf(given.head.odf), loader, one);
            // Its last order delivered, as its process has it: a point's
            // (ArgType 1) for a move, an object's (2) for an attack, none
            // (0) for a stop *(inferred from the saves)*.
            for (const ProgramSave::Process &p : from->processList)
                if (p.owner == given.address && given.address != 0) {
                    const int32_t what = p.command == 0 ? 2 : p.command;
                    const int32_t argType = p.target != 0 ? 2 : what == 3 ? 1 : 0;
                    // Both records are of its kind, the one after with no order.
                    const int32_t none = 0;
                    one.add("an order's ArgType", bytesOf(&argType, 4));
                    one.add("an order's what", bytesOf(&what, 4));
                    one.integer("an order's who", p.target);
                    one.add("an order's ArgType", bytesOf(&argType, 4));
                    one.add("an order's what", bytesOf(&none, 4));
                }
            f.use(&one);
        }
        const size_t first = f.at();
        ProgramSave::Object o;
        o.head.odf = f.name("an object's definition");
        o.head.handle = uint32_t(f.integer("an object's handle"));
        o.head.position = f.point("an object's position");
        o.head.team = f.integer("an object's team");
        o.head.label = f.text(0, "an object's label");
        o.address = f.address("an object's address");
        const std::vector<uint8_t> &transform = f.take(BznMap::kMatrix, 48, "an object's matrix");
        std::memcpy(o.head.transform.data(), transform.data(), 48);
        o.head.firstField = first;
        const Odf &def = definitionOf(o.head.odf);
        o.classLabel = text::toLower(def.string("classLabel"));
        readObject(f, o, def, loader);
        if (f.bad())
            return Error::fail(o.head.odf + " (object " + std::to_string(k) + "): " + f.why());
        into.objects.push_back(std::move(o));
        f.use(&top);
    }

    // [Teams]: nine players, then who sees whose (0x4467e0).
    for (int k = 0; k < 9 && !f.bad(); ++k) {
        ProgramSave::Player p;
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
        into.players.push_back(p);
    }
    f.block(324, "giveViewRef");

    // [AiMission]: the mission, with its AI processes (0x401850, 0x4020d0).
    into.missionClass = f.text(40, "the mission's class");
    into.missionAddress = f.address("the mission's address");
    if (into.missionClass == "Inst4XMission")
        f.take(BznMap::kBool, 2, "b_array"), f.real("f_array"), f.integer("h_array"), f.integer("i_array");
    into.scripts = f.text(64, "scriptName");
    into.rules = f.text(64, "ruleName");
    {
        const std::vector<uint8_t> &title = f.block(64, "missionTitle");
        into.title.assign(reinterpret_cast<const char *>(title.data()),
                          strnlen(reinterpret_cast<const char *>(title.data()), title.size()));
    }
    into.processes = f.integer("the processes' count");
    for (int k = 0; k < into.processes && !f.bad(); ++k) {
        Values one;
        if (from) {
            valuesOf(from->processList[size_t(k)], one);
            one.add("fMission", bytesOf(&from->missionAddress, 4));
            f.use(&one);
        }
        const std::string kind = f.text(40, "a process's class");
        const uint32_t address = f.address("a process's address");
        ProgramSave::Process p = readProcess(f);
        p.kind = kind;
        p.address = address;
        into.processList.push_back(p);
        f.use(&top);
    }
    into.done = f.flag("done");
    f.real("shutdownTime");
    into.failed = f.flag("failed");
    f.text(14, "resultName");

    // [AOIs] (0x4345e0) and [AiPaths] (0x432700).
    into.areas = f.integer("the areas' count");
    for (int k = 0; k < into.areas && !f.bad(); ++k)
        f.address("an area"), f.integer("team"), f.flag("interesting"), f.flag("inside"), f.integer("value"),
            f.integer("force");
    const int32_t pathCount = f.integer("the paths' count");
    for (int32_t k = 0; k < pathCount && !f.bad(); ++k) {
        BznMap::Path p;
        uint32_t address = 0;
        std::memcpy(&address, f.block(4, "a path's old_ptr").data(), 4);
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
        p.speed = f.real("asteroid_belt_speed");
        into.paths.push_back(std::move(p));
        into.pathAddresses.push_back(address);
    }

    // Shots in flight, explosions, effects (0x4e8b50, 0x5133b0, 0x554720):
    // none written, as the program reads none fine.
    into.shots = f.integer("the shots' count");
    for (int k = 0; k < into.shots && !f.bad(); ++k)
        readShot(f, loader);
    into.explosions = f.integer("the explosions' count");
    for (int k = 0; k < into.explosions && !f.bad(); ++k)
        readExplosion(f, loader);
    into.effects = f.integer("the effects' count");
    for (int k = 0; k < into.effects && !f.bad(); ++k)
        readEffect(f);

    // [Global AI] (0x431070).
    const int32_t teams = f.integer("NumTeams");
    f.integer("m_calc_statistics_counter"), f.integer("m_strategy_cycle"), f.block(36, "m_team_strength");
    for (int32_t k = 0; k < teams && !f.bad(); ++k) {
        Values one;
        if (from) {
            ProgramSave::Computer c;
            c.team = k;
            for (const ProgramSave::Computer &given : from->computers)
                if (given.team == k)
                    c = given;
            valuesOf(c, from->area, one), f.use(&one);
        }
        into.computers.push_back(readComputer(f));
        f.use(&top);
    }
    f.integer("map_rows"), f.integer("map_columns"), f.integer("gridsize");

    // The shroud, a word a cell (0x4453c0), and the special flags' next.
    into.shroudResolution = f.integer("ScannerResolution");
    const std::vector<uint8_t> &cells = f.block(0, "ShroudData");
    into.shroud.resize(cells.size() / 4);
    if (!into.shroud.empty())
        std::memcpy(into.shroud.data(), cells.data(), into.shroud.size() * 4);
    f.integer("SpecialFlagNextHandle");
    if (f.bad())
        return Error::fail(f.why());

    // [CCA_Scripts]: the DLLs' own values, which only their save functions
    // order; then [Ghosts] and [ScriptUtils], found from the file's end:
    // the latter's six fields, and before them a count of ghosts and four
    // fields each.
    if (from) {
        top.integer("NumScripts", 1);
        f.integer("NumScripts");
        for (const Field &value : from->scriptValues)
            f.put(value);
        into.scriptValues = from->scriptValues;
    } else {
        f.integer("NumScripts");
        const size_t valuesFrom = f.at();
        if (read.size() < 7 + valuesFrom)
            return Error::fail("the file ends before its tail");
        const size_t tail = read.size() - 6;
        std::optional<size_t> ghostsAt;
        for (size_t n = 0; 4 * n + 1 <= tail - valuesFrom && !ghostsAt; ++n) {
            const size_t g = tail - 4 * n - 1;
            int32_t value = -1;
            if (read[g].type == BznMap::kInt && read[g].data.size() == 4)
                std::memcpy(&value, read[g].data.data(), 4);
            bool fits = value == int32_t(n);
            for (size_t k = 0; k < n && fits; ++k)
                fits = read[g + 1 + 4 * k].type == BznMap::kInt && read[g + 2 + 4 * k].type == BznMap::kMatrix &&
                       read[g + 3 + 4 * k].data.size() == 16 && read[g + 4 + 4 * k].type == BznMap::kClass;
            if (fits)
                ghostsAt = g;
        }
        if (!ghostsAt)
            return Error::fail("the ghosts aren't found before the file's tail");
        into.scriptValues.assign(read.begin() + long(valuesFrom), read.begin() + long(*ghostsAt));
        f.seek(*ghostsAt);
    }
    into.ghosts = f.integer("NumGhosts");
    for (int k = 0; k < into.ghosts && !f.bad(); ++k)
        f.integer("a ghost's handle"), f.matrix("a ghost's matrix"), f.block(16, "mapColor"), f.name("ObjectClass");
    // [ScriptUtils] (0x436c10).
    into.difficulty = f.integer("difficultySetting");
    f.flag("cameraReady"), f.integer("cameraCallCount"), f.block(40, "groupNum"), f.block(320, "groupList");
    into.objectives = f.text(20, "objectivesFile");
    if (f.bad())
        return Error::fail(f.why());
    if (!from && !f.ended())
        return Error::fail("fields left over from " + std::to_string(f.at()));
    return Error::success();
}

} // namespace

Error ProgramSave::parse(const std::vector<uint8_t> &file, const Odf::Loader &loader) {
    std::vector<std::string> trace;
    return parse(file, loader, trace);
}

Error ProgramSave::parse(const std::vector<uint8_t> &file, const Odf::Loader &loader, std::vector<std::string> &trace) {
    *this = {};
    BznMap all;
    if (Error err = all.readFields(file))
        return err;
    description = all.description;
    Fields f(all.fields);
    f.traceInto(&trace);
    return walk(f, *this, nullptr, all.fields, loader);
}

std::vector<uint8_t> ProgramSave::write(const Odf::Loader &loader) const {
    std::deque<Field> fields;
    Fields f(fields);
    ProgramSave scratch;
    (void)walk(f, scratch, this, {}, loader);
    // The header as the program writes it: its version, the description
    // in hex, 0x100 bytes of it, and that the rest is binary.
    std::string head = "version [1] =\r\n2051\r\nsaveGameDesc = ";
    for (size_t k = 0; k < 256; ++k)
        head += text::format("%02x", k < description.size() ? uint8_t(description[k]) : 0);
    head += "\r\nbinarySave [1] =\r\ntrue\r\n";
    std::vector<uint8_t> file(head.begin(), head.end());
    for (const Field &field : fields) {
        const uint32_t size = uint32_t(field.data.size());
        file.push_back(field.type);
        file.insert(file.end(), 3, 0);
        file.insert(file.end(), reinterpret_cast<const uint8_t *>(&size), reinterpret_cast<const uint8_t *>(&size) + 4);
        file.insert(file.end(), field.data.begin(), field.data.end());
    }
    return file;
}

} // namespace reluva::storm3d
