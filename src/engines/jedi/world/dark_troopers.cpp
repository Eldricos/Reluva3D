// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/dark_troopers.h"

#include <utility>

namespace reluva::jedi {

namespace {

constexpr int kWalk = 0;
constexpr int kStrike = 1;
constexpr int kLower = 6;
constexpr int kAim = 11;
constexpr int kAimed = 12;
constexpr int kFlinchAction = 12;
constexpr int kFlight = 13; // for the first phase, throwing back

constexpr int kTurnSpeed = 0x3000;
constexpr int kFirstAside = 0x10e3; // 95 degrees
constexpr int kNextAside = 0x1000;
constexpr Fixed kFarDrop = 9999 * kOne;

} // namespace

SwordTrooper::SwordTrooper(Stage &stage, const Arms &arms, int number) : Hunter(stage, arms, number, 180 * kOne) {
    course().speed = 30 * kOne;
    course().turnSpeed = kTurnSpeed;
    begin(5, false);
}

std::optional<int> SwordTrooper::heed(const Notice &notice) {
    Notice felt = notice;
    if (notice.kind == Notice::Kind::kBlast && notice.isDetonator)
        felt.harm = Fixed(uint32_t(notice.harm) >> 1);
    return Hunter::heed(felt);
}

Task SwordTrooper::act() {
    switch (_state) {
    case kChasing:
        co_await chase();
        break;
    case kDodging:
        co_await dodge();
        break;
    case kSlashing:
        co_await slash();
        break;
    case kDying:
        beginFall("phase1c.voc");
        co_await endure();
        co_await settle();
        _isAlive = false;
        announceDeath();
        break;
    case kSearching:
        co_await search();
        break;
    default:
        co_await sleep();
    }
}

// 0x3d098, 0x3d3ec
Task SwordTrooper::suffer() {
    if (!_isTold)
        co_return;
    const bool isBlast = _notice.kind == Notice::Kind::kBlast;
    if (!isBlast && happens(70)) {
        co_await throwBack();
        co_return;
    }
    const bool isDead = lose(_notice.harm, kDying);
    if (isBlast)
        beThrown(isDead ? 1 : 2);
    if (isDead) {
        _isTold = !isBlast; // so that what it was at waits once more
        co_return;
    }
    cry("phase1b.voc");
    if (happens(20))
        co_await holdStill(kFlinchAction);
}

Task SwordTrooper::throwBack() {
    // The original's slip: it's off by what the shot looked, not where it came from.
    _thrownBack = _notice.yaw + kQuarterTurn;
    _stage.host.stopSound(_reflecting);
    _reflecting = play("bigrefl1.voc");
    co_await holdStill(kFlight);
}

Task SwordTrooper::holdStill(int action) {
    course().stays = true;
    const Playing before = _playing;
    begin(action, true);
    do {
        co_await rest(0);
        if (_isTold)
            _health = subtract(_health, _notice.harm);
    } while (!_playing.isOver || _isTold);
    begin(before.action, before.isOnce);
    course().stays = false;
    _isTold = true;
}

// 0x3c1a4
Task SwordTrooper::sleep() {
    while (_state == kAsleep) {
        co_await doze(kChasing);
        if (_state == kAsleep && sees()) {
            play("phase1a.voc");
            _state = kChasing;
        }
    }
}

constexpr Fixed kSwordReach = 15 * kOne;

// 0x3c3f0
Task SwordTrooper::chase() {
    begin(kWalk, false);
    uint32_t lastAside = 0;
    while (_state == kChasing) {
        co_await pause(0);
        if (_state != kChasing)
            break;
        if (!_stage.state.dead) {
            if (!sees())
                _state = kSearching;
            else if (distanceToPlayer() <= kSwordReach && isFacing())
                _state = kSlashing;
        }
        if (_state != kChasing)
            break;
        course().stays = false;
        if (_drive.isBlocked(course()))
            _drive.turnAside(course(), lastAside);
        else
            charge(kTurnSpeed, 30 * kOne);
    }
    _playing.isOver = true;
}

// 0x3ccac
Task SwordTrooper::dodge() {
    constexpr Fixed kFar = 25 * kOne;
    begin(kWalk, false);
    bool isBack = (_stage.clock & 1) == 0;
    circle(isBack, kSwordReach, kFirstAside);
    while (_state == kDodging) {
        co_await pause(0);
        if (_state != kDodging)
            break;
        if (_drive.hitAnything() || _stage.state.dead || !sees() || flatDistanceToPlayer() > kFar) {
            _state = kChasing;
        } else if (course().isMet(object())) {
            if (happens(70)) {
                _state = kSlashing;
                course().yaw = angleToPlayer();
            } else {
                if (happens(10))
                    isBack = !isBack;
                circle(isBack, kSwordReach, kNextAside);
            }
        }
    }
    _playing.isOver = true;
}

// 0x3ca70
Task SwordTrooper::slash() {
    course().stays = true;
    while (_state == kSlashing) {
        co_await pause(0);
        if (_state != kSlashing)
            break;
        begin(kStrike, true);
        co_await pauseTillPlayed();
        play("sword-1.voc");
        if (distanceToPlayer() <= kSwordReach) {
            hitPlayer();
            _state = kDodging;
        } else {
            _state = kChasing;
        }
    }
}

// 0x3c74c
Task SwordTrooper::search() {
    begin(kWalk, false);
    course().stays = false;
    Search search = newSearch(0x48, 0x48d);
    while (_state == kSearching) {
        co_await pause(0);
        if (_state != kSearching || _stage.state.dead)
            continue;
        if (sees()) {
            _state = kChasing;
            break;
        }
        goOn(search);
    }
    _playing.isOver = true;
}

const FlyingTrooper::Nature FlyingTrooper::kSecondPhase = {.health = 350 * kOne,
                                                           .speed = 15 * kOne,
                                                           .flightSpeed = 60 * kOne,
                                                           .sleeps = 5,
                                                           .flinches = 12,
                                                           .lastRising = 2,
                                                           .flying = 3,
                                                           .landing = 4,
                                                           .hasSeekers = false,
                                                           .alert = "phase2a.voc",
                                                           .pain = "phase2b.voc",
                                                           .death = "phase2c.voc"};
const FlyingTrooper::Nature FlyingTrooper::kThirdPhase = {.health = 750 * kOne,
                                                          .speed = 25 * kOne,
                                                          .flightSpeed = 70 * kOne,
                                                          .sleeps = 3,
                                                          .flinches = 10,
                                                          .lastRising = 1,
                                                          .flying = 2,
                                                          .landing = 3,
                                                          .hasSeekers = true,
                                                          .alert = "phase3a.voc",
                                                          .pain = "phase3b.voc",
                                                          .death = "phase3c.voc"};

FlyingTrooper::FlyingTrooper(Stage &stage, const Arms &arms, int number, const Nature &nature)
    : Hunter(stage, arms, number, nature.health), _nature(nature) {
    _drive.body.drop = kFarDrop;
    _drive.body.slides = true;
    course().speed = nature.speed;
    course().rise = 10 * kOne;
    course().turnSpeed = kTurnSpeed;
    begin(nature.sleeps, false);
}

Task FlyingTrooper::act() {
    switch (_state) {
    case kAttacking:
        co_await attack();
        break;
    case kStrafing:
        co_await strafe();
        break;
    case kFiringRockets:
        co_await (_nature.hasSeekers ? fireSeekers() : fireRockets());
        break;
    case kFiringPlasma:
        co_await firePlasma();
        break;
    case kDying:
        co_await die();
        break;
    case kSearching:
        co_await search();
        break;
    default:
        co_await sleep();
    }
}

// 0x3ef5c, 0x3f0d4
Task FlyingTrooper::suffer() {
    if (!_isTold)
        co_return;
    const bool isBlast = _notice.kind == Notice::Kind::kBlast;
    const bool isDead = lose(_notice.harm, kDying);
    if (isBlast)
        beThrown(isDead ? 1 : 2);
    if (isDead) {
        _isTold = !isBlast; // so that what it was at waits once more
        co_return;
    }
    cry(_nature.pain);
    if (!happens(10))
        co_return;
    course().stays = true;
    co_await stagger(_nature.flinches);
    course().stays = false;
}

// 0x3dc40
Task FlyingTrooper::sleep() {
    while (_state == kAsleep) {
        co_await doze(kAttacking);
        if (_state == kAsleep && sees()) {
            play(_nature.alert);
            _state = kAttacking;
        }
    }
}

void FlyingTrooper::stand() {
    _drive.body.isOnGround = _drive.body.falls = true;
}

void FlyingTrooper::beginFlight(int first, int last, bool isOnce) {
    begin(kFlight, isOnce);
    _playing.first = first;
    _playing.frames = last - first + 1;
}

Task FlyingTrooper::takeOff() {
    _engine = play("rocket-1.voc");
    beginFlight(0, _nature.lastRising, true);
    co_await pauseTillPlayed();
    beginFlight(_nature.flying, _nature.flying, true);
    course().speed = _nature.flightSpeed;
    _drive.body.drop = kFarDrop;
    _drive.body.isOnGround = _drive.body.falls = false;
}

Task FlyingTrooper::land() {
    beginFlight(_nature.landing, _nature.landing, true);
    co_await pauseTillPlayed();
    course().speed = _nature.speed;
    stand();
    _drive.body.drop = kFarDrop;
    course().climbs = false;
    _stage.host.stopSound(_engine);
}

void FlyingTrooper::chooseWeapon() {
    _state = happens(40) ? kFiringRockets : kFiringPlasma;
}

bool FlyingTrooper::isInRange() const {
    constexpr Fixed kFarthest = 100 * kOne;
    const Vector3 way = object().place - player().place;
    const Fixed squares = add(add(multiply(way.x, way.x), multiply(way.y, way.y)), multiply(way.z, way.z));
    return squareRoot(squares) <= kFarthest;
}

// 0x3dd70
Task FlyingTrooper::attack() {
    constexpr Fixed kAbovePlayer = 2 * kOne;
    uint32_t lastAside = 0;
    course().stays = false;
    const bool isFlying = happens(40);
    if (isFlying) {
        co_await takeOff();
    } else {
        course().speed = _nature.speed;
        stand();
        begin(kWalk, false);
    }
    while (_state == kAttacking) {
        co_await pause(0);
        if (_state != kAttacking)
            break;
        if (happens(10) && !_stage.state.dead) {
            if (!sees()) {
                _stage.host.stopSound(_engine);
                _state = kSearching;
            } else if (isInRange() && isFacing()) {
                chooseWeapon();
                if (isFlying)
                    co_await land();
            }
        }
        if (_state != kAttacking)
            break;
        course().stays = false;
        if (_drive.isBlocked(course())) {
            _drive.turnAside(course(), lastAside);
            continue;
        }
        charge(kTurnSpeed, _nature.speed);
        if (isFlying) {
            course().place.y = subtract(player().place.y, kAbovePlayer);
            course().climbs = true;
        }
    }
    _playing.isOver = true;
}

// 0x3ea20
Task FlyingTrooper::strafe() {
    constexpr Fixed kDistance = 100 * kOne;
    constexpr Fixed kFar = 20 * kOne;
    begin(kWalk, false);
    bool isBack = (_stage.clock & 1) == 0;
    circle(isBack, kDistance, kFirstAside);
    while (_state == kStrafing) {
        co_await pause(0);
        if (_state != kStrafing)
            break;
        if (_drive.hitAnything() || _stage.state.dead || !sees() || flatDistanceToPlayer() > kFar) {
            _state = kAttacking;
        } else if (course().isMet(object())) {
            if (happens(10)) {
                chooseWeapon();
                course().yaw = angleToPlayer();
            } else {
                if (happens(10))
                    isBack = !isBack;
                circle(isBack, kDistance, kNextAside);
            }
        }
    }
    _playing.isOver = true;
}

Shots::Flying &FlyingTrooper::fire(int kind, Fixed muzzle) {
    Vector3 from = object().place;
    from.y = subtract(from.y, muzzle);
    Shots::Flying &shot = _arms.shots.make(kind, object().sector, from);
    shot.from = shot.by = shot.ignored = number();
    return shot;
}

constexpr const char *kMissileSound = "missile1.voc";
constexpr Fixed kMuzzle = 9 * kOne;

// 0x3e6a8
Task FlyingTrooper::fireRockets() {
    course().goes = false;
    stand();
    while (_state == kFiringRockets) {
        co_await pause(0);
        if (_state != kFiringRockets)
            break;
        begin(kStrike, true);
        co_await pauseTillPlayed();
        object().shines = true;
        play(kMissileSound);
        Shots::Flying &shot = fire(Shot::kMissile, kMuzzle);
        _stage.object(shot.object).yaw = angleToPlayer();
        _arms.shots.aimAt(shot, {_stage.eye.x, add(_stage.eye.y, kOne), _stage.eye.z});
        begin(kLower, true);
        co_await pauseTillPlayed();
        object().shines = false;
        _state = kStrafing;
    }
}

// 0x40458
Task FlyingTrooper::fireSeekers() {
    constexpr int kFan[] = {-0x8e3, -0x555, -0x1c7, 0x1c7, 0x555, 0x8e3}; // 10, 30 and 50 degrees each way
    constexpr Fixed kShoulders = 11 * kOne;
    course().goes = false;
    stand();
    while (_state == kFiringRockets) {
        co_await pause(0);
        if (_state != kFiringRockets)
            break;
        begin(kAim, true);
        co_await pauseTillPlayed();
        object().shines = true;
        play(kMissileSound);
        for (const int aside : kFan) {
            Shots::Flying &shot = fire(Shot::kSeeker, kShoulders);
            const int yaw = int16_t(course().yaw + aside);
            _stage.object(shot.object).yaw = yaw;
            _arms.shots.aim(shot, 0, yaw);
        }
        begin(kAimed, true);
        co_await pauseTillPlayed();
        object().shines = false;
        _state = kStrafing;
    }
}

// 0x3e938
Task FlyingTrooper::firePlasma() {
    constexpr uint32_t kBetween = 0x1d;
    constexpr int kMostShots = 20;
    course().goes = false;
    stand();
    begin(kStrike, true);
    co_await pauseTillPlayed();
    int left = _stage.dice.upTo(kMostShots) + 1;
    object().shines = true;
    course().stays = true;
    while (_state == kFiringPlasma) {
        co_await pause(kBetween);
        if (_state != kFiringPlasma)
            break;
        play("plasma4.voc");
        Shots::Flying &shot = fire(Shot::kCannon, kMuzzle);
        _stage.object(shot.object).yaw = course().yaw;
        _arms.shots.aimAhead(shot);
        if (--left == 0)
            _state = kStrafing;
    }
    begin(kLower, true);
    co_await pauseTillPlayed();
    object().shines = false;
}

// 0x3e388
Task FlyingTrooper::search() {
    begin(kFlight, false);
    course().speed = 30 * kOne;
    course().stays = false;
    _drive.body.isOnGround = _drive.body.falls = false;
    Search search = newSearch(0x24, 0x246);
    bool wasBlocked = false;
    while (_state == kSearching || wasBlocked) {
        co_await pause(0);
        if (_stage.state.dead)
            continue;
        if (sees())
            _state = kAttacking;
        wasBlocked = goOn(search);
    }
    _playing.isOver = true;
}

// 0x3f2fc, 0x40fe0
Task FlyingTrooper::die() {
    _stage.host.stopSound(_engine);
    beginFall(_nature.death);
    stand();
    co_await endure();
    co_await settle();
    if (!isInWater() && !_nature.hasSeekers)
        dropItems();
    _isAlive = false;
    announceDeath();
}

void FlyingTrooper::dropItems() {
    constexpr Fixed kAside = 3 * kOne;
    const auto drop = [&](int kind, const Vector3 &by) {
        const int item = _arms.items.make(kind);
        SceneObject &dropped = _stage.object(item);
        dropped.place = object().place;
        _stage.machinery.enterSector(item, object().sector);
        Machinery::Push push;
        push.object = item;
        push.by = by;
        push.step = push.room = kOne;
        push.radius = dropped.radius;
        _stage.machinery.pushObject(push);
        const SceneSector &sector = _stage.scene.sectors[size_t(dropped.sector)];
        dropped.place.y = sector.floorHeight;
        if (sector.secondHeight > 0)
            _arms.items.remove(item);
    };
    drop(Item::kPlasma, {kAside, 0, kAside});
    drop(Item::kMissiles, {0, kAside, kAside});
}

} // namespace reluva::jedi
