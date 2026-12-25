// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/battle/fixtures.h"

#include "common/fs.h"
#include "engines/zero/battle/settings.h"
#include "engines/zero/battle/vectors.h"
#include "engines/zero/formats/ucfb.h"

#include <algorithm>
#include <utility>

namespace reluva::zero {

namespace {

// Names of settings that aren't known, only what they do (0x4fee90).
constexpr uint32_t kTeam = 0xa2fd7d0c;
constexpr uint32_t kExpireField = 0x937e6a7d;
constexpr uint32_t kControlZone = 0x447c6db0;

// What a side's vehicles' settings begin with, and those for one team end
// with (0x6dbaf0).
constexpr std::array<const char *, kSides> kSideClasses{"", "ClassAll", "ClassImp", "ClassRep", "ClassCIS", "ClassLoc"};
constexpr const char *kHistorical = "ClassHis";
constexpr std::array<const char *, 3> kForTeams{"", "ATK", "DEF"};

constexpr float kRound = 0.5f; // a soldier's radius, in metres

// Whether a side is one a setting names: "imp", or "all" for any.
bool isOfSide(const std::string &setting, Side side) {
    static constexpr std::array<const char *, kSides> kNames{"", "all", "imp", "rep", "cis", ""};
    // "all" is also the Alliance, but no map sets a trap for only that.
    return setting.empty() || fs::toLower(setting) == "all" || fs::toLower(setting) == kNames[size_t(side)];
}

constexpr float kStep = 1; // seconds between two looks at a vehicle left alone

} // namespace

VehicleSpawn readVehicleSpawn(const WorldObject &object) {
    VehicleSpawn out;
    out.place = object.place;
    for (const auto &[property, value] : object.properties)
        switch (property) {
        case kControlZone:
            out.post = value;
            break;
        case kTeam:
            out.team = whole(value);
            break;
        case hashName("SpawnTime"):
            out.delay = number(value);
            break;
        case hashName("ExpireTimeEnemy"):
            out.expireNear = number(value);
            break;
        case kExpireField:
            out.expireField = number(value);
            break;
        default:
            for (size_t team = 0; team < kForTeams.size(); ++team) {
                for (size_t side = 1; side < kSides; ++side)
                    if (property == hashName(std::string(kSideClasses[side]) + kForTeams[team]))
                        out.classes[side][team] = value;
                if (property == hashName(std::string(kHistorical) + kForTeams[team]))
                    out.historical[team] = value;
            }
            break;
        }
    return out;
}

Fixtures::Fixtures(Battle &battle, ClassBook &book, const Battlefield &field, Conquest &conquest,
                   const MissionSetup &setup, size_t file)
    : _battle(battle), _book(book), _conquest(conquest), _setup(setup), _file(file) {
    for (size_t i = 0; i < field.objects().size(); ++i) {
        const WorldObject &object = field.objects()[i];
        const std::string base = field.baseOf(i);
        if (base == "vehiclespawn") {
            Bay bay{.spawn = readVehicleSpawn(object)};
            for (size_t post = 0; post < conquest.posts().size(); ++post)
                if (hashName(conquest.posts()[post].name()) == hashName(bay.spawn.post))
                    bay.post = int(post);
            const auto comes = [&](const std::string &type) {
                const VehicleClass *known = type.empty() ? nullptr : book.vehicle(type, file);
                return known && known->isPost;
            };
            const VehicleSpawn &spawn = bay.spawn;
            if (std::any_of(spawn.classes.begin(), spawn.classes.end(),
                            [&](const auto &side) { return std::any_of(side.begin(), side.end(), comes); }) ||
                std::any_of(spawn.historical.begin(), spawn.historical.end(), comes))
                bay.moving = conquest.addMovingPost();
            bay.team = teamOf(bay); // so that those come at once
            _bays.push_back(std::move(bay));
        } else if (base == "powerupitem") {
            battle.drop(object.type, file, originOf(object.place));
        } else if (base == "armedbuilding" || base == "powerupstation" || base == "trap" || base == "animatedprop") {
            const int id = battle.addVehicle(object.type, file, 0, object.place);
            if (const Vehicle *made = battle.vehicle(id); made && made->type().recharge)
                _stations.push_back({id, made->type().recharge->delay});
            else if (made && made->type().motion)
                _movers.push_back(id);
        }
    }
}

int Fixtures::teamOf(const Bay &bay) const {
    return bay.post < 0 ? bay.spawn.team : _conquest.posts()[size_t(bay.post)].team();
}

const VehicleClass *Fixtures::classOf(const Bay &bay) const {
    const int team = teamOf(bay);
    if (team <= 0)
        return nullptr;
    const bool fights = team == 1 || team == 2;
    const auto &classes =
        _setup.historical && fights ? bay.spawn.historical : bay.spawn.classes[size_t(_conquest.sideOf(team))];
    const std::string &own = classes[fights ? size_t(team) : 0];
    const std::string &type = own.empty() ? classes[0] : own;
    return type.empty() ? nullptr : _book.vehicle(type, _file);
}

std::vector<std::string> Fixtures::vehiclesAt(int post) const {
    std::vector<std::string> out;
    for (const Bay &bay : _bays) {
        const Vehicle *there = std::as_const(_battle).vehicle(bay.vehicle);
        if (bay.post != post || !there || !there->alive() || !there->isEmpty())
            continue;
        out.push_back(there->type().name);
    }
    return out;
}

// By whoever comes near and is what it's for (0x493740, 0x481cb0).
void Fixtures::setOff(Vehicle &what) {
    const MotionClass &motion = *what.type().motion;
    const bool clones = _conquest.sideOf(1) == Side::kRepublic || _conquest.sideOf(1) == Side::kCis;
    if (motion.act.empty() || !what.alive() || (motion.notWithClones && clones))
        return;
    const gfx::Vec3 middle = what.nodeAt(motion.node);
    const auto sets = [&](const gfx::Vec3 &place, float round, int team) {
        return round > motion.smallest && length(minus(place, middle)) < motion.radius + round &&
               isOfSide(motion.sides[0], _conquest.sideOf(team));
    };
    const bool near =
        std::any_of(_battle.fighters().begin(), _battle.fighters().end(),
                    [&](const auto &each) {
                        return each->body.alive() && each->vehicle < 0 && sets(each->body.place(), kRound, each->team);
                    }) ||
        std::any_of(_battle.vehicles().begin(), _battle.vehicles().end(), [&](const auto &each) {
            return each->alive() && !each->isEmpty() && !each->type().isBuilding() &&
                   sets(each->middle(), each->type().radius, each->team);
        });
    if (near)
        what.act();
}

void Fixtures::update(float seconds) {
    for (const int id : _movers)
        if (Vehicle *what = _battle.vehicle(id))
            setOff(*what);
    for (Bay &bay : _bays)
        updateBay(bay, seconds);
    for (Station &station : _stations) {
        Vehicle *droid = _battle.vehicle(station.id);
        station.left -= seconds;
        if (!droid || station.left > 0)
            continue;
        station.left += droid->type().recharge->delay;
        if (droid->alive())
            _battle.recharge(*droid);
    }
}

// (0x4ffa90)
void Fixtures::updateBay(Bay &bay, float seconds) {
    if (const int team = teamOf(bay); team != bay.team) {
        bay.team = team;
        bay.left = bay.spawn.delay;
    }
    if (const Vehicle *there = std::as_const(_battle).vehicle(bay.vehicle); there && there->alive()) {
        expire(bay, seconds);
        return;
    }
    const VehicleClass *wanted = classOf(bay);
    if (!wanted)
        return;
    const bool flies = wanted->kind == VehicleClass::Kind::kFlyer;
    if (bay.vehicle >= 0) {
        bay.vehicle = -1;
        bay.left = std::max(0.0f, bay.spawn.delay - (flies ? wanted->landingTime : 0));
    }
    bay.left -= seconds;
    if (bay.left > 0)
        return;
    if (!isFree(bay)) {
        bay.left = kStep;
        return;
    }
    // (0x4ff5d0)
    bay.vehicle = _battle.addVehicle(wanted->name, wanted->file, teamOf(bay), bay.spawn.place);
    bay.alone = 0;
    if (bay.moving >= 0 && wanted->isPost)
        _conquest.setMovingPost(bay.moving, bay.vehicle);
    Vehicle *made = _battle.vehicle(bay.vehicle);
    constexpr float kSabotaged = 0.85f; // of its health (0x4ff9db)
    if (const int owner = teamOf(bay);
        made && (owner == 1 || owner == 2) && _setup.teams[size_t(3 - owner)].has(Bonus::kSabotage))
        made->hurt(made->type().maxHealth * kSabotaged);
    if (made && flies)
        made->comeDown(wanted->landingTime * wanted->landingSpeed / 2 + wanted->landedHeight); // (0x4fead0)
}

bool Fixtures::isFree(const Bay &bay) const {
    constexpr float kRoom = 2;
    const gfx::Vec3 at = originOf(bay.spawn.place);
    return std::none_of(_battle.vehicles().begin(), _battle.vehicles().end(), [&](const auto &each) {
        return each->isSolid() && length(minus(each->place(), at)) < kRoom + each->type().radius * 0.5f;
    });
}

// One nobody comes back for goes (0x4ff060).
void Fixtures::expire(Bay &bay, float seconds) {
    constexpr float kNear = 10;
    Vehicle &there = *_battle.vehicle(bay.vehicle);
    const CommandPost *post = bay.post < 0 ? nullptr : &_conquest.posts()[size_t(bay.post)];
    const bool home = length(minus(there.place(), originOf(bay.spawn.place))) < kNear + there.type().radius;
    const bool rightful = classOf(bay) == &there.type();
    bool wanted = !there.isEmpty() || (home && rightful);
    if (!wanted && std::max(bay.spawn.expireNear, bay.spawn.expireField) <= 0)
        wanted = true;
    for (const auto &each : _battle.fighters())
        wanted = wanted ||
                 (each->body.alive() && length(minus(each->body.place(), there.place())) < there.type().radius + kNear);
    bay.alone = wanted ? 0 : bay.alone + seconds;
    const bool enemy = post && post->team() != 0 && !rightful;
    if (bay.alone > (enemy ? bay.spawn.expireNear : bay.spawn.expireField)) {
        static constexpr std::array<float, kHealthTypes> kScales{1, 1, 1, 1, 1};
        _battle.hurtVehicle(there, there.type().maxHealth * 2, kScales, -1);
    }
}

} // namespace reluva::zero
