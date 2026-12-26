// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/actor.h"

#include "engines/jedi/world/reach.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace reluva::jedi {

namespace {

constexpr Fixed kGravity = 150 * kOne;
constexpr Fixed kHardest = 160 * kOne; // that one may come down at, a second
constexpr Fixed kStill = 0x1999;       // below it a throw is over
constexpr Fixed kSettled = 5 * kOne;
constexpr int kTurnSpeed = 45;
constexpr int kFullLight = 31;

int limited(int to, int most) {
    return std::clamp(to, -std::abs(most), std::abs(most));
}

} // namespace

bool Course::isMet(const SceneObject &object) const {
    return (!goes || (place.x == object.place.x && place.z == object.place.z)) &&
           (!climbs || place.y == object.place.y) &&
           (!turns || (yaw == object.yaw && pitch == object.pitch && roll == object.roll));
}

Vector3 thrownBy(const Notice &notice, const SceneObject &object) {
    const Vector3 head{object.place.x, subtract(object.place.y, object.height), object.place.z};
    const Vector3 way = outward(head - notice.center);
    return {multiply(notice.force, way.x), multiply(notice.force, way.y), multiply(notice.force, way.z)};
}

Drive::Drive(Stage &stage, int number)
    : _stage(stage), _object(number), _height(stage.object(number).height), _radius(stage.object(number).radius) {
    object().type |= SceneObject::kSmart;
    _course.speed = _course.rise = kOne;
    _course.turnSpeed = kTurnSpeed;
}

void Drive::take(const Course &course) {
    _course.stays = course.stays;
    if (course.stays)
        return;
    if (course.goes) {
        _course.place.x = course.place.x;
        _course.place.z = course.place.z;
        _course.speed = course.speed;
        _course.goes = true;
    }
    if (course.climbs) {
        _course.place.y = course.place.y;
        _course.rise = course.rise;
        _course.climbs = true;
    }
    if (course.turns) {
        _course.pitch = course.pitch;
        _course.yaw = course.yaw;
        _course.roll = course.roll;
        _course.turnSpeed = course.turnSpeed;
        _course.turns = true;
    }
}

bool Drive::fall() {
    bool isTooHard = false;
    _thrown = {_stage.eachSecond(knock.x), _stage.eachSecond(knock.y), _stage.eachSecond(knock.z)};
    Fixed left = kOne - 2 * _stage.seconds;
    if (body.falls) {
        const Fixed y = object().place.y;
        const SceneSector::Gap gap = _stage.scene.sectors[size_t(object().sector)].gapAt(y);
        if (gap.floor > y)
            knock.y = add(knock.y, _stage.eachSecond(kGravity));
        const bool bumps = knock.y < 0 && add(gap.ceiling, _height) >= y;
        const bool lands = knock.y >= 0 && gap.floor <= y;
        if (bumps || lands) {
            isTooHard = knock.y > kHardest;
            knock.y = 0;
        } else {
            left = kOne - _stage.seconds / 2;
        }
    } else {
        knock.y = multiply(knock.y, left);
    }
    knock.x = multiply(knock.x, left);
    knock.z = multiply(knock.z, left);
    for (Fixed *by : {&knock.x, &knock.y, &knock.z})
        if (std::abs(*by) < kStill)
            *by = 0;
    return isTooHard;
}

void Drive::run() {
    _wall = {};
    if (_course.turns)
        turn();
    if (_course.goes || _course.climbs || (_thrown.x | _thrown.y | _thrown.z) != 0)
        move();
    _course.goes = _course.climbs = _course.turns = false;
}

void Drive::runLoose() {
    _wall = {};
    if (_course.turns)
        turn();
    fall();
    if (_course.goes || _course.climbs || (knock.x | knock.y | knock.z) != 0) {
        move();
        if (_isStopped)
            turnKnock();
    }
}

void Drive::leap(const Vector3 &to, Fixed speed, int extra) {
    const SceneObject &from = object();
    const Fixed far = roughDistance(subtract(from.place.x, to.x), subtract(from.place.z, to.z));
    const Fixed seconds = divide(far, speed);
    if (seconds == 0)
        return;
    const Fixed fall = multiply(kGravity, seconds >> 1);
    const Fixed up = subtract(from.place.y, to.y);
    const int pitch = int16_t(angleOf(up, far) + arcsine(divide(fall, speed)) + extra);
    const Fixed needed = divide(add(up, far), seconds);
    knock.x = multiply(multiply(sine(from.yaw), needed), cosine(pitch));
    knock.y = multiply(-sine(pitch), needed);
    knock.z = multiply(multiply(cosine(from.yaw), needed), cosine(pitch));
}

// 0x28bd8
void Drive::turn() {
    if (_course.stays)
        return;
    SceneObject &turned = object();
    const bool isModel = turned.kind == SceneObject::Kind::kModel;
    if (_course.turnSpeed == 0) {
        turned.pitch = _course.pitch;
        turned.yaw = _course.yaw;
        turned.roll = _course.roll;
    } else {
        const int most = _stage.eachSecond(fromWhole(_course.turnSpeed)) >> 16;
        const auto nearer = [most](int from, int to) {
            return (from + limited(turnBetween(from, to), most)) & (kFullTurn - 1);
        };
        turned.yaw = nearer(turned.yaw, _course.yaw);
        if (isModel) {
            turned.pitch = nearer(turned.pitch, _course.pitch);
            turned.roll = nearer(turned.roll, _course.roll);
        }
    }
    if (isModel)
        turned.turn = rotation(turned.pitch, turned.yaw, turned.roll);
}

// 0x28d2c
void Drive::move() {
    _slid = {};
    Vector3 by;
    if (!_course.stays) {
        const Vector3 left = _course.place - object().place;
        if (_course.goes && (left.x | left.z) != 0) {
            const Heading way = headingOf(left.x, left.z);
            const Fixed most = _stage.eachSecond(_course.speed);
            by.x = way.x == 0 ? 0 : limited(left.x, multiply(most, way.x));
            by.z = way.z == 0 ? 0 : limited(left.z, multiply(most, way.z));
        }
        if (_course.climbs && !body.isOnGround)
            by.y = limited(left.y, _stage.eachSecond(_course.rise));
    }
    by.y = add(by.y, _thrown.y);
    if ((by.x | by.y | by.z) != 0 && push(by, body.drop) && _wall.wall >= 0) {
        const SceneWall &wall = _stage.scene.sectors[size_t(_wall.sector)].walls[size_t(_wall.wall)];
        const uint32_t type = object().type;
        if (type & SceneObject::kSmart)
            _stage.machinery.tellSector(wall.next >= 0 ? wall.next : _wall.sector,
                                        {MachineMessage::kTrigger, 0, type, 0, 0});
    }
    const auto slide = [&](Vector3 way, Fixed drop) {
        if (!body.slides || !_isStopped)
            return;
        _slid = _wall;
        const Fixed along = add(multiply(way.x, _obstacle.directionX), multiply(way.z, _obstacle.directionZ));
        way.x = multiply(along, _obstacle.directionX);
        way.z = multiply(along, _obstacle.directionZ);
        push(way, drop);
    };
    if ((by.x | by.y | by.z) != 0)
        slide(by, body.drop);
    if ((_thrown.x | _thrown.z) != 0) {
        const Vector3 thrown{_thrown.x, 0, _thrown.z};
        push(thrown, Stand::kFar);
        slide(thrown, body.drop);
    }
}

bool Drive::push(const Vector3 &by, Fixed drop) {
    Machinery::Push push;
    push.object = _object;
    push.by = by;
    push.step = body.step;
    push.drop = drop;
    push.room = _height;
    push.radius = _radius;
    const std::optional<Obstacle> obstacle = _stage.machinery.pushObject(push);
    _isStopped = obstacle.has_value();
    if (obstacle)
        _obstacle = *obstacle;
    else
        _obstacle.object = -1;
    _wall = obstacle ? obstacle->wall : WallPlace();
    return _isStopped;
}

bool Drive::isSettled() const {
    const SceneObject &lying = object();
    const SceneSector &sector = _stage.scene.sectors[size_t(lying.sector)];
    if (sector.secondHeight > 0 && lying.place.y > sector.floorHeight)
        return true;
    return std::abs(knock.x) < kSettled && std::abs(knock.z) < kSettled &&
           sector.gapAt(lying.place.y).floor <= lying.place.y;
}

bool Drive::isBlocked(Course &course) const {
    if (!_isStopped && _slid.wall < 0)
        return false;
    if (body.isOnGround)
        return true;
    const SceneObject &moved = object();
    const Scene &scene = _stage.scene;
    Fixed bottom = 0;
    Fixed top = 0;
    if (const WallPlace &at = _wall.wall >= 0 ? _wall : _slid; at.wall >= 0) {
        const SceneSector &own = scene.sectors[size_t(at.sector)];
        const int next = own.walls[size_t(at.wall)].next;
        if (next < 0)
            return true;
        const SceneSector &behind = scene.sectors[size_t(next)];
        bottom = std::min(own.floorHeight, behind.floorHeight);
        top = std::max(own.ceilingHeight, behind.ceilingHeight);
    } else if (_obstacle.object >= 0) {
        const SceneObject &other = _stage.object(_obstacle.object);
        bottom = subtract(other.place.y, other.height);
        top = scene.sectors[size_t(moved.sector)].ceilingHeight;
    } else {
        return true;
    }
    const Fixed gap = subtract(bottom, top);
    if (gap <= add(moved.height, kOne))
        return true;
    course.place.y = add(subtract(bottom, gap / 2), moved.height / 2);
    course.climbs = true;
    return false;
}

void Drive::turnAside(Course &course, uint32_t &last) {
    constexpr uint32_t kSoon = 0x91;
    constexpr int kAbout = 0x80;
    constexpr int kHalfTurn = 2 * kQuarterTurn;
    if (_stage.clock - last < kSoon) {
        course.yaw = int(_stage.dice.roll() & uint32_t(kFullTurn - 1));
    } else {
        const int along = _obstacle.angle + int(_stage.clock & 0xff) - kAbout;
        const bool isBack = (turnBetween(object().yaw, along) & (kHalfTurn - 1)) >= kQuarterTurn;
        course.yaw = isBack ? _obstacle.angle - (kHalfTurn - 1) : _obstacle.angle;
    }
    constexpr int kFarAway = 128;
    course.place.x = add(object().place.x, sine(course.yaw) * kFarAway);
    course.place.z = add(object().place.z, cosine(course.yaw) * kFarAway);
    course.pitch = course.roll = 0;
    course.goes = course.turns = true;
    course.climbs = false;
    last = _stage.clock;
}

void Drive::turnKnock() {
    const Fixed along = add(multiply(knock.x, _obstacle.directionX), multiply(knock.z, _obstacle.directionZ));
    knock.x = multiply(along, _obstacle.directionX);
    knock.z = multiply(along, _obstacle.directionZ);
}

void Actor::begin(Playing &playing, const Stage &stage, const SceneObject &object, int action) {
    playing.isOver = true;
    const SceneSprite *sprite = stage.scene.spriteOf(object);
    if (!sprite)
        return;
    playing.action = action;
    playing.isNew = true;
    if (action < 0 || size_t(action) >= sprite->actions.size())
        return;
    constexpr int kFastest = 12;
    const SceneSprite::Action &played = sprite->actions[size_t(action)];
    playing.first = 0;
    playing.frames = int(played.views.front().size());
    playing.rate = std::min(played.rate, kFastest);
    playing.isOver = false;
}

void Actor::begin(Playing &playing, Doing doing) const {
    begin(playing, stage, stage.object(number), actionFor(doing));
}

namespace {

/** The clock at a rate: a little less than a second's 145th a tick, and nothing at the slowest (0x1efb0). */
uint32_t playedAt(int rate, uint32_t clock) {
    constexpr int kSlowest = 4;
    return rate < kSlowest ? 0 : clock * uint32_t(rate * 450 - 1);
}

} // namespace

void Actor::setRate(Playing &playing, int rate, uint32_t clock) {
    playing.rate = rate;
    playing.last = playedAt(rate, clock);
    playing.isNew = false; // so that it begins from where the action before was
}

void Actor::advance(Playing &playing, SceneObject &object, uint32_t clock) {
    const uint32_t now = playedAt(playing.rate, clock);
    if (playing.isNew) {
        playing.isNew = false;
        playing.isOver = false;
        playing.last = now;
        playing.at = fromWhole(playing.first);
        object.frame = playing.first;
        return;
    }
    playing.at += Fixed(now - playing.last);
    playing.last = now;
    const Fixed end = fromWhole(playing.first + playing.frames);
    if (playing.at >= end && playing.isOnce) {
        playing.at = end - kOne;
        playing.isOver = true;
    } else {
        while (playing.at >= end)
            playing.at -= fromWhole(playing.frames);
    }
    object.frame = playing.at >> 16;
}

void Actor::run() {
    _shown = nullptr;
    for (const std::unique_ptr<Part> &part : _parts) {
        if (part->next >= stage.clock)
            continue;
        const uint32_t next = part->run();
        if (_isGone)
            return;
        part->next = next;
    }
    if (isAsleep)
        return;
    if (drive) {
        if (drive->fall()) {
            Notice notice;
            notice.kind = Notice::Kind::kFall;
            heed(notice);
        }
        drive->run();
    }
    if (isSprite() && _shown) {
        object().action = _shown->action;
        advance(*_shown, object(), stage.clock);
    }
}

void Actor::heed(const Notice &notice) {
    for (const std::unique_ptr<Part> &part : _parts)
        if (const uint32_t next = part->heed(notice); next != Part::kNever)
            part->next = next;
    if (notice.kind == Notice::Kind::kHit || notice.kind == Notice::Kind::kBlast) {
        isAsleep = false;
        _shown = nullptr;
    }
}

void Actor::stayAwake(uint32_t sleepsAt) {
    isAsleep = false;
    for (const std::unique_ptr<Part> &part : _parts)
        part->sleepAt(sleepsAt);
}

void Actor::sleep() {
    isAsleep = true;
    walks = false;
    look();
    if (isSprite()) {
        object().action = std::max(actionFor(Doing::kSleep), 0);
        object().frame = 0;
    }
}

void Actor::look() {
    nextLook = stage.clock + kLookEvery;
}

void Actor::leave() {
    stage.remove(number);
    _isGone = true;
}

bool Actor::canSeePlayer(Stage &stage, int from) {
    constexpr Fixed kUpright = 3 * kOne;
    constexpr Fixed kLit = 22 * kOne;
    constexpr Fixed kInTheDark = 248 * kOne;
    constexpr Fixed kFarthest = 256 * kOne;
    constexpr Fixed kSure = 200 * kOne;
    const SceneObject &player = stage.object(stage.state.object);
    const SceneObject &eyes = stage.object(from);
    Fixed distance = roughDistance(subtract(eyes.place.x, player.place.x), subtract(eyes.place.z, player.place.z));
    if (player.height < kUpright)
        distance *= 2;
    if (stage.state.worn.headlight) {
        // Next to nothing: the game takes whole light levels for 65536ths of a distance (0x33502).
        distance -= 2 * stage.light;
    } else {
        const Fixed light = stage.scene.sectors[size_t(player.sector)].light;
        distance = add(distance, kInTheDark - 8 * (light > kLit ? fromWhole(kFullLight) : light));
    }
    if (distance >= kFarthest || add(stage.dice.upTo(kFarthest), kSure) <= distance)
        return false;
    return canSee(stage.scene, eyes, player);
}

bool Actor::notices(Stage &stage, int from, int view, Fixed near) {
    const SceneObject &player = stage.object(stage.state.object);
    const SceneObject &eyes = stage.object(from);
    const Vector3 way = player.place - eyes.place;
    if (roughDistance(way.x, way.z) > near) {
        const int aside = turnBetween(angleOf(way.x, way.z), eyes.yaw); // one more the other way about
        if (aside <= -(view / 2) || aside >= view / 2)
            return false;
    }
    return canSeePlayer(stage, from);
}

} // namespace reluva::jedi
