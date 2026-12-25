// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/render/vehicle_scene.h"

#include "common/maths.h"
#include "common/random.h"
#include "engines/zero/battle/vectors.h"

#include <algorithm>

namespace reluva::zero {

namespace {

constexpr float kGravity = 9.8f;
constexpr float kChunksLast = 12; // seconds
constexpr float kChunksSink = 2;  // of those, at the end
constexpr float kNearGround = 4;  // metres, that a wake shows within
constexpr float kMoves = 3;       // metres a second, that make one

gfx::Mat4 without(const gfx::Mat4 &frame) {
    gfx::Mat4 out = frame;
    out[12] = out[13] = out[14] = 0;
    return out;
}

gfx::Mat4 turnAbout(size_t axis, float angle) {
    const float s = maths::sin(angle);
    const float c = maths::cos(angle);
    gfx::Mat4 out = gfx::identity();
    const size_t one = (axis + 1) % 3;
    const size_t other = (axis + 2) % 3;
    out[one * 4 + one] = out[other * 4 + other] = c;
    out[one * 4 + other] = s;
    out[other * 4 + one] = -s;
    return out;
}

// A part of the way from one frame's axes to another's, without its place.
gfx::Mat4 turnedTowards(const gfx::Mat4 &from, const gfx::Mat4 &to, float share) {
    const auto mixed = [&](size_t axis) {
        gfx::Vec3 out;
        for (size_t i = 0; i < 3; ++i)
            out[i] = from[axis * 4 + i] + (to[axis * 4 + i] - from[axis * 4 + i]) * share;
        return out;
    };
    const gfx::Vec3 z = unit(mixed(2), {0, 0, 1});
    const gfx::Vec3 x = unit(cross(mixed(1), z), {1, 0, 0});
    const gfx::Vec3 y = cross(z, x);
    gfx::Mat4 out = gfx::identity();
    for (size_t i = 0; i < 3; ++i) {
        out[i] = x[i];
        out[4 + i] = y[i];
        out[8 + i] = z[i];
    }
    return out;
}

// Where a node of one's model is in the world, or its middle without it.
gfx::Mat4 nodeOf(const Vehicle &vehicle, const std::string &node, const gfx::Vec3 &offset = {}) {
    const int bone = node.empty() ? -1 : vehicle.type().skeleton.find(node);
    gfx::Mat4 out = vehicle.frame();
    gfx::Vec3 place = vehicle.middle();
    if (bone >= 0 && size_t(bone) < vehicle.pose().size()) {
        out = gfx::multiply(vehicle.frame(), vehicle.pose()[size_t(bone)]);
        place = gfx::transformPoint(out, offset);
    }
    for (size_t i = 0; i < 3; ++i)
        out[12 + i] = place[i];
    return out;
}

} // namespace

void VehicleScene::release(Craft &craft) {
    for (std::vector<int> *effects : {&craft.thrusts, &craft.damage})
        for (int &effect : *effects)
            _particles.stop(std::exchange(effect, 0));
    _particles.stop(std::exchange(craft.wake, 0));
    _particles.stop(std::exchange(craft.splash, 0));
    if (craft.own)
        _assets.release(*craft.own);
    craft.own.reset();
}

void VehicleScene::clear() {
    for (auto &[id, craft] : _crafts)
        release(craft);
    _crafts.clear();
    _chunks.clear();
    _inside = {};
}

VehicleScene::Craft &VehicleScene::craftOf(const Vehicle &vehicle) {
    const auto [it, added] = _crafts.try_emplace(vehicle.id());
    Craft &craft = it->second;
    if (!added)
        return craft;
    const VehicleClass &type = vehicle.type();
    if (type.kind == VehicleClass::Kind::kWalker || type.motion) {
        craft.own = _assets.ownModel(type.geometry, type.file);
        craft.model = craft.own.get();
    } else if (!type.geometry.empty()) {
        craft.model = _assets.model(type.geometry, type.file);
    }
    if (!type.wreck.empty())
        craft.wreck = _assets.model(type.wreck, type.file);
    if (type.motion && !type.motion->buildSign.empty())
        craft.sign = _assets.model(type.motion->buildSign, type.file);
    craft.thrusts.resize(type.thrusts.size());
    craft.damage.resize(type.damage.size());
    return craft;
}

void VehicleScene::follow(int &effect, bool on, const std::string &name, size_t file, const gfx::Mat4 &place) {
    if (on && !effect) {
        if (const Effect *found = _effects.find(name, file))
            effect = _particles.start(*found, file, place);
    } else if (on) {
        _particles.move(effect, place);
    } else {
        _particles.stop(std::exchange(effect, 0));
    }
}

void VehicleScene::updateEffects(const Battle &battle, const Vehicle &vehicle, Craft &craft) {
    const VehicleClass &type = vehicle.type();
    const float health = type.maxHealth > 0 ? vehicle.health() / type.maxHealth : 1;
    for (size_t i = 0; i < type.damage.size(); ++i) {
        const DamageEffect &shows = type.damage[i];
        const bool on =
            vehicle.alive() ? health <= shows.from && health > shows.to : vehicle.isDying() && shows.to <= 0;
        follow(craft.damage[i], on, shows.effect, type.file, nodeOf(vehicle, shows.node));
    }
    const bool flies = vehicle.alive() && vehicle.flight() != Flight::kLanded;
    for (size_t i = 0; i < type.thrusts.size(); ++i)
        follow(craft.thrusts[i], flies, type.thrusts[i].effect, type.file,
               nodeOf(vehicle, type.thrusts[i].node, type.thrusts[i].offset));
    if (type.wakeEffect.empty() && type.waterEffect.empty())
        return;
    // What it blows up from the ground, or the water, below it.
    const gfx::Vec3 &velocity = vehicle.velocity();
    bool moves = vehicle.alive() && maths::hypot(velocity[0], velocity[2]) > kMoves;
    gfx::Mat4 below = vehicle.frame();
    bool wet = false;
    if (moves) {
        const gfx::Vec3 from = plus(vehicle.place(), {0, 1, 0});
        const auto ground = battle.ray(from, plus(from, {0, -1 - kNearGround, 0}), Stops::kVehicles, vehicle.id());
        wet = battle.water() && vehicle.place()[1] - *battle.water() < kNearGround &&
              (!ground || ground->point[1] < *battle.water());
        moves = wet || ground;
        below[13] = wet ? *battle.water() : ground ? ground->point[1] : 0;
    }
    follow(craft.wake, moves && !wet, type.wakeEffect, type.file, below);
    follow(craft.splash, moves && wet, type.waterEffect, type.file, below);
}

void VehicleScene::update(float seconds, const Battle &battle) {
    _inside.since += seconds;
    std::erase_if(_crafts, [&](auto &item) {
        if (battle.vehicle(item.first))
            return false;
        release(item.second);
        return true;
    });
    for (const auto &vehicle : battle.vehicles()) {
        Craft &craft = craftOf(*vehicle);
        if (craft.own)
            if (Error err = _assets.bend(*craft.own, vehicle->pose()))
                _assets.report(vehicle->type().geometry + ": " + err.message);
        updateEffects(battle, *vehicle, craft);
        if (vehicle->dome)
            craft.domeEffect = _effects.find(vehicle->dome->shieldEffect, vehicle->dome->file);
        if (craft.domeEffect && craft.domeEffect->shield)
            craft.dome = ShieldDrawer::shown(*craft.domeEffect->shield, craft.dome, vehicle->dome != nullptr, seconds);
    }
    updateChunks(seconds, battle);
}

void VehicleScene::take(const Battle &battle, const BattleEvent &event) {
    const Vehicle *vehicle = battle.vehicle(event.vehicle);
    if (!vehicle)
        return;
    const VehicleClass &type = vehicle->type();
    if (event.kind == BattleEvent::Kind::kVehicle && event.vehicleEvent == VehicleEvent::kTrap)
        if (const Effect *effect = _effects.find(type.motion->effect, type.file))
            _particles.start(*effect, type.file,
                             gfx::multiply(vehicle->frame(), translated(type.motion->effectOffset)));
    if (event.kind == BattleEvent::Kind::kVehicleGone)
        breakUp(*vehicle);
    if (event.kind == BattleEvent::Kind::kVehicle && event.vehicleEvent == VehicleEvent::kStep)
        if (const Effect *effect = _effects.find(type.stompEffect, type.file))
            _particles.start(*effect, type.file, vehicle->frame());
}

void VehicleScene::breakUp(const Vehicle &vehicle) {
    const VehicleClass &type = vehicle.type();
    for (const ChunkClass &piece : type.chunks) {
        const DrawnModel *model = piece.geometry.empty() ? nullptr : _assets.model(piece.geometry, type.file);
        if (!model)
            continue;
        Chunk chunk;
        chunk.model = model;
        chunk.place = gfx::transformPoint(vehicle.frame(), model->centre);
        chunk.turn = without(vehicle.frame());
        const gfx::Vec3 out = unit(minus(chunk.place, vehicle.middle()), {0, 1, 0});
        chunk.velocity = along(times(out, piece.speed), {0, 1, 0}, piece.upwards + piece.speed * 0.5f);
        chunk.velocity = along(chunk.velocity, vehicle.velocity(), 0.5f);
        for (size_t i = 0; i < 3; ++i)
            chunk.omega[i] = piece.omega[i] * random::between(_random, -1.0f, 1.0f);
        if (const Effect *trail = _effects.find(piece.trail, type.file))
            chunk.trail = _particles.start(*trail, type.file, translated(chunk.place));
        _chunks.push_back(chunk);
    }
}

void VehicleScene::updateChunks(float seconds, const Battle &battle) {
    for (Chunk &chunk : _chunks) {
        chunk.age += seconds;
        if (chunk.age > kChunksLast - kChunksSink)
            chunk.place[1] -= seconds * chunk.model->radius / kChunksSink;
        if (chunk.resting)
            continue;
        chunk.velocity[1] -= kGravity * seconds;
        const gfx::Vec3 to = along(chunk.place, chunk.velocity, seconds);
        if (const auto hit = battle.ray(chunk.place, to, Stops::kShots)) {
            constexpr float kBounces = 0.45f;
            constexpr float kRests = 2;
            const float into = dot(chunk.velocity, hit->normal);
            chunk.velocity = times(along(chunk.velocity, hit->normal, -2 * into), kBounces);
            chunk.omega = times(chunk.omega, kBounces);
            chunk.place = along(hit->point, hit->normal, 0.05f);
            chunk.resting = length(chunk.velocity) < kRests;
        } else {
            chunk.place = to;
        }
        for (size_t axis = 0; axis < 3; ++axis)
            chunk.turn = gfx::multiply(turnAbout(axis, chunk.omega[axis] * seconds), chunk.turn);
        _particles.move(chunk.trail, translated(chunk.place));
        if (chunk.resting)
            _particles.stop(std::exchange(chunk.trail, 0));
    }
    std::erase_if(_chunks, [&](const Chunk &chunk) {
        if (chunk.age < kChunksLast)
            return false;
        _particles.stop(chunk.trail);
        return true;
    });
}

void VehicleScene::draw(const Battle &battle, int hidden, const gfx::Vec3 &eye, const Light &light, Pass pass) {
    for (const auto &vehicle : battle.vehicles()) {
        const auto it = _crafts.find(vehicle->id());
        if (it == _crafts.end() || vehicle->id() == hidden)
            continue;
        const Craft &craft = it->second;
        if (craft.sign && !vehicle->alive())
            _assets.draw(*craft.sign, translated(vehicle->nodeAt(vehicle->type().motion->buildNode)), craft.sign->rest,
                         light, pass);
        if (vehicle->alive() || vehicle->isDying() || vehicle->type().motion) {
            if (craft.model)
                _assets.draw(*craft.model, vehicle->frame(), vehicle->pose(), light, pass);
        } else if (craft.wreck) {
            _assets.draw(*craft.wreck, vehicle->frame(), craft.wreck->rest, light, pass);
        }
    }
    if (pass == Pass::kTranslucent)
        for (const auto &vehicle : battle.vehicles())
            if (const auto it = _crafts.find(vehicle->id()); it != _crafts.end() && it->second.dome > 0)
                drawDome(*vehicle, it->second, eye, light);
    for (const Chunk &chunk : _chunks) {
        const gfx::Mat4 place = gfx::multiply(gfx::multiply(translated(chunk.place), chunk.turn),
                                              translated(times(chunk.model->centre, -1)));
        _assets.draw(*chunk.model, place, chunk.model->rest, light, pass);
    }
}

void VehicleScene::drawDome(const Vehicle &vehicle, const Craft &craft, const gfx::Vec3 &eye, const Light &light) {
    const EffectShield &dome = *craft.domeEffect->shield;
    const gfx::Vec3 off = minus(eye, vehicle.place());
    const bool inside = maths::hypot(maths::hypot(off[0], off[2]) / dome.radius, off[1] / dome.height) < 1;
    _shields.draw(dome, vehicle.type().file, translated(vehicle.place()), craft.dome, light, inside);
}

void VehicleScene::drawInside(const Vehicle &vehicle, const Seat &seat, const gfx::Mat4 &eye, const Light &light) {
    const DrawnModel *model =
        seat.type->firstPerson.empty() ? nullptr : _assets.model(seat.type->firstPerson, vehicle.type().file);
    if (!model)
        return;
    constexpr gfx::Vec3 kEye{0, 1.5f, 1.5f}; // in every such model (0x43d70b)
    constexpr float kSways = 0.2f;           // of how a walker's steps move its root (0x43d8e9)
    const int bone = vehicle.type().skeleton.find("bone_root");
    const bool walks = vehicle.type().kind == VehicleClass::Kind::kWalker && bone >= 0;
    const gfx::Vec3 root = walks ? gfx::transformPoint(vehicle.pose()[size_t(bone)], {}) : gfx::Vec3{};
    const bool same = _inside.of == &vehicle && _inside.seat == seat.type;
    // It turns after the view (0x43d79b).
    float share = 1;
    if (same && seat.type->insideTension > 0)
        share = 1 - maths::exp(-seat.type->insideTension * _inside.since);
    if (!same)
        _inside = {&vehicle, seat.type, without(eye), root, 0};
    _inside.since = 0;
    _inside.turn = turnedTowards(_inside.turn, eye, share);
    gfx::Mat4 stands = _inside.turn;
    const gfx::Vec3 sway = gfx::transformPoint(without(vehicle.frame()), times(minus(root, _inside.root), kSways));
    for (size_t i = 0; i < 3; ++i)
        stands[12 + i] = eye[12 + i] + sway[i];
    const gfx::Mat4 place = gfx::multiply(stands, translated(times(kEye, -1)));
    Light near = light;
    near.fadeNear = near.fadeFar = near.showFrom = 0;
    for (const Pass pass : {Pass::kOpaque, Pass::kTranslucent})
        _assets.draw(*model, place, model->rest, near, pass);
}

} // namespace reluva::zero
