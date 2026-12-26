// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/player.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>

namespace reluva::jedi {

namespace {

// The player's size, and what they can step on.
constexpr Fixed kHeight = 0x5cccc; // 5.8
constexpr Fixed kRadius = 0x1cccc; // 1.8
constexpr Fixed kStep = 0x38000;   // 3.5
constexpr Fixed kInsect = 0x4ccc;  // 0.3, with the cheat, all round
constexpr Fixed kLeastHeight = 2 * kOne;
constexpr Fixed kDeadHeight = kOne;
constexpr Fixed kOverWater = kOne / 4; // the eyes, at the least
constexpr Fixed kHeadRoom = kOne;
constexpr Fixed kReach = 4 * kOne;     // of a hand
constexpr Fixed kTouch = kOne + kHalf; // how far past the body it takes things
constexpr Fixed kWallGap = 0x41;       // left between a wall and who slides along it
constexpr Fixed kPushedOut = 4 * kOne; // a second at the most, out of a wall

// All a second, or a second and a second.
constexpr Fixed kWalkForce = 256 * kOne;
constexpr Fixed kStepForce = 192 * kOne;
constexpr Fixed kIceForce = 0x11eb; // the part of those there is on ice
constexpr Fixed kWalkSpeed = 32 * kOne;
constexpr Fixed kWadeSpeed = 25 * kOne;
constexpr Fixed kStopSpeed = kHalf;
constexpr Fixed kFallForce = 0x107a5; // at each tick
constexpr Fixed kJumpSpeed = -0x2b8000;
constexpr Fixed kStandUp = -0x84000;
constexpr Fixed kCrouch = 0xb6664;
constexpr Fixed kDeadCrouch = 0x5b332;
constexpr Fixed kStrideForce = 32 * kOne;

// What is left of a speed after one tick.
constexpr Fixed kInAir = 0xfef9;
constexpr Fixed kOnIce = 0xffbe;
constexpr Fixed kOnSnow = 0xf333;
constexpr Fixed kOnFloor = 0xf999;

// Falls.
constexpr Fixed kLoudFall = 4 * kOne; // from how high one can hear it
constexpr Fixed kScreamHeight = 55 * kOne;
constexpr Fixed kHardFall = 60 * kOne; // the speed one screams at
constexpr Fixed kHurtingFall = 107 * kOne;
constexpr Fixed kMostSquat = 1000 * kOne;
constexpr Fixed kSquatEnds = 20 * kOne; // a second

// Turning and looking, in angle units.
constexpr int kTurn = 0x22;    // at each tick
constexpr Fixed kLook = 0xd55; // a second
constexpr int kMostPitch = 0x7ff;
constexpr int kDeadPitch = 0x3ff;
constexpr Fixed kDeadLook = 0x6aa;
constexpr int kMostRoll = 0x638;

// How far the head goes up and down.
constexpr Fixed kNod = 0xc000;
constexpr Fixed kSwimNod = 0x3000;

// In the first of a sector's flags.
constexpr int kIce = 0x10;
constexpr int kSnow = 0x20;
constexpr int kAcid = 0x800;
constexpr int kStrongAcid = 0x1000;
constexpr int kGas = kAcid | kStrongAcid;
constexpr int kSafePlace = 0x10000;
// And of a wall's.
constexpr int kHurtingWall = 0x2000;

constexpr int kFrictionTicks = 145; // at the most, in one frame
constexpr int kTries = 4;
constexpr uint32_t kBetweenCries = 0x48;
constexpr uint32_t kBetweenCoughs = 0x123;

constexpr int kStartingShields = 100;
constexpr uint32_t kSafeTicks = 0x1b4; // after starting again
constexpr Fixed kMostFlash = 17 * kOne;

constexpr const char *kJumpSound = "jump-1.voc";
constexpr const char *kLandSound = "land-1.voc";
constexpr const char *kSplashSound = "swim-in.voc";
constexpr const char *kFallSound = "fall.voc";
constexpr const char *kCrushSound = "crush.voc";
constexpr const char *kChokeSound = "choke.voc";
constexpr const char *kPainSound = "health1.voc";
constexpr const char *kShieldSound = "shield1.voc";
constexpr const char *kDieSound = "kyledie1.voc";

} // namespace

void Player::Velocity::fade(Fixed part, int times) {
    for (; times > 0; --times) {
        x = multiply(x, part);
        z = multiply(z, part);
    }
    if (roughDistance(x, z) < kStopSpeed)
        x = z = 0;
}

void Player::Velocity::push(int angle, Fixed by) {
    x = add(x, multiply(by, sine(angle)));
    z = add(z, multiply(by, cosine(angle)));
}

void Player::Velocity::limit(Fixed most) {
    const Fixed speed = distanceOf(x, z);
    if (speed <= most || speed == 0)
        return;
    const Fixed part = divide(most, speed);
    x = multiply(x, part);
    z = multiply(z, part);
}

void Player::Velocity::turnAlong(Fixed directionX, Fixed directionZ) {
    const Fixed along = add(multiply(x, directionX), multiply(z, directionZ));
    x = multiply(along, directionX);
    z = multiply(along, directionZ);
}

Player::Player(Scene &scene, Machinery &machinery, MissionState &state, MissionHost &host)
    : _scene(scene), _machinery(machinery), _state(state), _host(host), _mostSpeed(kWalkSpeed) {
    SceneObject &body = object();
    body.radius = kRadius;
    body.height = kHeight;
    _floorSector = body.sector;
    _state.feet = body.place.y;
    _state.yaw = body.yaw;
    findSafePlace();
}

void Player::tick(const PlayerControls &controls) {
    if (!_state.dead) {
        const int turn = kTurn << int(_runs) >> int(_isSlow);
        // The game keeps it in 16 bits, and whole turns out only once a frame.
        _state.yaw = int16_t(_state.yaw + (int(controls.turnRight) - int(controls.turnLeft)) * turn +
                             multiply(turn, controls.stickTurn));
    }
    _fall += kFallForce;
    _state.feet = add(_state.feet, (_fall >> 7) - (_fall >> 10) + (_fall >> 15));
}

void Player::run(const PlayerControls &controls, uint32_t clock, Fixed seconds) {
    _clock = clock;
    _seconds = seconds;
    // As a frame starts, even one in which they get out of the gas (0x2fcb4).
    if (_nextCough != 0 && _clock >= _nextCough && !_state.dead) {
        _host.playSound(kChokeSound);
        _nextCough = _clock + kBetweenCoughs;
    }
    obey(controls);
    walk();
    if (controls.use && !_hasUsed && !_state.dead)
        use();
    _hasUsed = controls.use;
    if (_state.dead) {
        _pitch = std::min(_pitch + eachSecond(kDeadLook), kDeadPitch);
        _roll = std::max(_roll - eachSecond(kLook), -kMostRoll);
        _rise = kDeadCrouch;
    }
    _state.velocity = {_velocity.x, _fallSeen, _velocity.z};
    _lastClock = clock;
}

// 0x2ad50, 0x2b1a8
void Player::obey(const PlayerControls &controls) {
    _forward = _sideways = 0;
    _runs = _isSlow = false;
    if (_state.dead)
        return;
    _rise = kStandUp;
    if (controls.forward)
        _forward = eachSecond(kWalkForce);
    if (controls.back) // over the other, if both are held
        _forward = eachSecond(-kWalkForce);
    _runs = controls.run;
    _isSlow = controls.slow;
    if (controls.crouch && _isOnGround)
        _rise = kCrouch << int(_runs) >> int(_isSlow);
    if (!controls.jump) {
        _hasJumped = false;
    } else if (_isOnGround && !_hasJumped) {
        _host.playSound(kJumpSound);
        _fall = _fallSeen = kJumpSpeed;
        _hasJumped = true;
    }
    const int look = eachSecond(kLook) << int(_runs) >> int(_isSlow);
    for (const int up : {controls.lookUp ? look : 0, controls.lookDown ? -look : 0,
                         controls.mouseLook + multiply(look, controls.stickLook)})
        _pitch = std::clamp(_pitch + up, -kMostPitch, kMostPitch);
    if (controls.lookAhead)
        _pitch = _roll = 0;
    if (controls.stepRight)
        _sideways = eachSecond(kStepForce);
    if (controls.stepLeft)
        _sideways = eachSecond(-kStepForce);
    _state.yaw = int16_t(_state.yaw + controls.mouseTurn);
    if (controls.mouseForward != 0) {
        const Fixed push = multiply(controls.mouseForward, eachSecond(kWalkForce));
        // 32 times it, and of a key that's held as well (0x2bd3e).
        _forward = (push >= 0 ? std::max(push, _forward) : std::min(push, _forward)) * 32;
    }
    if (controls.mouseStep != 0) {
        const Fixed push = multiply(controls.mouseStep, eachSecond(kStepForce));
        _sideways = push >= 0 ? std::max(push, _sideways) : std::min(push, _sideways);
    }
    // 0x2c578
    if (controls.stickForward != 0) {
        const Fixed push = multiply(eachSecond(kWalkForce), controls.stickForward);
        _forward = push >= 0 ? std::max(push, _forward) : std::min(push, _forward);
    }
    if (controls.stickStep != 0) {
        const Fixed push = multiply(eachSecond(kStepForce), controls.stickStep);
        _sideways = push >= 0 ? std::max(push, _sideways) : std::min(push, _sideways);
    }
    if (_fallSeen != 0) {
        _forward >>= 8;
        _sideways >>= 8;
    }
}

Fixed Player::atPace(Fixed speed) const {
    return Fixed(uint32_t(speed) << int(_runs)) >> int(_isSlow) >> int(_isCarried);
}

// 0x2d17c
void Player::walk() {
    const int from = object().sector;
    _isInWater = false;
    slowDown(int(std::min<uint32_t>(_clock - _lastClock, kFrictionTicks)));
    ride();
    if (_forward != 0 || _sideways != 0) {
        if ((_scene.sectors[size_t(object().sector)].flags[0] & kIce) && !_state.worn.cleats) {
            _forward = multiply(_forward, kIceForce);
            _sideways = multiply(_sideways, kIceForce);
        }
        _velocity.push(object().yaw, atPace(_forward));
        _velocity.push(object().yaw + kQuarterTurn - 1, atPace(_sideways));
        _velocity.limit(_mostSpeed);
    }
    _way.x = add(eachSecond(atPace(_velocity.x)), eachSecond(_carried.x));
    _way.z = add(eachSecond(atPace(_velocity.z)), eachSecond(_carried.z));

    object().radius = _state.cheats.isInsect ? kInsect : kRadius;
    bool hasMoved = tryMove();
    if (hasMoved) {
        if (_along) {
            _velocity.turnAlong(_along->x, _along->z);
            if (!_carried.isZero())
                _carried.turnAlong(_along->x, _along->z);
        }
        hasMoved = crossSectors();
        if (hasMoved)
            touchItems();
    }
    if (!hasMoved) {
        const Vector3 &place = object().place;
        _footing = Collision(_scene).stand(object().sector, standAt(place.x, place.z));
        _way = _velocity = Velocity();
    }
    _floorSector = _footing.floorSector;
    if (!_carried.isZero())
        _carried.fade(kOnFloor, int(std::min<uint32_t>(_clock - _lastClock, kFrictionTicks)));
    if (_state.wallsMoved) {
        const int now = _scene.sectorAt(object().place);
        if (now >= 0)
            _machinery.enterSector(_state.object, now);
        _state.wallsMoved = false;
    }
    if (SceneSector &now = _scene.sectors[size_t(object().sector)];
        object().sector != from && (now.flags[0] & Level::kSectorSecret)) {
        now.flags[0] &= ~Level::kSectorSecret;
        ++_state.secretsFound;
    }
    findSafePlace();
    _state.yaw &= kFullTurn - 1;
    object().yaw = _state.yaw;

    fallAndClimb();
    bend();
    nod(hasMoved);
    sufferFloor();

    // Whatever has become of it all, the eyes stay in the room.
    SceneObject &body = object();
    body.place.y = _state.feet = std::max(std::min(body.place.y, _footing.floor), _footing.ceiling);
    const Fixed most = subtract(body.place.y, _footing.plainCeiling);
    const Fixed least = subtract(body.place.y, _footing.plainFloor - kOverWater);
    body.height = std::max(std::min(body.height, add(most, _state.nod)), add(least, _state.nod));
    body.pitch = int16_t(_pitch); // from here on, what's fired goes where they look (0x2e37d)
    _highest = std::max(subtract(_footing.floor, body.place.y), _highest);
}

void Player::slowDown(int ticks) {
    const SceneSector &floor = floorSector();
    Fixed left = kOnFloor;
    if (_fallSeen != 0) {
        left = kInAir;
    } else if ((floor.flags[0] & kIce) && !_state.worn.cleats) {
        left = kOnIce;
        _runs = false;
    } else if ((floor.flags[0] & kSnow) || _state.worn.cleats) {
        left = kOnSnow;
    } else if (floor.secondHeight > 0) {
        _isInWater = true;
        _runs = false;
    }
    if (!_velocity.isZero())
        _velocity.fade(left, ticks);
}

void Player::ride() {
    const SceneSector &floor = floorSector();
    const Fixed y = object().place.y;
    _isCarried = false;
    if (y != floor.floorHeight && y != add(floor.floorHeight, floor.secondHeight))
        return;
    Level::Vertex by = _machinery.drift(_floorSector, y == floor.floorHeight);
    if (by.x == 0 && by.z == 0)
        return;
    if (floor.secondHeight > 0) {
        constexpr Fixed kInWater = 0xcccc; // the part of it there is
        by.x = multiply(by.x, kInWater);
        by.z = multiply(by.z, kInWater);
    }
    _carried = {by.x, by.z};
    _isCarried = true;
}

Fixed Player::highestStep() const {
    return _state.cheats.climbsAll ? Stand::kFar : kStep;
}

Stand Player::standAt(Fixed x, Fixed z) const {
    const SceneObject &body = object();
    Stand where;
    where.from = body.place;
    where.to = {x, z};
    where.y = body.place.y;
    where.radius = body.radius;
    where.height = body.height;
    where.room = add(body.height, kHeadRoom);
    where.top = subtract(body.place.y, where.room);
    where.step = subtract(body.place.y, highestStep());
    where.passesObjects = _state.cheats.isStill;
    return where;
}

bool Player::tryMove() {
    _along.reset();
    _touched.reset();
    for (int i = 0; i < kTries; ++i) {
        const Vector3 &place = object().place;
        _footing = Collision(_scene).stand(object().sector, standAt(add(place.x, _way.x), add(place.z, _way.z)));
        // Without a step to the east or the west, nor one up or down, the game doesn't see one to the north.
        if (_footing.fits)
            return _way.x != 0 || _lift != 0;
        if (!_footing.obstacle)
            return false;
        slideAlong(*_footing.obstacle);
        if (_footing.obstacle->wall.wall >= 0)
            _touched = _footing.obstacle->wall;
        _along = {_footing.obstacle->directionX, _footing.obstacle->directionZ};
    }
    return false;
}

// 0x33ecc. One nearer to the wall than they're wide is pushed out.
void Player::slideAlong(const Obstacle &obstacle) {
    const Fixed directionX = obstacle.directionX;
    const Fixed directionZ = obstacle.directionZ;
    const Vector3 &place = object().place;
    const Fixed along = add(multiply(_way.x, directionX), multiply(_way.z, directionZ));
    const Fixed inside = subtract(multiply(subtract(place.x, obstacle.place.x), directionZ),
                                  multiply(subtract(place.z, obstacle.place.z), directionX));
    Fixed out = subtract(add(object().radius, kWallGap), inside);
    if (out >= 0)
        out = std::min(out, eachSecond(kPushedOut));
    _way.x = add(multiply(out, directionZ), multiply(along, directionX));
    _way.z = subtract(multiply(along, directionZ), multiply(out, directionX));
}

// 0x2a96c
bool Player::crossSectors() {
    SceneObject &body = object();
    const Level::Vertex to{add(body.place.x, _way.x), add(body.place.z, _way.z)};
    int sector = body.sector;
    SceneSector::Gap gap = _scene.sectors[size_t(sector)].gapAt(body.place.y);
    LinePath path(_scene, {body.place.x, body.place.z}, to);
    for (int i = path.next(sector); i >= 0; i = path.next(sector)) {
        const SceneWall &wall = _scene.sectors[size_t(sector)].walls[size_t(i)];
        const int next = wall.next;
        if (!Passage::isOpen(wall))
            return false;
        if (!_state.dead)
            _machinery.tellCrossing({sector, i}, body.type, Machinery::kCrossFront);
        sector = next;
        const SceneSector::Gap here = _scene.sectors[size_t(sector)].gapAt(body.place.y);
        gap.floor = std::min(gap.floor, here.floor);
        gap.ceiling = std::max(gap.ceiling, here.ceiling);
    }
    if (gap.floor < subtract(body.place.y, highestStep()) ||
        gap.ceiling > subtract(subtract(body.place.y, body.height), kHeadRoom))
        return false;
    body.place.x = to.x;
    body.place.z = to.z;
    _machinery.enterSector(_state.object, sector);
    return true;
}

// 0x5af40
void Player::touchItems() {
    if (_state.dead || !_take)
        return;
    const SceneObject &body = object();
    Stand where = standAt(body.place.x, body.place.z);
    where.radius = add(where.radius, kTouch);
    std::vector<int> touched;
    Collision(_scene).eachSector(body.sector, where, [&](int index) {
        const SceneSector &sector = _scene.sectors[size_t(index)];
        if (sector.floorHeight == sector.ceilingHeight)
            return;
        for (const int i : sector.objects) {
            const SceneObject &item = _scene.objects[size_t(i)];
            const Fixed reach = add(item.radius, where.radius);
            if ((item.type & SceneObject::kItem) && item.radius != 0 &&
                std::abs(subtract(item.place.x, body.place.x)) < reach &&
                std::abs(subtract(item.place.z, body.place.z)) < reach &&
                subtract(item.place.y, item.height) < body.place.y &&
                subtract(body.place.y, body.height) < item.place.y)
                touched.push_back(i);
        }
    });
    for (const int item : touched)
        _take(item);
}

// 0x15704
void Player::findSafePlace() {
    const int sector = object().sector;
    if (_safe && !(_scene.sectors[size_t(sector)].flags[0] & kSafePlace))
        return;
    const auto found = std::ranges::find(_scene.safePlaces, sector, &Scene::Start::sector);
    if (found != _scene.safePlaces.end())
        _safe = *found;
}

void Player::fallAndClimb() {
    SceneObject &body = object();
    const SceneSector::Gap under = floorSector().gapAt(body.place.y);
    if (subtract(under.floor, body.place.y) > kScreamHeight && _fall > kHardFall && _scream == 0 && !_state.dead)
        _scream = _host.playSound(kFallSound);
    _fallSeen = _fall;
    _lift = subtract(_state.feet, body.place.y);
    body.place.y = _state.feet;
    const Fixed floor = _footing.floor;
    if (body.place.y >= floor) {
        if (_scream != 0)
            _host.stopSound(_scream);
        _scream = 0;
        if (_highest != 0)
            land();
        else if (const Fixed step = subtract(body.place.y, floor); step > _lift)
            // The eyes go up a step more slowly than the feet.
            body.height = add(body.height, subtract(_lift, step));
        body.place.y = _state.feet = floor;
        _fall = _fallSeen = std::min(_fall, 0);
    } else if (subtract(subtract(body.place.y, body.height), kHeadRoom) < _footing.ceiling) {
        _fall = _fallSeen = std::max(_fall, 0);
        body.place.y = _state.feet = std::min(add(add(_footing.ceiling, body.height), kHeadRoom), floor);
    }
}

void Player::land() {
    if (floorSector().secondHeight > 0)
        _host.playSound(kSplashSound);
    else if (_highest > kLoudFall)
        _host.playSound(kLandSound);
    _machinery.tellSector(_floorSector, {MachineMessage::kTrigger, Machinery::kLand, object().type, 0, 0});
    _landed = _fallSeen;
    _squat = _landed >> 2;
    if (_landed >= kHardFall)
        _squat -= (_landed - kHardFall) >> 3;
    _squat = std::min(_squat, kMostSquat);
}

// How tall they are: standing, crouching, or with their knees bent by a fall.
void Player::bend() {
    SceneObject &body = object();
    body.height = subtract(body.height, eachSecond(_rise));
    if (_squat != 0) {
        body.height = subtract(body.height, eachSecond(_squat));
        _squat = std::max(_squat - eachSecond(kSquatEnds), 0);
    } else {
        _landed = 0;
    }

    const Fixed room = std::max(subtract(body.place.y, _footing.ceiling), 0);
    const Fixed most = std::min(room - std::min(room, kHeadRoom), kHeight);
    const Fixed least = _state.cheats.isInsect ? kInsect : _state.dead ? kDeadHeight : kLeastHeight;
    const Fixed second = _scene.sectors[size_t(body.sector)].secondHeight;
    const Fixed lowest = std::max(least, second >= 0 ? second + kOverWater : 0);
    if (lowest > body.height) {
        if (_squat != 0 && _landed > kHurtingFall) {
            hurt((_landed - kHurtingFall) * 2, false);
            _landed = 0;
        }
        body.height = lowest;
    }
    body.height = std::min(body.height, most);
    if (least > body.height) {
        constexpr Fixed kCrushed = 10 * kOne;
        if (_crushing == 0)
            _crushing = _host.playSound(kCrushSound);
        hit(eachSecond(kCrushed), false);
        body.height = lowest;
        Collision(_scene).eachSector(body.sector, standAt(body.place.x, body.place.z), [&](int sector) {
            _machinery.tellSector(sector, {MachineMessage::kCrush, 0, body.type, 0, 0});
        });
    } else if (_crushing != 0) {
        _host.stopSound(_crushing);
        _crushing = 0;
    }
    if (!_state.cheats.isInsect)
        _mostSpeed = (_isInWater ? kWadeSpeed : kWalkSpeed) - 4 * (kHeight - body.height);
}

void Player::nod(bool hasMoved) {
    _state.nod = _stepAside = 0;
    if (!_headMoves)
        return;
    const bool slips = (floorSector().flags[0] & kIce) && !_state.worn.cleats;
    const Fixed speed = hasMoved && !slips ? roughDistance(_velocity.x, _velocity.z) : 0;
    const Fixed change = eachSecond(kStrideForce);
    _stride += std::clamp(speed - _stride, -change, change);
    const Fixed stride = divide(_stride, kWalkSpeed);
    _state.nod = multiply(multiply(cosine(int16_t(_clock << 7)), kNod), stride);
    _stepAside = multiply(cosine(int16_t(_clock << 6)), stride) >> 12;
    if (floorSector().secondHeight > 0 && !_carried.isZero())
        _state.nod += multiply(cosine(int16_t(_clock << 4)), kSwimNod);
}

void Player::sufferFloor() {
    _isOnGround = object().place.y == _footing.floor;
    if (_isOnGround)
        _highest = 0;
    constexpr Fixed kWeak = 5 * kOne;
    constexpr Fixed kStrong = 10 * kOne;
    constexpr Fixed kWall = 20 * kOne;
    const int harm = floorSector().flags[0] & kGas;
    if (harm == kGas && !_state.worn.mask) {
        hurt(eachSecond(kWeak), false);
        if (_nextCough == 0)
            _nextCough = _clock + 1; // from the next frame on
    } else {
        _nextCough = 0;
        if (harm != 0 && harm != kGas && _isOnGround)
            hurt(eachSecond(harm == kAcid ? kWeak : kStrong), true);
    }
    if (_touched && (_scene.sectors[size_t(_touched->sector)].walls[size_t(_touched->wall)].flags[0] & kHurtingWall))
        hurt(eachSecond(kWall), true);
}

void Player::hurt(Fixed by, bool loud) {
    if (_state.dead || by == 0 || _state.protection == MissionState::Protection::kCheat)
        return;
    Belongings &carried = _state.carried;
    const Fixed health = subtract(add(fromWhole(carried.count(Supply::kHealth)), _healthPart), by);
    _state.red = std::clamp(_state.red + by / 2, kOne, kMostFlash);
    if (health < kOne) {
        carried.set(Supply::kHealth, 0);
        _healthPart = 0;
        constexpr uint32_t kThreeSeconds = 3 * kClockRate;
        _state.dead = true;
        _state.leftAloneAt = _clock + kThreeSeconds + 1;
        if (loud)
            _host.playSound(kDieSound);
        return;
    }
    carried.set(Supply::kHealth, health >> 16);
    _healthPart = health & (kOne - 1);
    if (loud && _clock > _nextCry) {
        _host.playSound(kPainSound);
        _nextCry = _clock + kBetweenCries;
    }
}

void Player::hit(Fixed by, bool loud) {
    if (_state.dead || by <= 0 || _clock <= _safeUntil || _superShield ||
        _state.protection == MissionState::Protection::kCheat)
        return;
    constexpr Fixed kEnough = 50 * kOne;
    const Fixed half = by / 2;
    const Fixed left = std::max(fromWhole(shields()) - half, 0);
    const Fixed through = left < kEnough ? multiply(kOne - divide(left, kEnough), by) : 0;
    // Only whole ones are kept, so the least hit takes one.
    _state.carried.set(Supply::kShields, std::max(left - half, 0) >> 16);
    if (loud)
        _host.playSound(kShieldSound);
    _state.green = std::min(_state.green + 4 * by, kMostFlash);
    hurt(through, loud);
}

std::optional<int> Player::heed(const Notice &notice) {
    const SceneObject &body = object();
    if (notice.kind == Notice::Kind::kHit) {
        push(notice.push);
        if (isShielded())
            return angleOf(subtract(notice.center.x, body.place.x), subtract(notice.center.z, body.place.z)) +
                   kQuarterTurn - 1;
        hit(notice.harm, true);
    } else if (notice.kind == Notice::Kind::kBlast) {
        const Vector3 head{body.place.x, subtract(body.place.y, body.height), body.place.z};
        const Vector3 away = outward(head - notice.center);
        push({multiply(away.x, notice.force), multiply(away.y, notice.force), multiply(away.z, notice.force)});
        if (!isShielded())
            hit(notice.isDetonator ? notice.harm / 2 : notice.harm, true);
    } else if (notice.kind == Notice::Kind::kBlow) {
        hurt(notice.harm, true);
    }
    return std::nullopt;
}

void Player::push(const Vector3 &by) {
    _velocity.x = add(_velocity.x, by.x);
    _velocity.z = add(_velocity.z, by.z);
    _fall = add(_fall, by.y);
}

void Player::revive(int shields) {
    _state.carried.set(Supply::kHealth, Belongings::kFullHealth);
    _state.carried.set(Supply::kShields, shields);
    _healthPart = 0;
}

bool Player::startAgain() {
    if (!_safe)
        return false;
    SceneObject &body = object();
    const SceneSector &sector = _scene.sectors[size_t(_safe->sector)];
    _state.dead = false;
    _state.yaw = body.yaw = _safe->yaw;
    _state.feet = add(sector.floorHeight, sector.secondHeight);
    body.place = {_safe->place.x, _state.feet, _safe->place.z};
    body.height = kHeight;
    _machinery.enterSector(_state.object, _safe->sector);
    _floorSector = _safe->sector;
    _velocity = _carried = Velocity();
    _fall = _fallSeen = _highest = _rise = _squat = _landed = _stride = _state.nod = 0;
    _pitch = _roll = 0;
    _isOnGround = false;
    _mostSpeed = kWalkSpeed;
    revive(kStartingShields);
    _safeUntil = _clock + kSafeTicks;
    _nextCough = 0;
    return true;
}

// 0x2ea9c: what's ahead, through openings as far as an arm goes.
void Player::use() {
    const SceneObject body = object();
    int sector = body.sector;
    const auto tell = [&](int to, uint32_t event) {
        _machinery.tellSector(to, {MachineMessage::kTrigger, event, body.type, 0, 0});
    };
    tell(sector, Machinery::kUseFront);
    const Fixed height = subtract(body.place.y, body.height);
    LinePath path(
        _scene, {body.place.x, body.place.z},
        {add(body.place.x, multiply(sine(body.yaw), kReach)), add(body.place.z, multiply(cosine(body.yaw), kReach))});
    int last = -1;
    for (int i = path.next(sector); i >= 0; i = path.next(sector)) {
        const SceneSector &own = _scene.sectors[size_t(sector)];
        const SceneWall &wall = own.walls[size_t(i)];
        const Level::Vertex &left = own.vertices[size_t(wall.left)];
        const Fixed along = distanceOf(subtract(left.x, path.place().x), subtract(left.z, path.place().z));
        const int next = wall.next;
        _machinery.useWall({sector, i}, body.type, Machinery::kUseFront, along, height);
        if (next < 0)
            return;
        if (next != last)
            tell(next, Machinery::kUseBack);
        last = next;
        const SceneSector &behind = _scene.sectors[size_t(next)];
        if (height <= behind.ceilingHeight || height >= behind.floorHeight)
            return;
        sector = next;
    }
}

Camera Player::camera() const {
    const SceneObject &body = object();
    Vector3 place = body.place;
    place.y = subtract(add(place.y, _state.nod), body.height);
    // Their head falls to the side by turning, not by tilting the view (0x2e30b).
    return {place, int16_t(body.yaw + _roll), _pitch, body.sector};
}

} // namespace reluva::jedi
