// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/battle/soldier.h"

#include "common/maths.h"
#include "engines/zero/battle/vectors.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace reluva::zero {

namespace {

constexpr float kCircle = 2 * std::numbers::pi_v<float>;
constexpr float kLongestStep = 1.0f / 60;
constexpr float kGravity = 18; // metres a second, a second (0x486d60)
constexpr float kThrownGravity = 13.5f;
constexpr float kStanding = 0.6f;     // a contact's normal's y: ground, not a wall (0x4840d0)
constexpr float kFlatEnough = 0.75f;  // the ground's, to brake and start on
constexpr float kBall = 0.57f;        // the balls soldiers meet the world as (0x489060)
constexpr float kSink = 0.02f;        // how far they're left in the ground, to keep touching it
constexpr float kLowestPitch = -0.8f; // (0x48d690)
constexpr float kHighestPitch = 1.1f;
constexpr float kPronePitch = 0.4f;
constexpr float kRollTime = 0.75f * 35 / 30; // most of its animation
constexpr float kHoldTime = 0.35f;
constexpr float kFoldTime = 1;
constexpr float kLowest = -500;

/** How each state answers the controls (0x48f710). */
struct Answer {
    float forward;
    float strafe;
    float turn;
    float traction;
};

Answer answerOf(SoldierState state) {
    switch (state) {
    case SoldierState::kCrouch:
        return {0.7f, 0.6f, 1, 1.2f};
    case SoldierState::kProne:
        return {0.3f, 0.2f, 0.5f, 1.2f};
    case SoldierState::kDead:
        return {0, 0, 0, 1.2f};
    case SoldierState::kJump:
    case SoldierState::kFall:
        return {0.2f, 0.2f, 0.5f, 1.2f};
    case SoldierState::kThrown:
        return {0, 0, 0.5f, 1.2f};
    case SoldierState::kJet:
        return {2, 2, 1, 0.3f};
    case SoldierState::kLandHard:
        return {0, 0, 0.1f, 0.2f};
    case SoldierState::kLandLight:
        return {0, 0, 0.1f, 0.4f};
    case SoldierState::kRollRight:
    case SoldierState::kRollLeft:
        return {0.07f, 0, 0.6f, 1};
    case SoldierState::kFold:
    case SoldierState::kUnfold:
        return {0, 0, 0, 1.2f};
    default:
        return {1, 1, 1, 1.2f};
    }
}

float across(const gfx::Vec3 &v) {
    return maths::hypot(v[0], v[2]);
}

// `v` moved towards `target` by at most `most`, and never away from it.
float gain(float v, float target, float most) {
    if (target > 0)
        return v < target ? std::min(target, v + most) : v;
    if (target < 0)
        return v > target ? std::max(target, v - most) : v;
    return v;
}

// `v` moved towards 0 by at most `most`.
float slowed(float v, float most) {
    return v > 0 ? std::max(0.0f, v - most) : std::min(0.0f, v + most);
}

} // namespace

Soldier::Soldier(const SoldierClass &type, const gfx::Vec3 &place, float yaw)
    : _type(&type), _place(place), _yaw(yaw), _health(type.maxHealth) {
}

Posture Soldier::posture() const {
    if (_state == SoldierState::kCrouch || _state == SoldierState::kRollRight || _state == SoldierState::kRollLeft)
        return Posture::kCrouch;
    if (_state == SoldierState::kProne || _state == SoldierState::kDead || _state == SoldierState::kLandHard)
        return Posture::kProne;
    return Posture::kStand;
}

float Soldier::height() const {
    static constexpr float kHeights[kPostures] = {1.9f, 1.6f, 0.55f}; // (0x489060)
    if (_state == SoldierState::kBall)
        return _type->ballRadius * 2;
    return kHeights[size_t(posture())];
}

bool Soldier::isAirborne() const {
    return _state == SoldierState::kJump || _state == SoldierState::kThrown || _state == SoldierState::kFall ||
           _state == SoldierState::kJet;
}

bool Soldier::canFire() const {
    switch (_state) {
    case SoldierState::kStand:
    case SoldierState::kCrouch:
    case SoldierState::kProne:
    case SoldierState::kJump:
    case SoldierState::kFall:
    case SoldierState::kJet:
        return true;
    default:
        return false;
    }
}

gfx::Vec3 Soldier::aim() const {
    return {maths::sin(_yaw) * maths::cos(_pitch), maths::sin(_pitch), maths::cos(_yaw) * maths::cos(_pitch)};
}

gfx::Mat4 Soldier::frame() const {
    if (_state == SoldierState::kRide)
        return _seat;
    const float s = maths::sin(_yaw);
    const float c = maths::cos(_yaw);
    return frameOf({c, 0, -s}, {0, 1, 0}, {s, 0, c}, _place);
}

gfx::Vec3 Soldier::eye() const {
    static constexpr gfx::Vec3 kEyes[kPostures] = {
        {0.06f, 1.7f, 0}, {-0.1f, 1.2f, 0}, {0.06f, 0.6f, 0.4f}}; // (0x6d8020)
    return gfx::transformPoint(frame(), kEyes[size_t(posture())]);
}

std::vector<BodyPart> Soldier::body() const {
    const gfx::Mat4 at = frame();
    const auto part = [&](const gfx::Vec3 &low, const gfx::Vec3 &high, float radius, bool head) {
        return BodyPart{gfx::transformPoint(at, low), gfx::transformPoint(at, high), radius, head};
    };
    if (_type->kind == SoldierClass::Kind::kDroideka) {
        const float r = _type->ballRadius;
        return {part({0, r, 0}, {0, std::max(r, height() - r), 0}, r, false)};
    }
    // The sizes are the program's cylinders' (0x489060), here with round ends.
    constexpr float kHead = 0.17f;
    constexpr float kWide = 0.35f;
    switch (posture()) {
    case Posture::kStand:
        return {part({0, 1.75f, 0.03f}, {0, 1.75f, 0.03f}, kHead, true),
                part({0, kWide, 0}, {0, 1.55f - kWide, 0}, kWide, false)};
    case Posture::kCrouch:
        return {part({0, 1.2f, 0.1f}, {0, 1.2f, 0.1f}, kHead, true),
                part({0, kWide, 0}, {0, 0.9f - kWide + 0.1f, 0}, kWide, false)};
    default:
        return {part({0, 0.4f, 0.75f}, {0, 0.4f, 0.75f}, kHead, true),
                part({0, 0.2f, -0.67f}, {0, 0.2f, 0.62f}, 0.25f, false)};
    }
}

std::vector<SoldierEvent> Soldier::takeEvents() {
    return std::exchange(_events, {});
}

void Soldier::enter(SoldierState state) {
    _state = state;
    _stateTime = 0;
}

bool Soldier::hurt(float amount) {
    if (!alive())
        return false;
    _health = std::min(_health - amount, _type->maxHealth);
    if (_health > 0)
        return false;
    _health = 0;
    enter(SoldierState::kDead);
    return true;
}

void Soldier::heal(float amount) {
    if (alive())
        _health = std::min(_health + amount, _type->maxHealth);
}

void Soldier::ride(const gfx::Mat4 &frame, const gfx::Vec3 &aim, const gfx::Vec3 &velocity) {
    if (!alive())
        return;
    if (_state != SoldierState::kRide)
        enter(SoldierState::kRide);
    _seat = frame;
    _place = originOf(frame);
    _velocity = velocity;
    _yaw = maths::atan2(aim[0], aim[2]);
    _pitch = maths::asin(std::clamp(aim[1], -1.0f, 1.0f));
    _onGround = false;
}

void Soldier::alight(const gfx::Vec3 &place, const gfx::Vec3 &velocity) {
    _place = place;
    _velocity = velocity;
    _pitch = std::clamp(_pitch, kLowestPitch, kHighestPitch);
    _airTime = 0;
    if (alive())
        enter(SoldierState::kFall);
}

void Soldier::throwAt(const gfx::Vec3 &velocity, float chance) {
    _chance = chance;
    _velocity = plus(_velocity, velocity);
    _onGround = false;
    if (alive() && _type->kind == SoldierClass::Kind::kSoldier)
        enter(SoldierState::kThrown);
}

bool Soldier::hasRoom(float height, const Obstacles &world) const {
    for (float up = kBall; up <= height - kBall; up += kBall)
        for (const Contact &contact :
             world.ball({_place[0], _place[1] + up + 0.1f, _place[2]}, kBall - 0.1f, Stops::kSoldiers))
            if (contact.normal[1] < 0)
                return false;
    return true;
}

void Soldier::update(float seconds, const Controls &controls, const Obstacles &world, float zoom) {
    if (_state == SoldierState::kRide) { // the vehicle does the rest
        _stateTime += seconds;
        heal(_type->addHealth * seconds);
        return;
    }
    const Answer answer = answerOf(_state);
    if (alive()) {
        const float turn = answer.turn / std::max(zoom, 1.0f);
        _yaw = std::remainder(_yaw + controls.turn * turn, kCircle);
        const bool prone = _state == SoldierState::kProne;
        _pitch = std::clamp(_pitch + controls.look * turn, prone ? -kPronePitch : kLowestPitch,
                            prone ? kPronePitch : kHighestPitch);
        heal(_type->addHealth * seconds);
    }
    _jumpPressed = controls.jump && !_jumpWas;
    _jumpWas = controls.jump;
    while (seconds > 0) {
        const float part = std::min(seconds, kLongestStep);
        step(part, controls, world);
        _jumpPressed = false;
        seconds -= part;
        if (seconds < 1e-6f)
            break;
    }
}

void Soldier::step(float seconds, const Controls &controls, const Obstacles &world) {
    _stateTime += seconds;
    _airTime = _onGround ? 0 : _airTime + seconds;
    if (alive())
        changeState(seconds, controls, world);
    if (_state == SoldierState::kJet)
        flyJet(seconds, controls);
    else if (_type->jet != SoldierClass::Jet::kNone)
        _jetFuel = std::min(1.0f, _jetFuel + _type->jetRecharge * seconds);
    if (_state == SoldierState::kBall)
        rollBall(seconds, controls);
    else
        walk(seconds, controls);
    const bool was = _onGround;
    _place = along(_place, _velocity, seconds);
    meetWorld(world);
    if (was && !_onGround && !isAirborne())
        keepToGround(world);
    if (_place[1] < kLowest && alive())
        hurt(_health + 1);
}

void Soldier::changeState(float seconds, const Controls &controls, const Obstacles &world) {
    if (_type->kind == SoldierClass::Kind::kDroideka) {
        _postureTime = controls.posture ? _postureTime + seconds : 0;
        changeDroideka(controls);
        _postureWas = controls.posture;
        return;
    }
    if (isAirborne())
        changeInAir(controls);
    else
        changeOnGround(controls, world);
    if (_state == SoldierState::kStand || _state == SoldierState::kCrouch || _state == SoldierState::kProne) {
        _postureTime = controls.posture ? _postureTime + seconds : 0;
        takePosture(controls, world);
    }
    _postureWas = controls.posture;
}

// A tap goes between standing and crouching, or gets up; holding it goes
// down flat (0x490851).
void Soldier::takePosture(const Controls &controls, const Obstacles &world) {
    const bool tapped = !controls.posture && _postureWas && !_postureUsed;
    if (!controls.posture)
        _postureUsed = false;
    const bool held = controls.posture && !_postureUsed && _postureTime >= kHoldTime;
    if (held && _state != SoldierState::kProne) {
        enter(SoldierState::kProne);
        _events.push_back(SoldierEvent::kWentProne);
        _postureUsed = true;
    } else if (tapped && _state == SoldierState::kStand) {
        enter(SoldierState::kCrouch);
        _events.push_back(SoldierEvent::kCrouched);
    } else if (tapped) {
        getUp(world);
    }
}

void Soldier::getUp(const Obstacles &world) {
    if (hasRoom(1.9f, world))
        enter(SoldierState::kStand);
    else if (_state == SoldierState::kProne && hasRoom(1.6f, world))
        enter(SoldierState::kCrouch);
    else
        return;
    _events.push_back(SoldierEvent::kStood);
}

void Soldier::changeOnGround(const Controls &controls, const Obstacles &world) {
    constexpr float kFallAfter = 1; // seconds off the ground
    constexpr float kJumpWithin = 0.3f;
    if (_airTime > kFallAfter) {
        enter(SoldierState::kFall);
        return;
    }
    const float speed2 = dot(_velocity, _velocity);
    switch (_state) {
    case SoldierState::kLandHard:
        if ((_stateTime > 0.5f && speed2 < 16) || _stateTime > 2.5f)
            enter(SoldierState::kStand);
        return;
    case SoldierState::kLandLight:
        if ((_onGround && speed2 < 0.36f) || _stateTime > 1)
            enter(SoldierState::kStand);
        return;
    case SoldierState::kRollRight:
    case SoldierState::kRollLeft:
        if (_stateTime > kRollTime)
            enter(_before);
        return;
    default:
        break;
    }
    constexpr float kSoonest = 0.5f; // seconds since the last change
    if (!_jumpPressed || _airTime > kJumpWithin)
        return;
    const bool sideways = std::abs(controls.strafe) > 0.9f && std::abs(controls.strafe) > std::abs(controls.forward);
    if (sideways && _state != SoldierState::kProne) {
        _before = _state;
        enter(controls.strafe > 0 ? SoldierState::kRollRight : SoldierState::kRollLeft);
        _events.push_back(SoldierEvent::kRolled);
    } else if (_stateTime > kSoonest) {
        if (_state == SoldierState::kStand)
            jump(controls);
        else
            getUp(world);
    }
}

void Soldier::jump(const Controls &controls) {
    const gfx::Vec3 forward{maths::sin(_yaw), 0, maths::cos(_yaw)};
    _velocity[1] = _type->jump;
    _velocity = along(_velocity, forward, controls.forward * _type->speed * 0.25f); // (0x4862e0)
    _onGround = false;
    enter(SoldierState::kJump);
    _events.push_back(SoldierEvent::kJumped);
}

void Soldier::changeInAir(const Controls &controls) {
    constexpr float kLandAfter = 0.3f;
    if (_onGround && (_state == SoldierState::kJet || _stateTime > kLandAfter)) {
        _events.push_back(SoldierEvent::kLanded);
        if (_state != SoldierState::kThrown) {
            enter(SoldierState::kStand);
            return;
        }
        // Thrown fast enough they come down flat, and in between, mostly (0x490e57).
        constexpr float kLightly = 0.3f;
        const float fast = across(_velocity) * across(_velocity);
        const bool flat = fast > 36 || (fast > 9 && _chance > kLightly);
        enter(flat ? SoldierState::kLandHard : SoldierState::kLandLight);
        return;
    }
    if (_jumpPressed && _state != SoldierState::kThrown && _state != SoldierState::kJet)
        startJet(controls);
}

// Thrown up and the way they're going (0x486ab0).
void Soldier::startJet(const Controls &controls) {
    if (_type->jet == SoldierClass::Jet::kNone || _jetFuel < _type->jetLeast)
        return;
    _jetFuel = std::max(0.0f, _jetFuel - _type->jetInitialCost);
    const float s = maths::sin(_yaw);
    const float c = maths::cos(_yaw);
    const float ahead = std::max(controls.forward, -0.1f);
    const float aside = controls.strafe * 0.1f;
    const gfx::Vec3 way = unit({s * ahead - c * aside, 1, c * ahead + s * aside});
    _velocity = along(_velocity, way, _type->jetJump);
    enter(SoldierState::kJet);
    _events.push_back(SoldierEvent::kJetOn);
}

// (0x490f4b)
void Soldier::flyJet(float seconds, const Controls &controls) {
    if (_type->jet == SoldierClass::Jet::kHover) {
        // With no controls it comes to hang where it is: this is as much as they weigh.
        _velocity[1] += ((_velocity[1] - 2) * -2.5f + 13) * seconds;
        _velocity[1] += aim()[1] * _type->jetPush * controls.forward * 4 * seconds;
        _jetFuel -= _type->jetCost * seconds;
        if (_jetFuel < 0 || (_jumpPressed && _stateTime > seconds)) {
            _jetFuel = std::max(_jetFuel, 0.0f);
            enter(SoldierState::kFall);
        }
    } else {
        _velocity[1] += _type->jetPush * seconds;
    }
}

void Soldier::changeDroideka(const Controls &controls) {
    const bool pressed = controls.posture && !_postureWas;
    switch (_state) {
    case SoldierState::kFold:
        if (_stateTime > kFoldTime)
            enter(SoldierState::kBall);
        return;
    case SoldierState::kUnfold:
        if (_stateTime > kFoldTime)
            enter(SoldierState::kStand);
        return;
    case SoldierState::kBall:
        if (pressed)
            enter(SoldierState::kUnfold);
        return;
    default:
        if (pressed)
            enter(SoldierState::kFold);
        return;
    }
}

void Soldier::rollBall(float seconds, const Controls &controls) {
    // The sideways controls steer it.
    if (alive())
        _yaw = std::remainder(_yaw - controls.strafe * _type->ballTurn * seconds, kCircle);
    const gfx::Vec3 forward{maths::sin(_yaw), 0, maths::cos(_yaw)};
    const float wanted = controls.forward * _type->ballSpeed;
    const float most = _type->ballAcceleration * seconds;
    float speed = dot(_velocity, forward);
    speed += std::clamp(wanted - speed, -most, most);
    const float up = _velocity[1] - (_onGround ? 0 : kGravity * seconds);
    _velocity = {forward[0] * speed, _onGround ? -0.5f : up, forward[2] * speed};
}

// (0x486d60)
void Soldier::walk(float seconds, const Controls &controls) {
    const Answer answer = answerOf(_state);
    const bool thrown = _state == SoldierState::kThrown || _state == SoldierState::kLandLight;
    if (!_onGround)
        _velocity[1] -= (thrown ? kThrownGravity : kGravity) * seconds;
    const gfx::Vec3 normal = _onGround ? _normal : gfx::Vec3{0, 1, 0};
    const float s = maths::sin(_yaw);
    const float c = maths::cos(_yaw);
    const gfx::Vec3 forward = unit(cross(normal, {-c, 0, s}), {s, 0, c});
    const gfx::Vec3 right = unit(cross(forward, normal), {-c, 0, s});
    const float most = _type->acceleration * seconds;
    if (_onGround) {
        // Its own weight down a slope, and nothing into the ground.
        _velocity[1] -= 0.4f * most;
        _velocity = along(_velocity, normal, -std::min(0.0f, dot(_velocity, normal)));
    }
    const bool grips = _state == SoldierState::kJet || (_onGround && normal[1] > kFlatEnough);
    float push = 1.2f;
    if (_state == SoldierState::kJet)
        push *= 0.3f;
    else if (!_onGround)
        push *= 0.2f;
    else if (normal[1] < kFlatEnough)
        push *= 0.01f;
    float strafe = controls.strafe * answer.strafe;
    if (_state == SoldierState::kRollRight || _state == SoldierState::kRollLeft)
        strafe = _state == SoldierState::kRollRight ? 1.7f : -1.7f;
    if (_type->kind == SoldierClass::Kind::kDroideka) {
        // On its legs it turns instead.
        constexpr float kTurn = 1.25f;
        if (alive())
            _yaw = std::remainder(_yaw - strafe * kTurn * seconds, kCircle);
        strafe = 0;
    }
    const float brake = grips ? 0.6f * most * answer.traction : 0;
    const float ahead = dot(_velocity, forward);
    const float aside = dot(_velocity, right);
    float newAhead = slowed(ahead, brake);
    float newAside = slowed(aside, brake);
    if (alive()) {
        newAhead = gain(newAhead, controls.forward * answer.forward * _type->speed, most * push);
        newAside = gain(newAside, strafe * _type->strafeSpeed, most * push);
    }
    _velocity = along(_velocity, forward, newAhead - ahead);
    _velocity = along(_velocity, right, newAside - aside);
}

void Soldier::pushOut(const std::vector<Contact> &contacts, bool upper) {
    for (const Contact &contact : contacts) {
        gfx::Vec3 normal = contact.normal;
        const bool standing = !upper && normal[1] > kStanding;
        // Walls push sideways, and so does what's overhead unless it's flat.
        if (!standing && maths::hypot(normal[0], normal[2]) > 0.1f && (!upper || normal[1] < 0))
            normal = unit({normal[0], 0, normal[2]});
        const float into = dot(_velocity, normal);
        if (standing) {
            if (!_onGround || normal[1] > _normal[1])
                _normal = normal;
            _onGround = true;
            _landed = std::max(_landed, -into);
        }
        if (into < 0) {
            const float over = -into - _type->bumpSpeed;
            _velocity = along(_velocity, normal, -into);
            if (over > 0 && alive() && _type->kind == SoldierClass::Kind::kSoldier &&
                hurt(over * over * _type->bumpScale))
                _events.push_back(SoldierEvent::kFell);
        }
        _place = along(_place, normal, std::max(0.0f, contact.depth - kSink));
    }
}

// (0x4840d0, 0x484d60)
void Soldier::meetWorld(const Obstacles &world) {
    _onGround = false;
    _landed = 0;
    const bool ball = _state == SoldierState::kBall;
    const float radius = ball ? _type->ballRadius : std::min(kBall, height() / 2);
    const auto at = [&](float up) { return gfx::Vec3{_place[0], _place[1] + up, _place[2]}; };
    pushOut(world.ball(at(radius), radius, Stops::kSoldiers), false);
    if (const float top = height() - radius; top > radius + 0.05f)
        pushOut(world.ball(at(top), radius, Stops::kSoldiers), true);
    if (_onGround && length(_velocity) < 0.1f)
        _velocity = {};
}

// Going down a slope or a step their feet stay on it.
void Soldier::keepToGround(const Obstacles &world) {
    constexpr float kStep = 0.35f;
    gfx::Vec3 from = _place;
    from[1] += kBall;
    gfx::Vec3 to = _place;
    to[1] -= kStep;
    const std::optional<RayHit> ground = world.ray(from, to, Stops::kSoldiers);
    if (!ground || ground->normal[1] <= kStanding || _velocity[1] > 1)
        return;
    _place[1] = ground->point[1] - kSink;
    _normal = ground->normal;
    _onGround = true;
    _velocity = along(_velocity, _normal, -dot(_velocity, _normal));
}

} // namespace reluva::zero
