// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/battle/vehicle.h"

#include "common/maths.h"
#include "engines/zero/battle/vectors.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>
#include <utility>

namespace reluva::zero {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kGravity = 9.8f; // (0x473250)
constexpr float kFrameRate = 30; // of animations
constexpr float kGround = 0.6f;  // a contact's normal's y: ground, not a wall
constexpr gfx::Mat4 kPlain{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

// The axes for a way across, up and rolled to the left.
gfx::Mat4 turnOf(float yaw, float up, float roll) {
    const float sy = maths::sin(yaw);
    const float cy = maths::cos(yaw);
    const float su = maths::sin(up);
    const float cu = maths::cos(up);
    const gfx::Vec3 ahead{sy * cu, su, cy * cu};
    const gfx::Vec3 left{cy, 0, -sy};
    const gfx::Vec3 over = cross(ahead, left);
    const float sr = maths::sin(roll);
    const float cr = maths::cos(roll);
    return frameOf(along(times(left, cr), over, -sr), along(times(over, cr), left, sr), ahead, {});
}

// Moves `value` towards `to` by at most `by`.
void approach(float &value, float to, float by) {
    value += std::clamp(to - value, -by, by);
}

float ease(float rate, float seconds) {
    return std::min(1.0f, rate * seconds);
}

// Whether limits go all the way round.
bool goesRound(const std::array<float, 2> &limits) {
    return limits[1] - limits[0] >= 2 * kPi - 0.01f;
}

// An angle within limits, which can lie to any side: a rear gun's are about half a turn.
float keepWithin(float angle, const std::array<float, 2> &limits) {
    if (goesRound(limits))
        return std::remainder(angle, 2 * kPi);
    const float middle = (limits[0] + limits[1]) / 2;
    const float half = std::max(0.0f, (limits[1] - limits[0]) / 2);
    return middle + std::clamp(std::remainder(angle - middle, 2 * kPi), -half, half);
}

int barrelsOf(const MountedWeapon &type) {
    int count = 0;
    for (const AimerClass &aimer : type.aimers)
        count += int(aimer.barrels.size());
    return count;
}

const Animation *named(const AnimationSet &set, const char *name) {
    const uint32_t wanted = hashAnimationName(name);
    for (const Animation &each : set.animations)
        if (each.name == wanted && each.frames > 0)
            return &each;
    return nullptr;
}

// The bone whose moves carry a walker.
size_t rootOf(const Skeleton &skeleton) {
    return size_t(std::max(0, skeleton.find("DummyRoot")));
}

// Where an animation has that bone at a frame.
gfx::Vec3 rootAt(const Animation &animation, const Skeleton &skeleton, float frame) {
    const std::vector<gfx::Mat4> locals = animation.locals(skeleton, frame);
    return locals.empty() ? gfx::Vec3{} : originOf(locals[rootOf(skeleton)]);
}

} // namespace

Vehicle::Vehicle(int id, const VehicleClass &type, ClassBook &book, const gfx::Mat4 &place)
    : _id(id), _type(&type), _place(originOf(place)), _rest(place), _health(type.maxHealth) {
    const gfx::Vec3 ahead = axisOf(place, 2);
    _yaw = maths::atan2(ahead[0], ahead[2]);
    for (const SeatClass &seat : type.seats) {
        Seat made{.type = &seat, .guns = {}};
        made.yaw = keepWithin(type.isBuilding() ? 0 : restOf(seat.turretNode), seat.limits.yaw);
        for (const MountedWeapon &mounted : seat.weapons) {
            const WeaponClass *weapon = book.weapon(mounted.weapon, type.file);
            if (!weapon)
                continue;
            Gun gun{.type = &mounted, .weapon = Weapon(*weapon, mounted.clips), .aims = {}};
            for (const AimerClass &aimer : mounted.aimers)
                gun.aims.push_back({.recoil = std::vector<float>(aimer.barrels.size(), 0.0f)});
            int &held = made.held[size_t(mounted.channel)];
            if (held < 0)
                held = int(made.guns.size());
            made.guns.push_back(std::move(gun));
        }
        _seats.push_back(std::move(made));
    }
    if (type.kind == VehicleClass::Kind::kWalker)
        _step = named(type.walk, "idle");
    if (type.motion)
        play(type.motion->idle);
    setFrame();
    setPose();
}

float Vehicle::restOf(const std::string &node) const {
    const int bone = node.empty() ? -1 : _type->skeleton.find(node);
    return bone < 0 ? 0 : _type->facing[size_t(bone)];
}

// Vehicles' seats' limits are from the way it goes, buildings' from where
// the turret points at rest.
float Vehicle::acrossOf(const Seat &seat) const {
    return _type->isBuilding() ? seat.yaw + restOf(seat.type->turretNode) : seat.yaw;
}

gfx::Vec3 Vehicle::middle() const {
    return _middle;
}

bool Vehicle::isEmpty() const {
    return std::all_of(_seats.begin(), _seats.end(), [](const Seat &seat) { return seat.rider < 0; });
}

int Vehicle::freeSeat() const {
    return seatOf(-1);
}

int Vehicle::seatOf(int fighter) const {
    for (size_t i = 0; i < _seats.size(); ++i)
        if (_seats[i].rider == fighter)
            return int(i);
    return -1;
}

std::vector<VehicleEvent> Vehicle::takeEvents() {
    return std::exchange(_events, {});
}

float Vehicle::takeCrash() {
    return std::exchange(_crash, 0.0f);
}

bool Vehicle::hurt(float amount) {
    if (!alive() || !_type->breaks)
        return false;
    _health = std::min(_health - amount, _type->maxHealth);
    if (_health > 0)
        return false;
    _health = 0;
    _deadTime = 0;
    // Walkers fall over first, and what flies comes down.
    const Animation *falls = _type->kind == VehicleClass::Kind::kWalker ? named(_type->walk, "death01")
                             : _type->motion ? named(_type->walk, _type->motion->death.c_str())
                                             : nullptr;
    _dying = falls != nullptr || (_type->kind == VehicleClass::Kind::kFlyer && _flight != Flight::kLanded);
    if (falls) {
        _step = falls;
        _stepAt = 0;
        _velocity = {};
    }
    return true;
}

void Vehicle::heal(float amount) {
    if (alive())
        _health = std::min(_health + amount, _type->maxHealth);
}

bool Vehicle::rebuild(float amount) {
    if (alive() || !_type->isBuilding())
        return false;
    _rebuilt += amount;
    if (_rebuilt < _type->maxHealth)
        return false;
    restore();
    return true;
}

void Vehicle::restore() {
    _rebuilt = 0;
    _health = _type->maxHealth;
    _dying = false;
    if (_type->motion)
        play(_type->motion->mend);
    setPose();
}

bool Vehicle::act() {
    if (_acting || !alive() || !_type->motion || !named(_type->walk, _type->motion->act.c_str()))
        return false;
    play(_type->motion->act);
    _acting = true;
    _events.push_back(VehicleEvent::kAct);
    return true;
}

gfx::Vec3 Vehicle::nodeAt(const std::string &node) const {
    const int bone = node.empty() ? -1 : _type->skeleton.find(node);
    return bone < 0 ? _place : gfx::transformPoint(_frame, originOf(_pose[size_t(bone)]));
}

void Vehicle::play(const std::string &animation) {
    _step = animation.empty() ? nullptr : named(_type->walk, animation.c_str());
    _stepAt = 0;
}

// What stands there and moves: over and over, or once as it's set off, or falls.
void Vehicle::move(float seconds) {
    const MotionClass &motion = *_type->motion;
    if (!_step) {
        _pause -= seconds;
        if (_pause <= 0 && !motion.idle.empty())
            play(motion.idle);
        return;
    }
    const float from = _stepAt;
    const float last = float(_step->frames - 1);
    _stepAt = std::min(from + seconds * kFrameRate, last);
    const float strikes = motion.strikesAt * kFrameRate;
    if (_acting && motion.isTrap && from < strikes && _stepAt >= strikes)
        _events.push_back(VehicleEvent::kTrap);
    setPose();
    if (_stepAt < last)
        return;
    if (_dying) {
        _dying = false;
        return;
    }
    if (std::exchange(_acting, false) && motion.isTrap) {
        _health = 0;
        _deadTime = 0;
        return;
    }
    _step = nullptr;
    _pause = motion.pause;
}

void Vehicle::push(const gfx::Vec3 &velocity) {
    if (!_type->isBuilding() && _type->kind != VehicleClass::Kind::kWalker)
        _velocity = plus(_velocity, velocity);
}

void Vehicle::comeDown(float height) {
    _place[1] += height;
    _flight = Flight::kLanding;
    _share = 0.24f; // too late to go up again
    setFrame();
}

void Vehicle::update(float seconds, const Controls *controls, const Obstacles &world, std::optional<float> water) {
    static const Controls kNone{};
    const Controls &by = controls && alive() ? *controls : kNone;
    if (!alive())
        _deadTime += seconds;
    else
        heal(_type->addHealth * seconds);
    for (Seat &seat : _seats)
        for (Gun &gun : seat.guns)
            for (Gun::Aim &aim : gun.aims)
                for (float &recoil : aim.recoil)
                    recoil *= std::max(0.0f, 1 - 4 * seconds); // (0x4d1980)
    if (!alive() && !_dying)
        return;
    switch (_type->kind) {
    case VehicleClass::Kind::kHover:
        drive(seconds, by, world, water);
        break;
    case VehicleClass::Kind::kFlyer:
        fly(seconds, by, world, water);
        break;
    case VehicleClass::Kind::kWalker:
        stride(seconds, by, world);
        break;
    case VehicleClass::Kind::kBuilding:
        if (_type->motion)
            move(seconds);
        return; // or only its riders move it
    }
    // Legs aren't for swimming.
    if (alive() && _type->waterInterval > 0 && water && _place[1] < *water - 1) {
        _waterTime += seconds;
        if (_waterTime >= _type->waterInterval) {
            _waterTime = 0;
            _crash += _type->waterDamage;
        }
    }
    setFrame();
    setPose();
}

// (0x473250)
void Vehicle::drive(float seconds, const Controls &controls, const Obstacles &world, std::optional<float> water) {
    const VehicleClass &type = *_type;
    const float forward = std::clamp(controls.forward, -1.0f, 1.0f);
    const float strafe = std::clamp(controls.strafe, -1.0f, 1.0f); // to the right
    if (type.springs.empty())
        lift(seconds, world, water);
    else
        spring(seconds, world, water);

    const float amount = std::max(std::abs(forward), std::abs(strafe));
    _thrust = amount;
    const gfx::Mat4 turn = turnOf(_yaw, _pitch, 0);
    const gfx::Vec3 ahead = axisOf(turn, 2);
    const gfx::Vec3 left = axisOf(turn, 0);
    const float rate = (type.deceleration + (type.acceleration - type.deceleration) * amount) * seconds * _grounded;
    const float speed = dot(_velocity, ahead);
    const float wanted = forward * (forward > 0 ? type.forwardSpeed : type.reverseSpeed);
    _velocity = along(_velocity, ahead, std::clamp(wanted - speed, -rate, rate));
    const float aside = dot(_velocity, left);
    const bool strafes = type.strafeSpeed > 0;
    const float grip = strafes ? rate : type.traction * seconds * _grounded;
    _velocity = along(_velocity, left, std::clamp(-strafe * type.strafeSpeed - aside, -grip, grip));

    // What can't go sideways turns instead.
    const float most = type.spinRate + (type.turnRate - type.spinRate) * amount;
    float across = most > 0 ? std::clamp(controls.turn / (seconds * most), -1.0f, 1.0f) : 0;
    if (!strafes)
        across = (1 - std::abs(strafe)) * across - strafe;
    _yawRate += (across * most - _yawRate) * ease(type.turnFilter, seconds);
    _yaw = std::remainder(_yaw + _yawRate * seconds, 2 * kPi);

    const float fastest = std::max(type.forwardSpeed, 1.0f);
    const float leaning = ease(type.bankFilter, seconds);
    _leanPitch += (-forward * type.thrustPitch - _leanPitch) * leaning;
    _leanRoll += (-strafe * type.strafeRoll + type.bank * _yawRate * speed / fastest - _leanRoll) * leaning;

    _place = along(_place, _velocity, seconds);
    bump(world, false);
}

// Held up by balls on springs.
void Vehicle::spring(float seconds, const Obstacles &world, std::optional<float> water) {
    const VehicleClass &type = *_type;
    const float gravity = type.gravity + (1 - type.gravity) * _grounded;
    _velocity[1] -= kGravity * gravity * seconds;
    const float level = ease(type.levelSpring, seconds);
    _pitch -= _pitch * level * (1 - _grounded);
    _roll -= _roll * level * (1 - _grounded);

    const gfx::Mat4 frame = _frame;
    bool touches = false;
    float deepest = 0;
    const float falling = _velocity[1];
    float pitching = 0;
    float rolling = 0;
    for (const VehicleClass::SpringBody &each : type.springs) {
        const gfx::Vec3 centre = gfx::transformPoint(frame, each.place);
        float depth = 0;
        for (const Contact &contact : world.ball(centre, each.radius, Stops::kVehicles))
            if (contact.normal[1] > kGround)
                depth = std::max(depth, contact.depth);
        if (water)
            depth = std::max(depth, *water - (centre[1] - each.radius));
        if (depth <= 0)
            continue;
        touches = true;
        const float size = std::max(each.length, 0.05f);
        const float in = std::min(1.0f, depth / size);
        deepest = std::max(deepest, depth - size);
        _velocity[1] += (type.velocitySpring * in - type.velocityDamp * falling * (1 - in)) * seconds;
        pitching -= each.pitch * type.pitchSpring * in;
        rolling += each.roll * type.rollSpring * in;
    }
    if (deepest > 0) { // right in: the ground itself holds it
        _place[1] += deepest;
        _velocity[1] = std::max(_velocity[1], _velocity[1] * 0.5f);
    }
    _grounded = touches ? 1 : 0;
    _pitchRate += (pitching - type.pitchDamp * _pitchRate) * seconds;
    _rollRate += (rolling - type.rollDamp * _rollRate) * seconds;
    constexpr float kSteepest = 0.8f;
    _pitch = std::clamp(_pitch + _pitchRate * seconds, -kSteepest, kSteepest);
    _roll = std::clamp(_roll + _rollRate * seconds, -kSteepest, kSteepest);
}

// Held up at a height, by a ray down.
void Vehicle::lift(float seconds, const Obstacles &world, std::optional<float> water) {
    const VehicleClass &type = *_type;
    const float set = std::max(type.altitude, 0.05f);
    const float height = heightOver(world, water, 10 * set);
    _grounded = std::clamp(1 - (height - set) / (9 * set), 0.0f, 1.0f);
    const float gravity = type.gravity + (1 - type.gravity) * _grounded;
    const float up = (set - height) * type.liftSpring + _grounded * kGravity - _velocity[1] * type.liftDamp;
    _velocity[1] += (std::max(up, 0.0f) - kGravity * gravity) * seconds;
    if (height < 0)
        _place[1] -= height;
    // Along the ground, by how high that is ahead and beside.
    const gfx::Mat4 turn = turnOf(_yaw, 0, 0);
    const float reach = type.radius * 0.6f;
    const auto at = [&](size_t axis, float by) {
        const gfx::Vec3 from = plus(along(_place, axisOf(turn, axis), by), {0, 2, 0});
        const auto hit = world.ray(from, plus(from, {0, -8, 0}), Stops::kVehicles);
        float ground = hit ? hit->point[1] : _place[1] - set;
        if (water)
            ground = std::max(ground, *water);
        return ground;
    };
    const float slope = maths::atan2(at(2, reach) - at(2, -reach), 2 * reach);
    const float over = maths::atan2(at(0, -reach) - at(0, reach), 2 * reach);
    const float level = ease(type.levelSpring, seconds);
    _pitch += (slope - _pitch) * level;
    _roll += (over - _roll) * level;
}

float Vehicle::heightOver(const Obstacles &world, std::optional<float> water, float reach) const {
    constexpr float kFrom = 2;
    const gfx::Vec3 from = plus(_place, {0, kFrom, 0});
    float height = reach;
    if (const auto hit = world.ray(from, plus(from, {0, -reach - kFrom, 0}), Stops::kVehicles))
        height = _place[1] - hit->point[1];
    if (water)
        height = std::min(height, _place[1] - *water);
    return height;
}

// (0x465650)
void Vehicle::fly(float seconds, const Controls &controls, const Obstacles &world, std::optional<float> water) {
    const VehicleClass &type = *_type;
    const float height = heightOver(world, water, type.takeoffHeight + 20) - type.landedHeight;
    const bool pressed = controls.jump && !_jumpWas;
    _jumpWas = controls.jump;
    if (_dying) { // spins down
        _velocity[1] -= kGravity * seconds;
        _leanRoll += 3 * seconds;
        _place = along(_place, _velocity, seconds);
        if (height <= 0.5f || _deadTime > 4 || !world.ball(middle(), type.radius * 0.5f, Stops::kVehicles).empty())
            _dying = false;
        return;
    }
    if (pressed && _flight == Flight::kLanded) {
        _flight = Flight::kTakingOff;
        _events.push_back(VehicleEvent::kTakeOff);
    } else if (pressed && _flight == Flight::kFlying) {
        _flight = Flight::kLanding;
    } else if (pressed && _flight == Flight::kLanding) {
        _flight = Flight::kTakingOff;
    }
    if (_flight == Flight::kFlying && driver() < 0) // nobody holds it up
        _flight = Flight::kLanding;

    if (_flight == Flight::kLanded) {
        _velocity = {};
        _thrust = 0;
        _pitch -= _pitch * ease(4, seconds);
        _roll -= _roll * ease(4, seconds);
        _leanPitch = _leanRoll = 0;
        if (height > 0.05f) // its ground was taken away
            _place[1] -= std::min(height, 4 * seconds);
        return;
    }
    const bool changing = _flight != Flight::kFlying;
    if (_flight == Flight::kTakingOff) {
        _share = std::min(1.0f, _share + seconds / std::max(type.takeoffTime, 0.1f));
        if (_share >= 1 && height > type.takeoffHeight)
            _flight = Flight::kFlying;
    } else if (_flight == Flight::kLanding) {
        _share = std::max(0.0f, _share - seconds / std::max(type.landingTime, 0.1f));
    }
    const float throttle = std::clamp(controls.forward, -1.0f, 1.0f);
    const float strafe = std::clamp(controls.strafe, -1.0f, 1.0f);
    const float wanted = throttle >= 0 ? type.midSpeed + (type.maxSpeed - type.midSpeed) * throttle
                                       : type.midSpeed + (type.midSpeed - type.minSpeed) * throttle;
    _thrust = type.maxSpeed > 0 ? std::clamp(_speed / type.maxSpeed, 0.0f, 1.0f) : 0;
    approach(_speed, wanted, type.acceleration * seconds);
    approach(_strafe, strafe * type.strafeSpeed, type.acceleration * seconds);

    const auto share = [&](float moved, float most) {
        return most > 0 ? std::clamp(moved / (seconds * most), -1.0f, 1.0f) : 0;
    };
    const float across = share(controls.turn, type.turnRate);
    const float up = share(controls.look, type.pitchRate);
    _yawRate += (across * type.turnRate * _share - _yawRate) * ease(type.turnFilter, seconds);
    _pitchRate += (up * type.pitchRate * _share - _pitchRate) * ease(type.pitchFilter, seconds);
    _yaw = std::remainder(_yaw + _yawRate * seconds, 2 * kPi);
    constexpr float kSteepest = 1.4f;
    _pitch = std::clamp(_pitch + _pitchRate * seconds, -kSteepest, kSteepest);
    if (changing)
        _pitch -= _pitch * ease(2, seconds) * (1 - _share);
    const float bank = type.turnRate > 0 ? _yawRate / type.turnRate * type.bank : 0;
    _leanRoll += (bank - strafe * type.strafeRoll - _leanRoll) * ease(type.bankFilter, seconds);
    _leanPitch += (-throttle * type.thrustPitch - _leanPitch) * ease(type.bankFilter, seconds);

    const gfx::Mat4 turn = turnOf(_yaw, _pitch, 0);
    _velocity = along(times(axisOf(turn, 2), _speed), axisOf(turn, 0), -_strafe);
    if (changing) {
        _velocity[0] *= _share;
        _velocity[2] *= _share;
        _velocity[1] *= _share;
        const float rise = std::clamp(height / std::max(type.takeoffHeight, 0.1f), 0.0f, 1.0f) * 0.875f + 0.125f;
        _velocity[1] += _flight == Flight::kTakingOff ? (1.25f - rise) * type.takeoffSpeed
                                                      : -rise * type.landingSpeed * (1 - _share);
    }
    const float before = _place[1];
    _place = along(_place, _velocity, seconds);
    bump(world, true);
    // Down, or as far as its shape lets it.
    const bool rests = height < type.landedHeight + 2 && _place[1] > before - 0.1f * seconds;
    if (_flight == Flight::kLanding && _share <= 0 && (height <= 0.2f || rests)) {
        _flight = Flight::kLanded;
        _place[1] -= std::min(height, 0.2f);
        _speed = _strafe = 0;
        _yawRate = _pitchRate = 0;
        _events.push_back(VehicleEvent::kLand);
    }
}

// Which animation follows, once one has ended (0x499580).
void Vehicle::nextStep(bool walking, float turn) {
    const AnimationSet &set = _type->walk;
    const Animation *next = nullptr;
    switch (_stance) {
    case Stance::kIdle:
        if (walking) {
            next = named(set, "idle_to_leftfoot");
            _stance = Stance::kLeft;
        } else if (std::abs(turn) > 0.1f) {
            next = named(set, turn > 0 ? "turnl" : "turnr");
        }
        break;
    case Stance::kLeft:
        next = named(set, walking ? "walk_leftfoot_rightfoot" : "leftfoot_to_idle");
        _stance = walking ? Stance::kRight : Stance::kIdle;
        break;
    case Stance::kRight:
        next = named(set, walking ? "walk_rightfoot_leftfoot" : "rightfoot_to_idle");
        _stance = walking ? Stance::kLeft : Stance::kIdle;
        break;
    }
    if (_stance != Stance::kIdle)
        _events.push_back(VehicleEvent::kStep);
    _step = next ? next : named(set, "idle");
    _stepAt = 0;
}

// Its animations carry it (0x499da0).
void Vehicle::stride(float seconds, const Controls &controls, const Obstacles &world) {
    const VehicleClass &type = *_type;
    if (_dying) {
        _stepAt += seconds * kFrameRate;
        if (!_step || _stepAt >= float(_step->frames - 1)) {
            _stepAt = _step ? float(_step->frames - 1) : 0;
            _dying = false;
        }
        return;
    }
    const float forward = std::clamp(controls.forward, -1.0f, 1.0f);
    const float most = std::max(type.standingTurn, 0.01f);
    const float across = std::clamp(controls.turn / (seconds * most), -1.0f, 1.0f);
    const float turn = std::clamp(across - controls.strafe, -1.0f, 1.0f);
    const bool walking = std::abs(forward) > 0.1f;
    _yawRate += (turn * most - _yawRate) * ease(6, seconds);
    _yaw = std::remainder(_yaw + _yawRate * seconds, 2 * kPi);
    _thrust = std::max(std::abs(forward), std::abs(turn) * 0.5f);

    const bool idles = _stance == Stance::kIdle;
    if (!_step || (idles && (walking || std::abs(turn) > 0.1f) && _step == named(type.walk, "idle")))
        nextStep(walking, turn);
    if (_step) {
        const float rate = _stance == Stance::kIdle ? 1 : std::max(std::abs(forward), 0.5f) * type.animationSpeed;
        const float from = _stepAt;
        const float last = float(_step->frames - 1);
        constexpr float kLifts = 0.25f; // of a step
        _stepAt = std::min(_stepAt + seconds * kFrameRate * rate, last);
        const gfx::Vec3 moved = minus(rootAt(*_step, type.skeleton, _stepAt), rootAt(*_step, type.skeleton, from));
        const gfx::Mat4 way = turnOf(_yaw, 0, 0);
        const float sign = forward < 0 ? -1.0f : 1.0f;
        _velocity = times(plus(times(axisOf(way, 0), moved[0]), times(axisOf(way, 2), moved[2] * sign)), 1 / seconds);
        if (_stance != Stance::kIdle && from < last * kLifts && _stepAt >= last * kLifts)
            _events.push_back(VehicleEvent::kLift);
        if (_stepAt >= last)
            nextStep(walking, turn);
    }
    const gfx::Vec3 before = _place;
    _place = plus(_place, {_velocity[0] * seconds, 0, _velocity[2] * seconds});
    bump(world, false);
    // Its feet follow the ground.
    constexpr float kStepUp = 3;
    constexpr float kFall = 12;
    const gfx::Vec3 from = plus(_place, {0, kStepUp, 0});
    const auto ground = world.ray(from, plus(from, {0, -40, 0}), Stops::kVehicles);
    if (!ground || ground->normal[1] < kGround) {
        _place = before;
        return;
    }
    approach(_place[1], ground->point[1], kFall * seconds);
    _place[1] = std::max(_place[1], ground->point[1]);
}

// Off what it runs into, which hurts when it's fast.
void Vehicle::bump(const Obstacles &world, bool ground) {
    const bool walks = _type->kind == VehicleClass::Kind::kWalker;
    const gfx::Mat4 turn = turnOf(_yaw, _pitch, _roll);
    for (const VehicleClass::Bumper &each : _type->bumpers) {
        const gfx::Vec3 centre = plus(_place, turned(turn, each.place));
        for (const Contact &contact : world.ball(centre, each.radius, Stops::kVehicles)) {
            gfx::Vec3 out = contact.normal;
            if (!ground && out[1] > kGround)
                continue;
            if (walks) {
                if (std::abs(out[1]) > kGround || each.place[1] < each.radius + 0.5f)
                    continue; // a foot
                out = unit({out[0], 0, out[2]});
            }
            _place = along(_place, out, contact.depth);
            const float into = -dot(_velocity, out);
            if (into <= 0)
                continue;
            _velocity = along(_velocity, out, into);
            if (_type->kind == VehicleClass::Kind::kFlyer)
                _speed *= std::max(0.0f, 1 - into / std::max(std::abs(_speed), 1.0f));
            if (const float over = into - _type->crashSpeed; over > 0 && !walks) {
                _crash += over * over * _type->crashScale;
                _events.push_back(VehicleEvent::kCrash);
            }
        }
    }
}

void Vehicle::lookTo(Seat &seat, float seconds, const Controls &controls) const {
    const SeatClass &type = *seat.type;
    const bool driver = seat.type == &_type->seats.front() && !_type->isBuilding();
    const float turning = driver ? 0 : _yawRate * seconds; // the vehicle's own is taken along
    seat.pitch = std::clamp(seat.pitch - controls.look, type.limits.pitch[0],
                            std::max(type.limits.pitch[0], type.limits.pitch[1]));
    seat.yaw = keepWithin(seat.yaw + controls.turn - turning, type.limits.yaw);
}

void Vehicle::aim(Seat &seat, float seconds, const Controls &controls, const gfx::Vec3 &at) {
    lookTo(seat, seconds, controls);
    // Each aimer turns towards it, by its own speed (0x4d1980).
    constexpr float kPitchSpeed = 1;
    constexpr float kYawSpeed = 2;
    const gfx::Vec3 inside = gfx::transformPoint(undone(_frame), at);
    for (Gun &gun : seat.guns)
        for (size_t i = 0; i < gun.type->aimers.size(); ++i) {
            const AimerClass &type = gun.type->aimers[i];
            Gun::Aim &aim = gun.aims[i];
            const int bone = type.node.empty() ? -1 : _type->skeleton.find(type.node);
            if (bone < 0)
                continue;
            // The way there, from the aimer as it is without its own turn.
            const gfx::Mat4 &turnNow = _spin[size_t(bone)];
            const float rest = _type->facing[size_t(bone)];
            const gfx::Mat4 own = turnOf(rest + aim.yaw, -aim.pitch, 0);
            const gfx::Mat4 plain = gfx::multiply(turnNow, undone(gfx::multiply(own, undone(turnOf(rest, 0, 0)))));
            const gfx::Mat4 base = gfx::multiply(plain, turnOf(rest, 0, 0));
            const gfx::Vec3 way = turned(undone(base), minus(inside, originOf(_pose[size_t(bone)])));
            const float yaw = keepWithin(maths::atan2(way[0], way[2]), type.limits.yaw);
            const float pitch = std::clamp(-maths::atan2(way[1], maths::hypot(way[0], way[2])), type.limits.pitch[0],
                                           std::max(type.limits.pitch[0], type.limits.pitch[1]));
            approach(aim.yaw, yaw, kYawSpeed * seconds);
            approach(aim.pitch, pitch, kPitchSpeed * seconds);
        }
    setPose();
}

void Vehicle::keepBetween(float seconds, float lowest, float highest) {
    if (_type->kind != VehicleClass::Kind::kFlyer || _flight == Flight::kLanded || !alive())
        return;
    if (_place[1] > highest) {
        _place[1] = highest;
        _velocity[1] = std::min(_velocity[1], 0.0f);
        _pitch = std::min(_pitch, 0.0f);
    } else if (_place[1] < lowest && _flight == Flight::kFlying) {
        constexpr float kClimb = 10; // metres a second
        _place[1] = std::min(lowest, _place[1] + (kClimb + std::max(-_velocity[1], 0.0f)) * seconds);
        _velocity[1] = std::max(_velocity[1], kClimb);
    }
    setFrame();
}

void Vehicle::setFrame() {
    if (_type->isBuilding()) {
        _frame = _rest;
        _middle = gfx::transformPoint(_frame, {0, _type->height / 2, 0});
        return;
    }
    _frame = turnOf(_yaw, _pitch + _leanPitch, _roll + _leanRoll);
    _frame[12] = _place[0];
    _frame[13] = _place[1];
    _frame[14] = _place[2];
    _middle = gfx::transformPoint(_frame, {0, _type->height / 2, 0});
}

void Vehicle::setPose() {
    const Skeleton &skeleton = _type->skeleton;
    if (_step) {
        std::vector<gfx::Mat4> locals = _step->locals(skeleton, _stepAt);
        if (_type->kind == VehicleClass::Kind::kWalker && !locals.empty() && !_dying && alive()) {
            // How far that goes is how far the whole of it has gone.
            gfx::Mat4 &root = locals[rootOf(skeleton)];
            root[12] = 0;
            root[14] = 0;
        }
        _pose = skeleton.pose(locals);
    } else {
        _pose = skeleton.restPose();
    }
    _spin.assign(_pose.size(), kPlain);
    const auto turnBone = [&](const std::string &node, float yaw, float pitch) {
        const int bone = node.empty() ? -1 : skeleton.find(node);
        if (bone < 0 || (yaw == 0 && pitch == 0))
            return;
        const gfx::Mat4 spin = _spin[size_t(bone)];
        const float rest = _type->facing[size_t(bone)];
        const gfx::Mat4 own = gfx::multiply(turnOf(rest + yaw, -pitch, 0), undone(turnOf(rest, 0, 0)));
        const gfx::Mat4 by = gfx::multiply(gfx::multiply(spin, own), undone(spin));
        const gfx::Vec3 at = originOf(_pose[size_t(bone)]);
        for (size_t i = 0; i < _pose.size(); ++i) {
            int up = int(i);
            while (up >= 0 && up != bone)
                up = skeleton.bones[size_t(up)].parent;
            if (up != bone)
                continue;
            const gfx::Vec3 to = plus(at, turned(by, minus(originOf(_pose[i]), at)));
            _pose[i] = gfx::multiply(by, _pose[i]);
            _pose[i][12] = to[0];
            _pose[i][13] = to[1];
            _pose[i][14] = to[2];
            _spin[i] = gfx::multiply(by, _spin[i]);
        }
    };
    for (const Seat &seat : _seats) {
        const float across = std::remainder(acrossOf(seat) - restOf(seat.type->turretNode), 2 * kPi);
        turnBone(seat.type->turretNode, across * seat.type->yawFactor, seat.pitch * seat.type->pitchFactor);
        for (const Gun &gun : seat.guns)
            for (size_t i = 0; i < gun.aims.size(); ++i) {
                const AimerClass &aimer = gun.type->aimers[i];
                turnBone(aimer.node, gun.aims[i].yaw, gun.aims[i].pitch);
                for (size_t j = 0; j < aimer.barrels.size(); ++j)
                    if (const int bone = skeleton.find(aimer.barrels[j].node);
                        bone >= 0 && gun.aims[i].recoil[j] > 0.001f) {
                        const gfx::Vec3 back = times(pointingOf(bone), -gun.aims[i].recoil[j]);
                        for (size_t axis = 0; axis < 3; ++axis)
                            _pose[size_t(bone)][12 + axis] += back[axis];
                    }
            }
    }
    _moved.reset();
}

// A walker's shapes as its legs are now.
std::shared_ptr<const CollisionWorld> Vehicle::movedShapes() const {
    const Skeleton &skeleton = _type->skeleton;
    CollisionWorld moved;
    for (size_t i = 0; i < _type->shapes.size(); ++i) {
        const int bone = skeleton.find(_type->shapes[i].bone);
        if (_type->stops[i])
            moved.addShape(_type->shapes[i], bone >= 0 ? _pose[size_t(bone)] : kPlain, _type->stops[i], 0);
    }
    moved.finish();
    return std::make_shared<const CollisionWorld>(std::move(moved));
}

// Which way a bone points, in the vehicle's space.
gfx::Vec3 Vehicle::pointingOf(int bone) const {
    return axisOf(gfx::multiply(_spin[size_t(bone)], turnOf(_type->facing[size_t(bone)], 0, 0)), 2);
}

const CollisionWorld *Vehicle::solid() const {
    if (!isSolid())
        return nullptr;
    if (!alive() && !_dying)
        return _type->wreckSolid.get();
    if (_type->kind != VehicleClass::Kind::kWalker)
        return _type->solid.get();
    if (!_moved)
        _moved = movedShapes();
    return _moved.get();
}

std::optional<RayHit> Vehicle::ray(const gfx::Vec3 &from, const gfx::Vec3 &to, Stops what) const {
    const CollisionWorld *in = solid();
    if (!in)
        return std::nullopt;
    // Most rays go nowhere near it.
    const gfx::Vec3 centre = middle();
    const gfx::Vec3 way = minus(to, from);
    const float size = dot(way, way);
    const float at = size > 0 ? std::clamp(dot(minus(centre, from), way) / size, 0.0f, 1.0f) : 0;
    const float reach = _type->radius + _type->height;
    const gfx::Vec3 off = minus(along(from, way, at), centre);
    if (dot(off, off) > reach * reach)
        return std::nullopt;
    const gfx::Mat4 inside = undone(_frame);
    std::optional<RayHit> hit = in->ray(gfx::transformPoint(inside, from), gfx::transformPoint(inside, to), what);
    if (hit) {
        hit->point = gfx::transformPoint(_frame, hit->point);
        hit->normal = turned(_frame, hit->normal);
    }
    return hit;
}

std::vector<Contact> Vehicle::ball(const gfx::Vec3 &centre, float radius, Stops what) const {
    const CollisionWorld *in = solid();
    if (!in || length(minus(centre, middle())) > _type->radius + _type->height + radius)
        return {};
    std::vector<Contact> out = in->ball(gfx::transformPoint(undone(_frame), centre), radius, what);
    for (Contact &contact : out)
        contact.normal = turned(_frame, contact.normal);
    return out;
}

gfx::Mat4 Vehicle::seatFrame(const Seat &seat) const {
    const int bone = seat.type->pilotNode.empty() ? -1 : _type->skeleton.find(seat.type->pilotNode);
    return bone < 0 ? _frame : gfx::multiply(_frame, _pose[size_t(bone)]);
}

gfx::Mat4 Vehicle::viewOf(const Seat &seat) const {
    gfx::Mat4 out = gfx::multiply(_frame, turnOf(acrossOf(seat), -seat.pitch, 0));
    for (size_t axis = 12; axis < 15; ++axis)
        out[axis] = 0;
    return out;
}

gfx::Vec3 Vehicle::fromSeat(const Seat &seat, const gfx::Vec3 &offset) const {
    const int bone = seat.type->turretNode.empty() ? -1 : _type->skeleton.find(seat.type->turretNode);
    const gfx::Vec3 base = bone < 0 ? gfx::Vec3{} : originOf(_pose[size_t(bone)]);
    return gfx::transformPoint(_frame, plus(base, turned(turnOf(acrossOf(seat), 0, 0), offset)));
}

Vehicle::Muzzle Vehicle::muzzleOf(const Seat &seat, const Gun &gun, const gfx::Vec3 &at) const {
    const Skeleton &skeleton = _type->skeleton;
    int left = gun.next;
    for (const AimerClass &aimer : gun.type->aimers) {
        if (left >= int(aimer.barrels.size())) {
            left -= int(aimer.barrels.size());
            continue;
        }
        const AimerClass::Barrel &barrel = aimer.barrels[size_t(left)];
        int bone = -1;
        for (const std::string *node : {&barrel.fireNode, &barrel.node, &aimer.node, &seat.type->turretNode})
            if (bone < 0 && !node->empty())
                bone = skeleton.find(*node);
        Muzzle out;
        out.place = bone < 0 ? eyeOf(seat) : gfx::transformPoint(_frame, originOf(_pose[size_t(bone)]));
        const int turns = aimer.node.empty() ? -1 : skeleton.find(aimer.node);
        const gfx::Vec3 pointing = turns < 0 ? axisOf(viewOf(seat), 2) : unit(turned(_frame, pointingOf(turns)));
        // Straight at it, where the barrel points nearly there.
        constexpr float kNear = 0.98f;
        out.way = unit(minus(at, out.place), pointing);
        if (dot(out.way, pointing) < kNear)
            out.way = pointing;
        return out;
    }
    return {eyeOf(seat), axisOf(viewOf(seat), 2)};
}

void Vehicle::shot(Gun &gun) {
    int left = gun.next;
    for (size_t i = 0; i < gun.type->aimers.size(); ++i) {
        const std::vector<AimerClass::Barrel> &barrels = gun.type->aimers[i].barrels;
        if (left < int(barrels.size())) {
            gun.aims[i].recoil[size_t(left)] = barrels[size_t(left)].recoil;
            break;
        }
        left -= int(barrels.size());
    }
    if (const int count = barrelsOf(*gun.type); count > 0)
        gun.next = (gun.next + 1) % count;
}

} // namespace reluva::zero
