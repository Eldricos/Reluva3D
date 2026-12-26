// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/actors.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>
#include <optional>
#include <string_view>

namespace reluva::jedi {

namespace {

/** What a kind of enemy is, from the original's own tables and code (0x32450). */
struct Kind {
    Actions actions{};
    Damage::Nature damage{};
    Attack::Nature attack{};
    Chase::Nature chase{};
    std::optional<Climb::Nature> climb{};
    int turnAbout = 0; // how fast; 0 for never
    Actor::Voice voice = Actor::Voice::kOwn;
    const char *alert = nullptr;
    int view = 0x2555;
    bool flies = false;
};

constexpr int kSharpTurn = 0x7fff; // more than there is to turn in a frame
constexpr int kAllAbout = 0x4000;

// Each kind's actions, by the numbers of Doing.
constexpr Actions kTrooperActions{0, 1, 3, 2, 4, 5, -1, -1, -1, -1, -1, -1, 12, -1, -1, -1};   // 0xe6664
constexpr Actions kUsualActions{0, 1, 2, 3, 4, 5, 6, -1, -1, -1, -1, -1, 12, -1, -1, -1};      // 0xe66a4, 0xe67a4
constexpr Actions kOfficerActions{0, 6, 2, 3, 4, 5, 1, -1, -1, -1, -1, -1, 12, -1, -1, -1};    // 0xe66e4
constexpr Actions kReeYeesActions{0, 1, 2, 3, 4, 5, -1, 7, 8, -1, -1, -1, 12, -1, -1, -1};     // 0xe6724
constexpr Actions kPlainActions{0, 1, 2, 3, 4, 5, -1, -1, -1, -1, -1, -1, 12, -1, -1, -1};     // 0xe6764, 0xe6824
constexpr Actions kIntDroidActions{0, 1, 2, 3, 4, 5, -1, 7, -1, -1, -1, -1, 12, -1, -1, -1};   // 0xe67e4
constexpr Actions kSewerActions{-1, 1, 2, 3, 4, 5, 6, -1, -1, -1, -1, -1, -1, -1, 12, 13};     // 0xe6864
constexpr Actions kRemoteActions{0, 0, 2, 3, -1, 0, -1, -1, -1, -1, -1, -1, 0, -1, -1, -1};    // 0xe68a4
constexpr Actions kBarrelActions{0, -1, 1, 1, -1, 0, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};  // 0xe68e4
constexpr Actions kSceneryActions{0, -1, -1, -1, 1, 0, -1, -1, -1, -1, -1, -1, 0, -1, -1, -1}; // 0xe6924

constexpr Damage::Nature stormtrooper(int health) {
    return {.health = health * kOne, .drops = Item::kRifle, .pain = "st-hrt-1.voc", .death = "st-die-1.voc"};
}

Kind officer(int drops) {
    return {.actions = kOfficerActions,
            .damage = {.health = 9 * kOne, .drops = drops, .pain = "st-hrt-1.voc", .death = "st-die-1.voc"},
            .attack = {.shot = Shot::kPistol, .shotSound = "pistol-1.voc"},
            .chase = {.speed = 7 * kOne, .turnSpeed = kSharpTurn},
            .voice = Actor::Voice::kOfficer};
}

Kind reeYees(bool throws) {
    Kind kind{.actions = kReeYeesActions,
              .damage = {.health = 36 * kOne, .pain = "reeyee-2.voc", .death = "reeyee-3.voc"},
              .attack = {.hits = true,
                         .shoots = throws,
                         .shinesAsItShoots = false,
                         .shot = Shot::kDetonator,
                         .waitAfterShot = 0x1b4,
                         .reach = 10 * kOne,
                         .nearest = 30 * kOne,
                         .farthest = 100 * kOne,
                         .harm = 15 * kOne},
              .chase = {.speed = 13 * kOne, .turnSpeed = kSharpTurn},
              .alert = "reeyee-1.voc"};
    if (throws)
        kind.damage.drops = Item::kDetonators;
    return kind;
}

std::optional<Kind> kindOf(std::string_view logic) {
    constexpr std::string_view kOfficer = "I_OFFICER";
    if (logic == "TROOP" || logic == "STORM1")
        return Kind{.actions = kTrooperActions,
                    .damage = stormtrooper(18),
                    .attack = {.shotSound = "rifle-1.voc"},
                    .chase = {.speed = 8 * kOne, .turnSpeed = kSharpTurn},
                    .voice = Actor::Voice::kTrooper};
    if (logic == "COMMANDO")
        return Kind{.actions = kUsualActions,
                    .damage = stormtrooper(27),
                    .attack = {.shotSound = "rifle-1.voc"},
                    .chase = {.speed = 9 * kOne, .turnSpeed = kSharpTurn, .wait = 0x91},
                    .voice = Actor::Voice::kTrooper};
    if (logic == kOfficer)
        return officer(Item::kEnergy);
    if (logic.starts_with(kOfficer) && logic.size() == kOfficer.size() + 1) {
        const char which = logic.back();
        if (which >= '1' && which <= '9')
            return officer(Item::kFirstCode + which - '1');
        return officer(which == 'R' ? Item::kRedKey : which == 'Y' ? Item::kYellowKey : Item::kBlueKey);
    }
    if (logic == "G_GUARD")
        return Kind{.actions = kPlainActions,
                    .damage = {.health = 90 * kOne, .stops = false, .pain = "gamor-2.voc", .death = "gamor-1.voc"},
                    .attack = {.hits = true,
                               .shoots = false,
                               .hitSound = "axe-1.voc",
                               .waitAfterHit = 0xe9,
                               .reach = 13 * kOne,
                               .harm = 40 * kOne},
                    .chase = {.speed = 12 * kOne, .turnSpeed = 0x3fff, .spread = 0xaaa},
                    .alert = "gamor-3.voc"};
    if (logic == "REE_YEES" || logic == "REE_YEES2")
        return reeYees(logic == "REE_YEES");
    if (logic == "BOSSK")
        return Kind{.actions = kUsualActions,
                    .damage = {.health = 45 * kOne,
                               .drops = Item::kConcussionRifle,
                               .pain = "bossk-3.voc",
                               .death = "bosskdie.voc"},
                    .attack = {.shot = Shot::kConcussion,
                               .shotSound = "concuss5.voc",
                               .spread = 0,
                               .nearest = 10 * kOne,
                               .farthest = 100 * kOne},
                    .chase = {.speed = 9 * kOne, .turnSpeed = kSharpTurn},
                    .alert = "bossk-1.voc"};
    if (logic == "INT_DROID")
        return Kind{.actions = kIntDroidActions,
                    .damage = {.health = 45 * kOne, .drops = Item::kPower, .stops = false, .death = "ex-small.voc"},
                    .attack = {.hits = true,
                               .shot = Shot::kProbeFire,
                               .shotSound = "probfir1.voc",
                               .hitSound = "intstun.voc",
                               .reach = 30 * kOne,
                               .harm = 5 * kOne,
                               .muzzle = 0x2666},
                    .chase = {.speed = 6 * kOne},
                    .climb = Climb::Nature{13 * kOne, 10 * kOne, kSharpTurn, 0x1b4},
                    .alert = "intalert.voc",
                    .view = kAllAbout,
                    .flies = true};
    if (logic == "PROBE_DROID")
        return Kind{.actions = kPlainActions,
                    .damage = {.health = 45 * kOne,
                               .drops = Item::kPower,
                               .stops = false,
                               .blast = Blast::kGenerator,
                               .death = "probalm.voc"},
                    .attack = {.shotSound = "probfir1.voc", .muzzle = -0x88000},
                    .chase = {.speed = 6 * kOne},
                    .climb = Climb::Nature{13 * kOne, 2 * kOne, kSharpTurn, 0x1b4},
                    .alert = "probe-1.voc",
                    .view = kAllAbout,
                    .flies = true};
    if (logic == "REMOTE")
        return Kind{
            .actions = kRemoteActions,
            .damage = {.health = 9 * kOne, .death = "ex-tiny1.voc"},
            .attack = {.shot = Shot::kRemote, .shotSound = "probfir1.voc", .farthest = 50 * kOne, .muzzle = kOne / 4},
            .chase = {.speed = 15 * kOne, .turnSpeed = kSharpTurn, .wait = 0x6d, .distance = 9 * kOne},
            .climb = Climb::Nature{13 * kOne, 10 * kOne, kSharpTurn, 0x123},
            .turnAbout = kSharpTurn,
            .view = kAllAbout,
            .flies = true};
    return std::nullopt;
}

constexpr const char *kOfficers[] = {"ranofc02.voc", "ranofc04.voc", "ranofc05.voc", "ranofc06.voc"};
constexpr const char *kTroopers[] = {"ransto01.voc", "ransto02.voc", "ransto03.voc", "ransto04.voc",
                                     "ransto05.voc", "ransto06.voc", "ransto07.voc", "ransto08.voc"};
constexpr uint32_t kBetweenAlerts = 0x123;
constexpr Fixed kNear = 20 * kOne; // that one sees the player from, whichever way it looks
constexpr Fixed kAlertHeard = 150 * kOne;

constexpr int kRemoteTurns = 0x123;
constexpr Drive::Body kFlier{.drop = 200 * kOne, .isOnGround = false, .falls = false, .slides = true};

void build(Actor &actor, const Kind &kind, const Arms &arms) {
    actor.voice = kind.voice;
    actor.alert = kind.alert;
    actor.view = kind.view;
    actor.drive = std::make_unique<Drive>(actor.stage, actor.number);
    if (kind.flies)
        actor.drive->body = kFlier;
    actor.takeOn(std::make_unique<Damage>(actor, arms, kind.damage));
    actor.takeOn(std::make_unique<Attack>(actor, arms, kind.attack));
    actor.takeOn(std::make_unique<Chase>(actor, kind.chase));
    if (kind.turnAbout != 0)
        actor.takeOn(std::make_unique<TurnAbout>(actor, kind.turnAbout, kRemoteTurns));
    if (kind.climb)
        actor.takeOn(std::make_unique<Climb>(actor, *kind.climb));
    actor.sleep();
}

void buildSewerCreature(Actor &actor) {
    actor.alert = "creatur1.voc";
    actor.view = kAllAbout;
    actor.drive = std::make_unique<Drive>(actor.stage, actor.number);
    actor.drive->body = {.step = 0, .drop = 0, .falls = false};
    actor.object().type &= ~SceneObject::kSmart;
    actor.object().isHidden = true;
    actor.takeOn(std::make_unique<SewerDamage>(actor, 36 * kOne, "creathrt.voc", "creatdie.voc"));
    actor.takeOn(std::make_unique<SewerAttack>(
        actor, SewerAttack::Nature{.sound = "creatur2.voc", .reach = 13 * kOne, .harm = 20 * kOne}));
    actor.takeOn(
        std::make_unique<Chase>(actor, Chase::Nature{.speed = 18 * kOne, .turnSpeed = kSharpTurn, .wait = 0x48}));
    actor.sleep();
}

void buildBarrel(Actor &actor, const Arms &arms, Fixed health) {
    actor.wakes = actor.isAsleep = false;
    actor.drive = std::make_unique<Drive>(actor.stage, actor.number);
    actor.drive->stay();
    actor.takeOn(std::make_unique<Barrel>(actor, arms, health));
}

} // namespace

bool Actors::make(int object) {
    const std::string &logic = _stage.object(object).logic;
    const auto actor = [&](const Actions &actions) -> Actor & { return _actors.emplace_back(_stage, object, actions); };
    if (const std::optional<Kind> kind = kindOf(logic)) {
        build(actor(kind->actions), *kind, _arms);
        if (logic == "REMOTE")
            _stage.object(object).type &= ~SceneObject::kSmart;
    } else if (logic == "SEWER1") {
        buildSewerCreature(actor(kSewerActions));
    } else if (logic == "BARREL") {
        buildBarrel(actor(kBarrelActions), _arms, 11 * kOne);
    } else if (logic == "SCENERY") {
        Actor &scenery = actor(kSceneryActions);
        scenery.wakes = scenery.isAsleep = false;
        scenery.takeOn(std::make_unique<Fragile>(scenery, kOne));
    } else {
        return false;
    }
    return true;
}

void Actors::makeAwake(int object, uint32_t sleepsAt) {
    if (make(object))
        _actors.back().stayAwake(sleepsAt);
}

void Actors::makeMine(int object) {
    buildBarrel(_actors.emplace_back(_stage, object, kBarrelActions), _arms, 20 * kOne);
}

void Actors::forget(int object) {
    for (Actor &actor : _actors)
        if (actor.number == object)
            actor.forget();
}

void Actors::run() {
    const bool isStill = _stage.state.cheats.isStill;
    if (!_turns.begin(_stage.clock, isStill))
        return;
    for (auto next = _actors.begin(); next != _actors.end();) {
        Actor &actor = *next;
        if (actor.isGone()) {
            next = _actors.erase(next);
            continue;
        }
        if (actor.isAsleep && actor.wakes)
            lookAbout(actor);
        else
            actor.run();
        next = actor.isGone() ? _actors.erase(next) : std::next(next);
    }
    _turns.end(_stage.clock, isStill);
}

void Actors::lookAbout(Actor &actor) {
    if (actor.nextLook >= _stage.clock)
        return;
    actor.look();
    if (!Actor::notices(_stage, actor.number, actor.view, kNear))
        return;
    tell(actor.number, {});
    _stage.fight.warm(_stage.clock);
    const SceneObject &object = actor.object();
    _stage.alarm({object.sector, object.place, kAlertHeard}, actor.number);
}

bool Actors::tell(int object, const Notice &notice) {
    const auto told = std::ranges::find_if(
        _actors, [object](const Actor &actor) { return actor.number == object && !actor.isGone(); });
    if (told == _actors.end())
        return false;
    const bool wasAsleep = told->isAsleep;
    told->heed(notice);
    const bool isNoise = notice.kind == Notice::Kind::kNoise;
    if (wasAsleep && (isNoise || notice.kind == Notice::Kind::kHit || notice.kind == Notice::Kind::kBlast))
        _stage.fight.warm(_stage.clock);
    if (isNoise)
        wake(*told);
    return true;
}

void Actors::wake(Actor &actor) {
    if (!actor.isAsleep || !actor.wakes)
        return;
    actor.isAsleep = false;
    if (_stage.clock <= _nextAlert)
        return;
    _nextAlert = _stage.clock + kBetweenAlerts;
    const char *sound = actor.alert;
    if (actor.voice == Actor::Voice::kOfficer)
        sound = kOfficers[_officer++ % std::size(kOfficers)];
    else if (actor.voice == Actor::Voice::kTrooper)
        sound = kTroopers[_trooper++ % std::size(kTroopers)];
    actor.alertPlaying = sound ? _stage.host.playSoundAt(sound, actor.object().place, false) : 0;
}

} // namespace reluva::jedi
