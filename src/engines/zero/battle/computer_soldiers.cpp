// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/battle/computer_soldiers.h"

#include "common/maths.h"
#include "common/random.h"
#include "engines/zero/battle/vectors.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace reluva::zero {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kWidestLook = 155 * kPi / 180 / 2; // to either side (0x4aadf0)
constexpr float kNearestLook = 75;                 // metres (0x4b4c90)
constexpr float kFurthestLook = 350;
constexpr float kLookEach = 0.3f;
constexpr float kForgetAfter = 2; // seconds unseen
constexpr float kPlainRange = 48; // of a weapon that doesn't say
constexpr float kWalkTurn = 4;    // radians a second, with nobody to aim at

// A number that goes by a skill, straight from one of these to the next.
struct AtSkill {
    float skill;
    float value;
};

float bySkill(const std::array<AtSkill, 3> &points, int skill) {
    const float at = std::clamp(float(skill), points[0].skill, points[2].skill);
    const size_t first = at <= points[1].skill ? 0 : 1;
    const float part = (at - points[first].skill) / (points[first + 1].skill - points[first].skill);
    return points[first].value + (points[first + 1].value - points[first].value) * part;
}

float mostRange(const WeaponClass &weapon) {
    return weapon.rangeMost > 0 ? weapon.rangeMost : kPlainRange;
}

bool isFor(const WeaponClass &weapon, const Battle::Target &enemy) {
    return weapon.forEnemies && weapon.forTypes[size_t(enemy.type)];
}

float turnTo(const Fighter &fighter, const gfx::Vec3 &way) {
    return std::remainder(maths::atan2(way[0], way[2]) - fighter.body.yaw(), 2 * kPi);
}

} // namespace

std::array<int, kTeams> skillsOf(const MissionSetup &setup, Difficulty difficulty, int playerTeam) {
    static constexpr std::array<int, 3> kPlayers{6, 4, 4};
    static constexpr std::array<int, 3> kEnemies{4, 14, 17};
    const size_t level = size_t(difficulty);
    // Whichever side it's given to, it's the player's that's better (0x4f7080).
    constexpr int kTrained = 4;
    const bool trained = setup.teams[1].has(Bonus::kTraining) || setup.teams[2].has(Bonus::kTraining);
    std::array<int, kTeams> out{};
    for (size_t team = 0; team < kTeams; ++team) {
        const bool friendly =
            int(team) == playerTeam || setup.teams[team].relations[size_t(playerTeam)] == Relation::kFriend;
        const int skill = friendly ? kPlayers[level] + setup.playerSkill[level] + (trained ? kTrained : 0)
                                   : kEnemies[level] + setup.enemySkill[level];
        out[team] = std::clamp(skill, 1, 20);
    }
    return out;
}

ComputerSoldiers::ComputerSoldiers(Battle &battle, const Battlefield &field, const Conquest &conquest,
                                   const std::array<int, kTeams> &skills, uint32_t seed)
    : _battle(battle), _field(field), _conquest(conquest), _skills(skills), _random(seed), _around(battle, -1) {
}

void ComputerSoldiers::update(float seconds, const std::vector<BattleEvent> &events,
                              const std::vector<ConquestEvent> &news) {
    std::erase_if(_minds, [this](const auto &each) {
        const Fighter *fighter = _battle.fighter(each.first);
        return !fighter || !fighter->body.alive();
    });
    // Those going to a post that changed hands choose again (0x4c9560).
    for (const ConquestEvent &event : news)
        if (event.kind == ConquestEvent::Kind::kPost && (event.change == CommandPost::Change::kCaptured))
            for (auto &[id, mind] : _minds)
                if (mind.post == event.post)
                    mind.post = -1;
    // Being hurt tells them by whom.
    for (const BattleEvent &event : events) {
        const auto it = _minds.find(event.fighter);
        const Fighter *by = event.kind == BattleEvent::Kind::kHurt ? _battle.fighter(event.by) : nullptr;
        if (it == _minds.end() || !by || it->second.enemy >= 0 ||
            !_battle.areEnemies(_battle.fighter(event.fighter)->team, by->team))
            continue;
        const int id = by->vehicle >= 0 ? by->vehicle : by->id;
        const std::optional<Battle::Target> from = _battle.target(id);
        if (!from || !canHurt(*_battle.fighter(event.fighter), *from))
            continue;
        it->second.enemy = id;
        it->second.seenAt = from->middle;
        it->second.unseen = 0;
    }
    for (int i = 0; i < int(_conquest.characters().size()); ++i) {
        const Character &who = _conquest.character(i);
        Fighter *fighter = who.fighter < 0 || who.player ? nullptr : _battle.fighter(who.fighter);
        if (!fighter || !fighter->body.alive())
            continue;
        const auto [it, added] = _minds.try_emplace(fighter->id, Navigator(_field, _around, {}));
        if (added) {
            it->second.look = random::between(_random, 0.0f, kLookEach);
            it->second.throwIn = random::between(_random, 10.0f, 19.0f);
        }
        think(*fighter, i, it->second, seconds);
    }
}

void ComputerSoldiers::think(Fighter &fighter, int character, Mind &mind, float seconds) {
    fighter.controls = {};
    if (fighter.vehicle >= 0) {
        ride(fighter, mind, seconds);
        return;
    }
    if (fighter.body.type().kind == SoldierClass::Kind::kDroideka && !fighter.body.canFire()) {
        // Unfolds where it is.
        fighter.controls.posture = fighter.body.state() == SoldierState::kBall;
        return;
    }
    mind.noRide -= seconds;
    if (mind.post < 0) {
        chooseGoal(character, mind);
        chooseRide(fighter, mind);
    }
    lookAround(fighter, mind, seconds);
    if (mind.ride < 0 && mind.enemy < 0 && mind.noRide <= 0) { // others may have come since
        constexpr float kLookAgain = 4;
        chooseRide(fighter, mind);
        mind.noRide = kLookAgain;
    }
    if (goToRide(fighter, mind, seconds))
        return;
    const std::optional<Battle::Target> enemy = _battle.target(mind.enemy);
    if (enemy)
        fight(fighter, *enemy, mind, seconds);
    else
        go(fighter, mind, seconds, true);
}

// By how much their side wants each, of those it doesn't have (0x4c9000).
void ComputerSoldiers::chooseGoal(int character, Mind &mind) {
    const int team = _conquest.character(character).team;
    const int forTeam = _conquest.team(team).capturesFor;
    std::vector<float> values;
    float total = 0;
    for (const CommandPost &post : _conquest.posts()) {
        const bool own = post.team() != 0 && _battle.areFriends(post.team(), team);
        const float value = own || post.isGone() ? 0
                            : forTeam == 1       ? post.attackValue(_conquest.sideOf(1))
                                                 : post.defendValue(_conquest.sideOf(forTeam));
        values.push_back(value);
        total += value;
    }
    if (values.empty())
        return;
    if (total <= 0) {
        do
            mind.post = int(random::below(_random, uint32_t(values.size())));
        while (_conquest.posts()[size_t(mind.post)].isGone() && values.size() > 1);
    } else {
        float at = random::between(_random, 0.0f, total);
        mind.post = 0;
        while (mind.post + 1 < int(values.size()) && at >= values[size_t(mind.post)])
            at -= values[size_t(mind.post++)];
    }
    mind.sinceArrival = 0;
    // Not all to the same spot.
    const float angle = random::between(_random, 0.0f, 2 * kPi);
    const float out = random::between(_random, 2.0f, 6.0f);
    const gfx::Vec3 centre = originOf(_conquest.posts()[size_t(mind.post)].place());
    mind.navigator.setGoal(plus(centre, {maths::sin(angle) * out, 0, maths::cos(angle) * out}));
}

bool ComputerSoldiers::canSee(const Fighter &fighter, int other) const {
    return _battle.canReach(_battle.eyeOf(fighter), other, fighter.vehicle);
}

// Whether anything they have is for that.
bool ComputerSoldiers::canHurt(const Fighter &fighter, const Battle::Target &enemy) const {
    if (const Seat *seat = _battle.seatOf(fighter))
        return std::any_of(seat->guns.begin(), seat->guns.end(),
                           [&](const Gun &gun) { return isFor(gun.weapon.type(), enemy); });
    return std::any_of(fighter.weapons.begin(), fighter.weapons.end(), [&](const Fighter::Carried &carried) {
        return isFor(carried.weapon.type(), enemy) && !carried.weapon.isEmpty();
    });
}

void ComputerSoldiers::lookAround(const Fighter &fighter, Mind &mind, float seconds) {
    mind.unseen += seconds;
    if (mind.unseen > kForgetAfter || !_battle.target(mind.enemy))
        mind.enemy = -1;
    mind.look -= seconds;
    if (mind.look > 0)
        return;
    mind.look += kLookEach;
    if (mind.enemy >= 0 && canSee(fighter, mind.enemy))
        mind.unseen = 0;
    const Weapon *weapon = _battle.heldBy(fighter);
    const float furthest = std::clamp(weapon ? mostRange(weapon->type()) : 0, kNearestLook, kFurthestLook);
    std::vector<std::pair<float, int>> near;
    const auto consider = [&](int id, const gfx::Vec3 &place) {
        const gfx::Vec3 to = minus(place, fighter.body.place());
        if (const float far = length(to); far < furthest && std::abs(turnTo(fighter, to)) < kWidestLook)
            near.emplace_back(far, id);
    };
    for (const auto &other : _battle.fighters())
        if (other->body.alive() && other->vehicle < 0 && _battle.areEnemies(fighter.team, other->team))
            consider(other->id, other->body.place());
    for (const auto &other : _battle.vehicles())
        if (other->alive() && (!other->isEmpty() || other->type().isPost) &&
            _battle.areEnemies(fighter.team, other->team))
            consider(other->id(), other->place());
    std::stable_sort(near.begin(), near.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    int looks = 0;
    constexpr int kMostLooks = 4;
    for (const auto &[far, other] : near) {
        if (other == mind.enemy)
            return; // nobody nearer is in sight
        const std::optional<Battle::Target> there = _battle.target(other);
        if (!there || !canHurt(fighter, *there))
            continue;
        if (++looks > kMostLooks)
            return;
        if (!canSee(fighter, other))
            continue;
        mind.enemy = other;
        mind.unseen = 0;
        mind.aimFor = 0;
        return;
    }
}

void ComputerSoldiers::takePosture(Fighter &fighter, bool crouch) const {
    if (fighter.body.type().kind == SoldierClass::Kind::kDroideka)
        return;
    const SoldierState state = fighter.body.state();
    const bool wrong =
        crouch ? state == SoldierState::kStand : state == SoldierState::kCrouch || state == SoldierState::kProne;
    // Let go of at once, so that it's a tap.
    fighter.controls.posture = wrong && std::fmod(fighter.body.stateTime(), 0.3f) < 0.15f;
}

void ComputerSoldiers::walk(Fighter &fighter, const gfx::Vec3 &way) const {
    const float yaw = fighter.body.yaw();
    fighter.controls.forward = std::clamp(way[0] * maths::sin(yaw) + way[2] * maths::cos(yaw), -1.0f, 1.0f);
    fighter.controls.strafe = std::clamp(way[2] * maths::sin(yaw) - way[0] * maths::cos(yaw), -1.0f, 1.0f);
}

void ComputerSoldiers::go(Fighter &fighter, Mind &mind, float seconds, bool facing) {
    const CommandPost *post = mind.post < 0 ? nullptr : &_conquest.posts()[size_t(mind.post)];
    if (!post)
        return;
    const Heading heading = mind.navigator.update(seconds, fighter.body.place(), _random);
    if (mind.navigator.isLost())
        mind.post = -1;
    const bool arrived = length(heading.way) < 0.5f;
    if (arrived) {
        // Stays while there's something to take, or a while to guard it.
        constexpr float kGuardTime = 15;
        mind.sinceArrival += seconds;
        const bool own = post->team() != 0 && _battle.areFriends(post->team(), fighter.team);
        if (mind.sinceArrival > (own ? kGuardTime : 3 * kGuardTime))
            mind.post = -1;
    }
    gfx::Vec3 way = heading.way;
    // Room between them and their own.
    for (const auto &other : _battle.fighters()) {
        constexpr float kRoom = 1.5f;
        gfx::Vec3 from = minus(fighter.body.place(), other->body.place());
        from[1] = 0;
        const float far = length(from);
        if (other->id != fighter.id && other->body.alive() && other->vehicle < 0 && far < kRoom && far > 0.01f &&
            !arrived)
            way = along(way, from, (1 - far / kRoom) / far);
    }
    if (facing) {
        const float turn = arrived
                               ? maths::sin(mind.sinceArrival * 0.8f) * 0.8f * seconds
                               : std::clamp(turnTo(fighter, heading.way), -kWalkTurn * seconds, kWalkTurn * seconds);
        fighter.controls.turn = turn;
        fighter.controls.look = std::clamp(-fighter.body.pitch(), -kWalkTurn * seconds, kWalkTurn * seconds);
        takePosture(fighter, false);
        mind.turning = mind.lifting = 0;
    }
    walk(fighter, way);
    fighter.controls.jump = heading.jump && fighter.body.onGround();
}

// Turns like something on a spring, better with skill (0x4ab960).
void ComputerSoldiers::aim(Fighter &fighter, const gfx::Vec3 &at, Mind &mind, float seconds) {
    const int skill = _skills[size_t(fighter.team)];
    const float most = bySkill({{{1, 0.8f}, {14, 1.9f}, {20, 20}}}, skill);
    const float damping = bySkill({{{1, 0.8f}, {14, 1.9f}, {20, 2.4f}}}, skill);
    const gfx::Vec3 to = minus(at, _battle.eyeOf(fighter));
    const float across = turnTo(fighter, to);
    const float up = maths::atan2(to[1], maths::hypot(to[0], to[2])) - fighter.body.pitch();
    const auto spring = [&](float &speed, float error) {
        // No faster than can still be stopped in time.
        const float wanted =
            std::copysign(std::min(std::sqrt(2 * most * std::abs(error)), std::abs(error) / seconds), error);
        speed += std::clamp((wanted - speed) / seconds, -most, most) * seconds;
        speed -= speed * damping * seconds;
        return speed * seconds;
    };
    fighter.controls.turn = spring(mind.turning, across);
    fighter.controls.look = spring(mind.lifting, up);
}

// The one best for how far it is, and for whom (0x4ae5a0).
void ComputerSoldiers::chooseWeapon(Fighter &fighter, const Battle::Target &enemy, float far) const {
    int best = -1;
    float least = 0;
    for (int i = 0; i < int(fighter.weapons.size()); ++i) {
        const Fighter::Carried &carried = fighter.weapons[size_t(i)];
        const WeaponClass &type = carried.weapon.type();
        const bool shoots =
            type.kind == WeaponKind::kCannon || type.kind == WeaponKind::kLauncher || type.kind == WeaponKind::kMelee;
        if (carried.channel != 0 || !shoots || !isFor(type, enemy) || carried.weapon.isEmpty())
            continue;
        const float outside = std::max({type.rangeLeast - far, far - mostRange(type), 0.0f});
        const float cost = outside * 10 + std::abs(far - (type.rangeBest > 0 ? type.rangeBest : 20)) + float(i);
        if (best < 0 || cost < least) {
            best = i;
            least = cost;
        }
    }
    if (best >= 0)
        fighter.held[0] = best;
}

void ComputerSoldiers::throwAt(Fighter &fighter, const Battle::Target &enemy, Mind &mind, float far, float seconds) {
    mind.throwIn -= seconds;
    if (mind.throwing > 0) {
        mind.throwing -= seconds;
        fighter.controls.fireOther = mind.throwing > 0.1f;
        return;
    }
    if (mind.throwIn > 0)
        return;
    mind.throwIn = random::between(_random, 10.0f, 19.0f);
    for (int i = 0; i < int(fighter.weapons.size()); ++i) {
        const Fighter::Carried &carried = fighter.weapons[size_t(i)];
        const WeaponClass &type = carried.weapon.type();
        if (carried.channel == 1 && type.kind == WeaponKind::kGrenade && isFor(type, enemy) &&
            !carried.weapon.isEmpty() && far > type.rangeLeast && far < mostRange(type)) {
            fighter.held[1] = i;
            mind.throwing = std::max(type.pressedTime, 0.2f) + 0.1f;
            return;
        }
    }
}

// Not a still target (0x4c4ca0).
void ComputerSoldiers::moveInFight(Fighter &fighter, const Battle::Target &enemy, Mind &mind, float seconds) {
    constexpr float kPattern = 3;
    mind.patternFor -= seconds;
    if (mind.patternFor <= 0) {
        mind.patternFor = kPattern;
        mind.ahead = random::between(_random, -1.0f, 1.0f);
        mind.aside = random::between(_random, -1.0f, 1.0f);
        mind.advance = random::below(_random, 2) == 0;
        const uint32_t chance = random::below(_random, 5);
        mind.crouch = chance == 0;
        mind.roll = chance == 1 ? 0.1f : 0;
    }
    const gfx::Vec3 to = minus(enemy.place, fighter.body.place());
    const float far = length(to);
    const Weapon *weapon = fighter.shown();
    const float least = weapon ? weapon->type().rangeLeast : 0;
    const float most = weapon ? mostRange(weapon->type()) : kPlainRange;
    const CommandPost *post = mind.post < 0 ? nullptr : &_conquest.posts()[size_t(mind.post)];
    const bool taking = post && post->isNear(fighter.body.place());
    takePosture(fighter, mind.crouch);
    if (far > most || (mind.advance && !taking && far > least)) {
        go(fighter, mind, seconds, false);
        return;
    }
    const gfx::Vec3 ahead = unit({to[0], 0, to[2]}, {0, 0, 1});
    const gfx::Vec3 right{-ahead[2], 0, ahead[0]};
    const float on = far < least ? -1.0f : mind.ahead * 0.5f;
    gfx::Vec3 way = plus(times(ahead, on), times(right, mind.aside));
    if (length(way) > 0.2f && !mind.navigator.isOpen(fighter.body.place(), unit(way), 1.5f)) {
        mind.aside = -mind.aside;
        way = {};
    }
    walk(fighter, way);
    if (mind.roll > 0) {
        mind.roll -= seconds;
        fighter.controls.forward = 0;
        fighter.controls.strafe = mind.aside > 0 ? 1.0f : -1.0f;
        fighter.controls.jump = fighter.body.onGround();
    }
}

void ComputerSoldiers::fight(Fighter &fighter, const Battle::Target &enemy, Mind &mind, float seconds) {
    if (mind.unseen < kLookEach * 1.5f)
        mind.seenAt = enemy.middle;
    mind.aimFor -= seconds;
    if (mind.aimFor <= 0) {
        // Somewhere about them (0x4aac80).
        mind.aimFor = random::between(_random, 0.5f, 1.5f);
        for (float &axis : mind.aimAt)
            axis = random::between(_random, -1.0f, 1.0f);
    }
    const float far = length(minus(mind.seenAt, fighter.body.eye()));
    chooseWeapon(fighter, enemy, far);
    moveInFight(fighter, enemy, mind, seconds);
    throwAt(fighter, enemy, mind, far, seconds);

    gfx::Vec3 at = plus(mind.seenAt, {mind.aimAt[0] * enemy.width, mind.aimAt[1] * 0.5f, mind.aimAt[2] * enemy.width});
    if (mind.throwing > 0) // higher, for how it falls
        at = plus(at, {0, far * 0.15f, 0});
    aim(fighter, at, mind, seconds);

    const Weapon *weapon = fighter.shown();
    if (!weapon || mind.throwing > 0)
        return;
    const gfx::Vec3 to = minus(at, fighter.body.eye());
    const float off = maths::acos(std::clamp(dot(unit(to), fighter.body.aim()), -1.0f, 1.0f));
    const bool aimed = off < std::max(maths::atan2(1.0f, far), 0.03f);
    const WeaponClass &type = weapon->type();
    const bool locked = type.kind != WeaponKind::kLauncher || type.lockTime <= 0 || fighter.target >= 0;
    const float reach = type.kind == WeaponKind::kMelee ? 3 : mostRange(type) * 1.1f;
    if (!aimed || !locked || mind.unseen > 1 || far > reach) {
        mind.trigger = false;
        return;
    }
    // Held, or let go of between shots where each needs a pull.
    mind.trigger =
        !(type.single || type.pressedTime > 0) || !mind.trigger || (type.pressedTime > 0 && weapon->strength() < 1);
    fighter.controls.fire = mind.trigger;
}

} // namespace reluva::zero
