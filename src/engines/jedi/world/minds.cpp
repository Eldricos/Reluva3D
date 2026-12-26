// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/minds.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace reluva::jedi {

namespace {

constexpr uint32_t kFaraway = 0x1111; // half a minute
constexpr uint32_t kAwake = 0xaaaf;   // five minutes without the player, and it sleeps
constexpr uint32_t kAwakeAtFirst = 0x4446;
constexpr int kAngleMask = kFullTurn - 1;

Fixed distanceBetween(const SceneObject &a, const SceneObject &b) {
    return roughDistance(subtract(a.place.x, b.place.x), subtract(a.place.z, b.place.z));
}

const SceneObject &playerOf(const Stage &stage) {
    return stage.object(stage.state.object);
}

/** How a blast throws one that's hurt by it. */
Vector3 thrownBy(const Notice &notice, const SceneObject &object) {
    const Vector3 head{object.place.x, subtract(object.place.y, object.height), object.place.z};
    const Vector3 way = outward(head - notice.center);
    return {multiply(notice.force, way.x), multiply(notice.force, way.y), multiply(notice.force, way.z)};
}

void playAt(Stage &stage, const char *sound, const SceneObject &object) {
    if (sound)
        stage.host.playSoundAt(sound, object.place, false);
}

/** Cries out, after what it has cried out already. @return The sound's number. */
int cry(Stage &stage, const char *sound, const SceneObject &object, int before) {
    if (before != 0)
        stage.host.stopSound(before);
    return sound ? stage.host.playSoundAt(sound, object.place, false) : 0;
}

/** Has it look at the player from where it is. */
void face(Course &course, const SceneObject &object, const Vector3 &eye) {
    course.place.x = object.place.x;
    course.place.z = object.place.z;
    course.yaw = angleOf(subtract(eye.x, object.place.x), subtract(eye.z, object.place.z));
    course.pitch = object.pitch;
    course.roll = object.roll;
    course.goes = course.turns = true;
}

/** What's left where one died: its sprite, in one of its actions. */
SceneObject remainsOf(const SceneObject &object, int action) {
    SceneObject remains;
    remains.kind = object.kind;
    remains.data = object.data;
    remains.place = object.place;
    remains.action = action;
    return remains;
}

void finish(Actor &actor, const char *sound) {
    if (actor.drive)
        actor.drive->body.falls = true;
    if (actor.alertPlaying != 0)
        actor.stage.host.stopSound(actor.alertPlaying);
    playAt(actor.stage, sound, actor.object());
}

} // namespace

Chase::Chase(Actor &actor, const Nature &nature) : Part(actor), _nature(nature) {
    _course.speed = nature.speed;
    _course.rise = nature.rise;
    _course.turnSpeed = nature.turnSpeed;
}

uint32_t Chase::run() {
    if (_isGoing)
        goOn();
    else
        chooseWay();
    _actor.show(_playing);
    _actor.drive->take(_course);
    return 0;
}

void Chase::goOn() {
    const uint32_t clock = _actor.stage.clock;
    const bool isThere = _course.isMet(_actor.object());
    if (clock > _until || isThere) {
        if (isThere)
            _isLostUntil = kNever;
        _isGoing = false;
        return;
    }
    if (!_actor.sees) {
        _isLostUntil = clock + kFaraway;
    } else if (_isLostUntil != kNever) {
        _until = 0;
        _isLostUntil = kNever;
        _wait = _nature.wait;
    }
    if (!_actor.drive->isBlocked(_course))
        return;
    _actor.drive->turnAside(_course, _lastAside);
    if (_actor.sees)
        return;
    // Out of sight, it goes on longer each time that something stops it.
    constexpr uint32_t kLonger = 0xda;
    constexpr uint32_t kLongest = 0x5b0;
    constexpr uint32_t kFromAnew = 0x123;
    _wait += kLonger;
    if (_wait > kLongest)
        _wait = kFromAnew;
    _until = clock + _wait;
}

void Chase::chooseWay() {
    Stage &stage = _actor.stage;
    const SceneObject &object = _actor.object();
    const bool knowsWhere = _isLostUntil >= stage.clock;
    const Level::Vertex target = knowsWhere ? Level::Vertex{stage.eye.x, stage.eye.z} : _actor.lastSeen;
    const Fixed distance =
        _actor.sees ? _nature.distance : std::abs(subtract(playerOf(stage).place.x, object.place.x)) / 4;
    int angle = angleOf(subtract(object.place.x, target.x), subtract(object.place.z, target.z));
    if (_nature.spread != 0)
        angle += stage.dice.about(fromWhole(_nature.spread)) >> 16;
    _course.place.x = add(target.x, multiply(distance, sine(angle)));
    _course.place.z = add(target.z, multiply(distance, cosine(angle)));
    _course.yaw = angleOf(subtract(_course.place.x, object.place.x), subtract(_course.place.z, object.place.z));
    _course.pitch = _course.roll = 0;
    _course.goes = _course.turns = true;
    _course.climbs = false;
    if (!std::exchange(_actor.walks, true))
        _actor.begin(_playing, Doing::kWalk);
    _isGoing = true;
    _until = stage.clock + _wait;
    if ((object.type & SceneObject::kFlier) && !_actor.isAsleep)
        playAt(stage, "remote-2.voc", object);
}

Attack::Attack(Actor &actor, const Arms &arms, const Nature &nature)
    : Part(actor), _arms(arms), _nature(nature), _wait(nature.wait), _asleepAt(actor.stage.clock + kAwakeAtFirst) {
    _playing.isOnce = _playing.isOver = true;
    if (_nature.muzzle == 0)
        _nature.muzzle = -(actor.object().height / 2 + kOne);
}

uint32_t Attack::heed(const Notice &notice) {
    if (notice.kind == Notice::Kind::kNoise)
        _asleepAt = _actor.stage.clock + kAwake;
    return _actor.isAsleep ? _wait : kNever;
}

uint32_t Attack::run() {
    switch (_state) {
    case State::kRest:
        if (_playing.isOver)
            return rest();
        break;
    case State::kLook:
        if (!look())
            return _wait;
        break;
    case State::kHit:
        if (!_playing.isOver)
            break;
        if (_nature.hits)
            hit();
        else
            shoot(false);
        break;
    case State::kThrow:
        if (_playing.isOver)
            shoot(true);
        break;
    case State::kEndHit:
    case State::kEndThrow:
        _actor.begin(_playing, _state == State::kEndHit ? Doing::kEndAttack : Doing::kEndThrow);
        _state = State::kRest;
        break;
    }
    _actor.show(_playing);
    _actor.drive->take(_course);
    return _wait;
}

uint32_t Attack::rest() {
    Stage &stage = _actor.stage;
    _actor.object().shines = false;
    const uint32_t longer = uint32_t(stage.dice.upTo(int(_wait)));
    _state = State::kLook;
    if (stage.clock > _nextNarrower) {
        constexpr Fixed kNarrower = 2 * kOne; // a second, if it shot all the time
        constexpr Fixed kLeast = 9 * kOne;
        constexpr uint32_t kBetween = 0x91;
        if (_nature.spread != 0)
            _nature.spread = std::max(subtract(_nature.spread, stage.eachSecond(kNarrower)), kLeast);
        _nextNarrower = _nature.spread != 0 ? stage.clock + kBetween : kNever;
    }
    _course.goes = _course.climbs = _course.turns = false;
    return stage.clock + longer;
}

bool Attack::look() {
    Stage &stage = _actor.stage;
    const SceneObject &object = _actor.object();
    const SceneObject &player = playerOf(stage);
    stage.fight.keepWarm(stage.clock);
    _state = State::kRest;
    if (stage.state.dead && stage.clock >= stage.state.leftAloneAt) {
        _playing.isOver = true;
        return false;
    }
    _actor.sees = _actor.seesPlayer();
    _playing.isOver = true;
    if (!_actor.sees) {
        if (stage.clock > _asleepAt) {
            _wait = _nature.waitUnseen;
            _actor.sleep();
        }
        return false;
    }
    _actor.lastSeen = {stage.eye.x, stage.eye.z};
    _asleepAt = stage.clock + kAwake;

    constexpr int kSteepest = 0x8e3; // 50 degrees
    Fixed distance = distanceBetween(player, object);
    const Fixed higher = std::abs(subtract(subtract(object.place.y, object.height), stage.eye.y));
    if (angleOf(higher, distance) >= kSteepest)
        return false;
    distance = add(distance, std::abs(subtract(player.place.y, object.place.y)));
    if (distance > _nature.farthest)
        return false;
    const bool isInReach = _nature.hits && distance <= _nature.reach;
    if (!isInReach && (distance < _nature.nearest || !_nature.shoots))
        return false;
    // One that has a hand to hit with throws what it shoots.
    const bool isThrow = _nature.hits && !isInReach;
    _state = isThrow ? State::kThrow : State::kHit;
    _wait = isInReach ? _nature.waitAfterHit : _nature.waitAfterShot;
    _actor.begin(_playing, isThrow ? Doing::kThrow : Doing::kAttack);
    face(_course, object, stage.eye);
    return true;
}

void Attack::hit() {
    _state = State::kEndHit;
    Stage &stage = _actor.stage;
    SceneObject &object = _actor.object();
    const SceneObject &player = playerOf(stage);
    const Fixed higher = std::abs(subtract(object.place.y, player.place.y));
    if (add(distanceBetween(player, object), higher) >= _nature.reach)
        return;
    playAt(stage, _nature.hitSound, object);
    Notice blow;
    blow.kind = Notice::Kind::kBlow;
    blow.harm = _nature.harm;
    stage.tell(stage.state.object, blow);
    object.shines = object.shines || _nature.shinesAsItHits;
}

void Attack::shoot(bool isThrown) {
    _state = isThrown ? State::kEndThrow : State::kEndHit;
    Stage &stage = _actor.stage;
    SceneObject &object = _actor.object();
    object.shines = object.shines || _nature.shinesAsItShoots;
    const Vector3 from{object.place.x, add(object.place.y, _nature.muzzle), object.place.z};
    Shots::Flying &shot = _arms.shots.make(_nature.shot, object.sector, from);
    playAt(stage, _nature.shotSound, object);
    shot.by = shot.ignored = _actor.number;
    stage.object(shot.object).yaw = object.yaw;
    const Vector3 target{stage.eye.x, add(stage.eye.y, kOne), stage.eye.z};
    if (isThrown && _nature.shot == Shot::kDetonator) {
        shot.bounces = 0;
        shot.until = kNever;
        const SceneObject &player = playerOf(stage);
        _arms.shots.lob(shot, {player.place.x, target.y, player.place.z});
        return;
    }
    _arms.shots.aimAt(shot, target);
    if (_nature.spread == 0)
        return;
    for (Fixed *speed : {&shot.velocity.x, &shot.velocity.y, &shot.velocity.z})
        *speed = add(*speed, stage.dice.about(_nature.spread));
}

Damage::Damage(Actor &actor, const Arms &arms, const Nature &nature)
    : Part(actor), _arms(arms), _nature(nature), _health(nature.health) {
    _playing.isOnce = _playing.isOver = true;
    next = kNever;
}

void Damage::goOn() {
    _actor.show(_playing);
    _actor.drive->take(_course);
}

void Damage::die(Doing doing) {
    finish(_actor, _nature.death);
    _course.stays = true;
    _actor.begin(_playing, doing);
}

uint32_t Damage::heed(const Notice &notice) {
    Fixed harm = notice.harm;
    switch (notice.kind) {
    case Notice::Kind::kHit:
        if (notice.byEnemy)
            harm /= 2;
        break;
    case Notice::Kind::kBlast:
        break;
    case Notice::Kind::kFall:
        harm = _health;
        break;
    default:
        return kNever;
    }
    if (_health > 0) {
        _health = subtract(_health, harm);
        _course.stays = _course.stays || _nature.stops;
        if (notice.kind == Notice::Kind::kFall)
            die(Doing::kDie);
        else if (notice.kind == Notice::Kind::kHit)
            suffer(notice.push, notice.isFist, false);
        else
            suffer(thrownBy(notice, _actor.object()), false, true);
    }
    goOn();
    return 0;
}

void Damage::suffer(Vector3 push, bool isPunched, bool isBlast) {
    if (_health <= 0) {
        _actor.throwBy(isBlast ? push : Vector3{4 * push.x, 2 * push.y, 4 * push.z});
        die(isPunched ? Doing::kDiePunched : Doing::kDie);
        return;
    }
    _actor.throwBy(isBlast ? Vector3{push.x / 2, push.y / 2, push.z / 2} : Vector3{2 * push.x, push.y, 2 * push.z});
    _painPlaying = cry(_actor.stage, _nature.pain, _actor.object(), _painPlaying);
    _actor.begin(_playing, Doing::kFlinch);
}

uint32_t Damage::run() {
    if (_playing.isOver && _health > 0)
        return kNever;
    if (!_playing.isOver || !_actor.drive->isSettled()) {
        goOn();
        return 0;
    }
    const SceneObject &object = _actor.object();
    _arms.blasts.start(_nature.blast, object.sector, object.place, _actor.number);
    if (_actor.stage.scene.sectors[size_t(object.sector)].secondHeight <= 0) {
        if (_nature.drops != Item::kNone)
            dropItem();
        lieDead();
    }
    _actor.leave();
    return 0;
}

void Damage::dropItem() {
    Stage &stage = _actor.stage;
    const SceneObject &object = _actor.object();
    const int item = _arms.items.make(_nature.drops);
    SceneObject &dropped = stage.object(item);
    dropped.place = object.place;
    stage.machinery.enterSector(item, object.sector);
    constexpr Fixed kAside = 2 * kOne;
    Machinery::Push push;
    push.object = item;
    push.by = {kAside, 0, kAside};
    push.step = push.room = kOne;
    push.radius = dropped.radius;
    stage.machinery.pushObject(push);
    const SceneSector &sector = stage.scene.sectors[size_t(dropped.sector)];
    dropped.place.y = sector.gapAt(dropped.place.y).floor;
    if (sector.secondHeight > 0)
        _arms.items.remove(item);
}

void Damage::lieDead() {
    const int action = _actor.actionFor(Doing::kLieDead);
    if (action < 0)
        return;
    Stage &stage = _actor.stage;
    const SceneObject &object = _actor.object();
    const int sector = object.sector;
    SceneObject remains = remainsOf(object, action);
    remains.place.y = std::min(stage.scene.sectors[size_t(sector)].solidFloor(), remains.place.y);
    remains.type = SceneObject::kRemains;
    stage.machinery.enterSector(stage.scene.addObject(std::move(remains)), sector);
}

uint32_t TurnAbout::run() {
    Stage &stage = _actor.stage;
    const SceneObject &object = _actor.object();
    if (_state == State::kRest) {
        _state = State::kChoose;
        return stage.clock + uint32_t(stage.dice.upTo(_wait));
    }
    if (_state == State::kTurn) {
        if (_course.isMet(object))
            _state = State::kRest;
    } else {
        _course.yaw = int(stage.dice.roll() & uint32_t(kAngleMask));
        _course.pitch = object.pitch;
        _course.roll = object.roll;
        _course.turns = true;
        _state = State::kTurn;
    }
    _actor.drive->take(_course);
    return 0;
}

Climb::Climb(Actor &actor, const Nature &nature) : Part(actor), _wait(int(nature.wait)) {
    _course.speed = nature.speed;
    _course.rise = nature.rise;
    _course.turnSpeed = nature.turnSpeed;
}

uint32_t Climb::run() {
    Stage &stage = _actor.stage;
    const SceneObject &object = _actor.object();
    if (_state == State::kRest) {
        _state = State::kChoose;
        return stage.clock + uint32_t(stage.dice.upTo(_wait));
    }
    if (_state == State::kClimb) {
        if (_actor.drive->isBlocked(_course) || _course.isMet(object))
            _state = State::kRest;
    } else if (object.sector == playerOf(stage).sector) {
        // From 3.5 over the player's eyes to 1.5 under them.
        constexpr Fixed kMost = 5 * kOne;
        constexpr Fixed kUnder = 3 * kOne / 2;
        _course.place.y = subtract(stage.eye.y, subtract(stage.dice.upTo(kMost), kUnder));
        _course.climbs = true;
        _state = State::kClimb;
    } else {
        _state = State::kRest;
    }
    _actor.drive->take(_course);
    return 0;
}

SewerAttack::SewerAttack(Actor &actor, const Nature &nature)
    : Part(actor), _nature(nature), _asleepAt(actor.stage.clock + kAwakeAtFirst) {
    _playing.isOnce = _playing.isOver = true;
}

uint32_t SewerAttack::heed(const Notice &notice) {
    if (notice.kind == Notice::Kind::kNoise)
        _asleepAt = _actor.stage.clock + kAwake;
    return _actor.isAsleep ? _wait : kNever;
}

Fixed SewerAttack::distanceToPlayer() const {
    const SceneObject &object = _actor.object();
    const SceneObject &player = playerOf(_actor.stage);
    return add(distanceBetween(player, object), std::abs(subtract(object.place.y, player.place.y)));
}

uint32_t SewerAttack::run() {
    Stage &stage = _actor.stage;
    SceneObject &object = _actor.object();
    const SceneSector &sector = stage.scene.sectors[size_t(object.sector)];
    if (_state == State::kDive && _playing.isOver) {
        object.radius = 0;
        object.isHidden = true;
        _actor.drive->body.isOnGround = true;
        object.place.y = add(sector.floorHeight, sector.secondHeight);
        _course = {};
        _state = State::kLook;
        return stage.clock + uint32_t(stage.dice.upTo(int(_wait)));
    }
    if (_state == State::kLook) {
        stage.fight.keepWarm(stage.clock);
        _actor.sees = _actor.seesPlayer();
        if (!_actor.sees) {
            _playing.isOver = true;
            _state = State::kDive;
            if (stage.clock > _asleepAt) {
                _wait = _nature.wait;
                _actor.sleep();
            }
            return _wait;
        }
        _actor.lastSeen = {stage.eye.x, stage.eye.z};
        _asleepAt = stage.clock + kAwake;
        _actor.drive->body.isOnGround = false;
        object.place.y = sector.floorHeight;
        const bool isInReach = distanceToPlayer() <= _nature.reach;
        if (isInReach)
            face(_course, object, stage.eye);
        _state = isInReach ? State::kHit : State::kDive;
        _wait = isInReach ? _nature.waitAfterHit : _nature.wait;
        _course.stays = true;
        object.radius = 3 * kOne;
        object.isHidden = false;
        _actor.begin(_playing, isInReach ? Doing::kAttack : Doing::kSurface);
    } else if (_state == State::kHit && _playing.isOver) {
        _state = State::kEndHit;
        playAt(stage, _nature.sound, object);
        if (distanceToPlayer() <= _nature.reach) {
            Notice blow;
            blow.kind = Notice::Kind::kBlow;
            blow.harm = _nature.harm;
            stage.tell(stage.state.object, blow);
        }
    } else if (_state == State::kEndHit) {
        _actor.begin(_playing, Doing::kEndAttack);
        _state = State::kDive;
    }
    _actor.show(_playing);
    _actor.drive->take(_course);
    return _wait;
}

SewerDamage::SewerDamage(Actor &actor, Fixed health, const char *pain, const char *death)
    : Part(actor), _health(health), _pain(pain), _death(death) {
    _playing.isOnce = _playing.isOver = true;
    next = kNever;
}

uint32_t SewerDamage::heed(const Notice &notice) {
    if (notice.kind != Notice::Kind::kHit && notice.kind != Notice::Kind::kBlast)
        return kNever;
    SceneObject &object = _actor.object();
    if (_health > 0) {
        _health = subtract(_health, notice.harm);
        if (_health > 0) {
            _painPlaying = cry(_actor.stage, _pain, object, _painPlaying);
            return kNever;
        }
        // It dies one way while it's up to hit, another otherwise.
        const bool isUp =
            object.action == _actor.actionFor(Doing::kAttack) || object.action == _actor.actionFor(Doing::kEndAttack);
        finish(_actor, _death);
        _course.stays = true;
        _actor.begin(_playing, isUp ? Doing::kDiePunched : Doing::kDie);
        object.place.y = _actor.stage.scene.sectors[size_t(object.sector)].floorHeight;
        _actor.drive->body.falls = false;
    }
    _actor.show(_playing);
    _actor.drive->take(_course);
    return 0;
}

uint32_t SewerDamage::run() {
    if (!_playing.isOver) {
        _actor.show(_playing);
        _actor.drive->take(_course);
        return 0;
    }
    if (_health > 0)
        return kNever;
    Stage &stage = _actor.stage;
    if (const int action = _actor.actionFor(Doing::kLieDead); action >= 0) {
        const int sector = _actor.object().sector;
        SceneObject remains = remainsOf(_actor.object(), action);
        remains.height = _actor.object().height;
        remains.place.y = stage.scene.sectors[size_t(sector)].floorHeight;
        remains.type = SceneObject::kRemains;
        stage.machinery.enterSector(stage.scene.addObject(std::move(remains)), sector);
    }
    _actor.leave();
    return 0;
}

Barrel::Barrel(Actor &actor, const Arms &arms, Fixed health) : Part(actor), _arms(arms), _health(health) {
    _playing.isOnce = _playing.isOver = true;
    _course.stays = true;
}

Shots::Flying &Barrel::goOff() {
    SceneObject &object = _actor.object();
    Shots::Flying &shot = _arms.shots.make(Shot::kExploding, object.sector, object.place);
    shot.velocity = {};
    object.shines = true;
    return shot;
}

uint32_t Barrel::heed(const Notice &notice) {
    const bool isBlast = notice.kind == Notice::Kind::kBlast;
    if (!isBlast && notice.kind != Notice::Kind::kHit)
        return kNever;
    if (_playing.isOver && _health > 0) {
        _health = subtract(_health, notice.harm);
        const Vector3 push = isBlast ? thrownBy(notice, _actor.object()) : Vector3();
        if (_health > 0) {
            _actor.throwBy({push.x >> 1, 0, push.z >> 1});
            return kNever;
        }
        goOff();
        if (isBlast) {
            // One more goes off in a moment, a little farther along.
            _actor.throwBy({push.x, 0, push.z});
            Shots::Flying &second = goOff();
            second.endBlast = Blast::kSilent;
            second.until = _actor.stage.clock + 0x24;
            const Vector3 &thrown = _actor.drive->knock;
            Machinery::Push away;
            away.object = second.object;
            away.by = {thrown.x >> 2, 0, thrown.z >> 2};
            away.step = away.room = kOne;
            away.radius = _actor.stage.object(second.object).radius;
            _actor.stage.machinery.pushObject(away);
        }
        _actor.begin(_playing, Doing::kDiePunched);
    }
    _actor.show(_playing);
    _actor.drive->take(_course);
    return 0;
}

uint32_t Barrel::run() {
    if (_playing.isOver) {
        if (_health > 0)
            return kNever;
        _actor.leave();
        return 0;
    }
    _actor.show(_playing);
    _actor.drive->take(_course);
    return 0;
}

Fragile::Fragile(Actor &actor, Fixed health) : Part(actor), _health(health) {
    _playing.isOnce = _playing.isOver = true;
}

uint32_t Fragile::heed(const Notice &notice) {
    if (notice.kind != Notice::Kind::kHit && notice.kind != Notice::Kind::kBlast)
        return kNever;
    if (_playing.isOver && _health > 0) {
        _health = subtract(_health, notice.harm);
        if (_health > 0)
            return kNever;
        _actor.begin(_playing, Doing::kLieDead);
    }
    _actor.show(_playing);
    return 0;
}

uint32_t Fragile::run() {
    if (!_playing.isOver) {
        _actor.show(_playing);
        return 0;
    }
    if (_health > 0)
        return kNever;
    if (const int action = _actor.actionFor(Doing::kLieDead); action >= 0) {
        Stage &stage = _actor.stage;
        const SceneObject &object = _actor.object();
        const int sector = object.sector;
        SceneObject remains = remainsOf(object, action);
        stage.scene.dress(remains, {object.kind, object.data});
        remains.action = action;
        remains.radius = object.radius;
        stage.machinery.enterSector(stage.scene.addObject(std::move(remains)), sector);
    }
    _actor.leave();
    return 0;
}

} // namespace reluva::jedi
