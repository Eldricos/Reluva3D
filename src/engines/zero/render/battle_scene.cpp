// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/render/battle_scene.h"

#include "common/fs.h"
#include "common/maths.h"
#include "common/random.h"
#include "engines/zero/battle/vectors.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace reluva::zero {

namespace {

bool isDroideka(const Fighter &fighter) {
    return fighter.body.type().kind == SoldierClass::Kind::kDroideka;
}

// A frame whose y is a way, turned any way about it.
gfx::Mat4 standingOn(const gfx::Vec3 &place, const gfx::Vec3 &up) {
    const gfx::Vec3 y = unit(up);
    const gfx::Vec3 x = unit(cross(y, std::abs(y[2]) < 0.9f ? gfx::Vec3{0, 0, 1} : gfx::Vec3{1, 0, 0}));
    return frameOf(x, y, cross(x, y), place);
}

// The same with z the way, and y as near up as it goes.
gfx::Mat4 facing(const gfx::Vec3 &place, const gfx::Vec3 &way) {
    const gfx::Vec3 z = unit(way, {0, 0, 1});
    const gfx::Vec3 x = unit(cross({0, 1, 0}, z), {1, 0, 0});
    return frameOf(x, cross(z, x), z, place);
}

gfx::VertexLight lampAt(const gfx::Vec3 &place, const std::array<float, 4> &color, float radius, float share = 1) {
    gfx::VertexLight out;
    out.position = place;
    out.radius = radius;
    for (size_t i = 0; i < 3; ++i)
        out.color[i] = color[i] * color[3] * share;
    return out;
}

// Where something on a model's bone is, or the model's own place without it.
gfx::Mat4 onBone(const DrawnModel &model, const std::vector<gfx::Mat4> &pose, const std::string &bone,
                 const gfx::Mat4 &place) {
    const int found = model.skeleton.find(bone);
    return found >= 0 && size_t(found) < pose.size() ? gfx::multiply(place, pose[size_t(found)]) : place;
}

} // namespace

BattleScene::BattleScene(gfx::Renderer3D &renderer, const Catalog &catalog, Assets &assets, size_t file)
    : _renderer(renderer), _catalog(catalog), _assets(assets), _file(file), _animations(catalog), _effects(catalog),
      _particles(1), _sprites(renderer), _vehicles(assets, _effects, _particles, file), _random(1) {
    _animations.addPeople(file);
}

BattleScene::~BattleScene() {
    clear();
    if (_ball)
        _renderer.destroyMesh(_ball);
}

void BattleScene::clear() {
    for (const auto &[id, actor] : _actors)
        if (actor.model)
            _assets.release(*actor.model);
    _actors.clear();
    if (_arms.model)
        _assets.release(*_arms.model);
    _arms = {};
    _vehicles.clear();
    _particles.clear();
    _trails.clear();
    _flashes.clear();
    _glows.clear();
    _shakes.clear();
    _bolts.clear();
}

void BattleScene::startEffect(const std::string &name, size_t file, const gfx::Vec3 &place, const gfx::Vec3 &up) {
    if (const Effect *effect = _effects.find(name, file))
        _particles.start(*effect, file, standingOn(place, up));
}

// Starts an effect as something comes on, moves it, and stops it.
void BattleScene::follow(int &effect, bool on, const std::string &name, size_t file, const gfx::Mat4 &place) {
    if (on && !effect) {
        if (const Effect *found = _effects.find(name, file))
            effect = _particles.start(*found, file, place);
    } else if (on) {
        _particles.move(effect, place);
    } else if (effect) {
        _particles.stop(effect);
        effect = 0;
    }
}

void BattleScene::take(const Battle &battle, const BattleEvent &event) {
    using Kind = BattleEvent::Kind;
    switch (event.kind) {
    case Kind::kWeapon: {
        const auto actor = _actors.find(event.fighter);
        const bool shot = event.weaponEvent == WeaponEvent::kShot || event.weaponEvent == WeaponEvent::kSwing;
        if (!shot || !event.weapon || actor == _actors.end())
            return;
        if (actor->second.animator)
            actor->second.animator->shot();
        if (const Fighter *fighter = battle.fighter(event.fighter); fighter && fighter->player)
            _arms.sinceShot = 0;
        if (const Vehicle *in = battle.vehicle(event.vehicle)) {
            actor->second.barrel = gfx::transformPoint(undone(in->frame()), event.place);
            actor->second.muzzle = event.place;
        }
        if (!event.weapon->flash.empty()) {
            const float turn = random::between(_random, 0.0f, 2 * std::numbers::pi_v<float>);
            // A size for each of three names (0x4e44c1).
            const std::string name = fs::toLower(event.weapon->flash);
            Flash flash{event.fighter, event.weapon, 0, turn, 0.6f, 0.15f, 0.1f};
            if (name.starts_with("med"))
                flash = {event.fighter, event.weapon, 0, turn, 1, 0.25f, 0.15f};
            else if (name.starts_with("large"))
                flash = {event.fighter, event.weapon, 0, turn, 1.8f, 0.45f, 0.3f};
            _flashes.push_back(flash);
        }
        if (const Effect *effect = _effects.find(event.weapon->discharge, event.weapon->file))
            _particles.start(*effect, event.weapon->file, facing(actor->second.muzzle, actor->second.ahead));
        if (const Effect *effect = _effects.find(event.weapon->flashEffect, event.weapon->file))
            _particles.start(*effect, event.weapon->file, facing(actor->second.muzzle, actor->second.ahead));
        return;
    }
    case Kind::kImpact:
        if (event.ordnance)
            startEffect(event.ordnance->impactEffects[size_t(event.on)], event.ordnance->file, event.place,
                        event.normal);
        return;
    case Kind::kExpire:
        if (event.ordnance)
            startEffect(event.ordnance->expireEffect, event.ordnance->file, event.place, event.normal);
        return;
    case Kind::kExplosion: {
        const ExplosionClass *type = event.explosion;
        if (!type)
            return;
        const bool wet = event.on == ImpactOn::kWater && !type->waterEffect.empty();
        startEffect(wet ? type->waterEffect : type->effect, type->file, event.place, {0, 1, 0});
        if (type->lightRadius > 0)
            _glows.push_back({event.place, type->lightColor, type->lightRadius, type->lightLength, 0});
        if (type->shake > 0)
            _shakes.push_back({event.place, type, 0});
        return;
    }
    case Kind::kLightning:
        if (const Effect *effect =
                event.ordnance ? _effects.find(event.ordnance->lightning, event.ordnance->file) : nullptr;
            effect && effect->bolt)
            _bolts.push_back({event.place, event.to, &*effect->bolt, event.ordnance->file, 0, uint32_t(_random())});
        return;
    case Kind::kHurt:
        if (const auto actor = _actors.find(event.fighter); actor != _actors.end() && actor->second.animator)
            if (const Fighter *fighter = battle.fighter(event.fighter))
                actor->second.animator->hit(fighter->body.fellTowards());
        return;
    default:
        return;
    }
}

void BattleScene::updateActors(float seconds, const Battle &battle) {
    std::erase_if(_actors, [&](auto &item) {
        Actor &actor = item.second;
        if (battle.fighter(item.first))
            return false;
        _particles.stop(actor.jet);
        if (actor.model)
            _assets.release(*actor.model);
        return true;
    });
    for (const auto &fighter : battle.fighters()) {
        const SoldierClass &type = fighter->body.type();
        Actor &actor = _actors[fighter->id];
        if (!actor.type) {
            actor.type = &type;
            actor.model = _assets.ownModel(type.geometry, type.file, type.texture);
            if (isDroideka(*fighter))
                _animations.add(type.animations, type.file);
            if (actor.model)
                actor.animator = std::make_unique<SoldierAnimator>(_animations, actor.model->skeleton);
        }
        if (!actor.animator)
            continue;
        if (fighter->vehicle >= 0) {
            updateRider(seconds, battle, *fighter, actor);
            continue;
        }
        const Weapon *weapon = fighter->shown();
        actor.animator->update(seconds, fighter->body, weapon);
        if (Error err = _assets.bend(*actor.model, actor.animator->pose()))
            _assets.report(type.geometry + ": " + err.message);

        const gfx::Mat4 frame = fighter->body.frame();
        const std::vector<gfx::Mat4> &pose = actor.animator->pose();
        actor.muzzle = battle.muzzleOf(*fighter);
        actor.ahead = fighter->body.aim();
        const DrawnModel *held = weapon && !weapon->type().geometry.empty()
                                     ? _assets.model(weapon->type().geometry, weapon->type().file)
                                     : nullptr;
        if (held && fighter->body.canFire()) {
            const gfx::Mat4 grip = onBone(*actor.model, pose, "hp_weapons", frame);
            const gfx::Mat4 end = onBone(*held, held->rest, weapon->type().firePoint, grip);
            actor.muzzle = originOf(end);
            actor.ahead = unit(axisOf(end, 2), actor.ahead);
        }
        follow(actor.jet, fighter->body.state() == SoldierState::kJet, type.jetEffect, type.file,
               onBone(*actor.model, pose, "bone_ribcage", frame));
        updateShield(seconds, actor, *fighter);
    }
}

// Whoever sits where they can be seen, in the pose of their seat.
void BattleScene::updateRider(float seconds, const Battle &battle, const Fighter &fighter, Actor &actor) {
    const Vehicle *in = battle.vehicle(fighter.vehicle);
    const Seat *seat = battle.seatOf(fighter);
    actor.shield = 0;
    follow(actor.jet, false, {}, 0, {});
    if (!in || !seat)
        return;
    actor.muzzle = gfx::transformPoint(in->frame(), actor.barrel);
    actor.ahead = fighter.body.aim();
    const Animation *pose = _animations.find(seat->type->pose);
    if (!pose) {
        actor.animator->update(seconds, fighter.body, nullptr);
    } else if (seat->type->pilot == SeatClass::Pilot::kPosed) {
        const auto share = [](float angle, const std::array<float, 2> &limits) {
            const float all = limits[1] - limits[0];
            return all > 0.01f ? 2 * (angle - limits[0]) / all : 1;
        };
        // One that turns with their gun has only that much to turn themselves.
        const bool turns = !seat->type->turretNode.empty();
        actor.animator->hold(*pose, turns ? 1 : 2 - share(seat->yaw, seat->type->limits.yaw),
                             share(seat->pitch, seat->type->limits.pitch));
    } else {
        actor.animator->ride(seconds, *pose);
    }
    if (Error err = _assets.bend(*actor.model, actor.animator->pose()))
        _assets.report(fighter.body.type().geometry + ": " + err.message);
}

void BattleScene::updateShield(float seconds, Actor &actor, const Fighter &fighter) {
    const Weapon *shield = fighter.shield();
    const Effect *effect = shield ? _effects.find(shield->type().shieldEffect, shield->type().file) : nullptr;
    if (!effect || !effect->shield)
        return;
    const bool on = shield->shieldOn() && fighter.body.alive();
    const float time = on ? effect->shield->turnOnTime : -effect->shield->turnOffTime;
    actor.shield = time == 0 ? float(on) : std::clamp(actor.shield + seconds / time, 0.0f, 1.0f);
}

void BattleScene::updateShots(const Battle &battle) {
    for (auto &[id, trails] : _trails)
        trails.seen = false;
    for (const Shot &shot : battle.shots()) {
        const auto [it, added] = _trails.try_emplace(shot.id);
        Trails &trails = it->second;
        trails.seen = true;
        const gfx::Mat4 place = facing(shot.place, shot.velocity);
        if (added) {
            trails.from = shot.place;
            for (const std::string &name : {shot.type->trail, shot.type->effect})
                if (const Effect *effect = _effects.find(name, shot.type->file))
                    trails.effects.push_back(_particles.start(*effect, shot.type->file, place));
        }
        for (const int effect : trails.effects)
            _particles.move(effect, place);
        if (shot.type->lightRadius > 0)
            _shining.push_back(lampAt(shot.place, shot.type->lightColor, shot.type->lightRadius));
    }
    std::erase_if(_trails, [&](const auto &item) {
        if (item.second.seen)
            return false;
        for (const int effect : item.second.effects)
            _particles.stop(effect);
        return true;
    });
}

void BattleScene::update(float seconds, const Battle &battle, const std::vector<BattleEvent> &events,
                         const gfx::Vec3 &eye) {
    const auto older = [&](auto &things, const auto &lengthOf) {
        for (auto &thing : things)
            thing.age += seconds;
        std::erase_if(things, [&](const auto &thing) { return thing.age >= lengthOf(thing); });
    };
    older(_flashes, [](const Flash &flash) { return std::max(flash.time, flash.weapon->flashLightLength); });
    older(_glows, [](const Glow &glow) { return glow.length; });
    older(_shakes, [](const Shake &shake) { return shake.type->shakeLength; });
    older(_bolts, [](const Bolt &bolt) { return bolt.type->fadeTime; });

    updateActors(seconds, battle);
    _vehicles.update(seconds, battle);
    for (const BattleEvent &event : events) {
        take(battle, event);
        _vehicles.take(battle, event);
    }
    _shining.clear();
    updateShots(battle);
    for (const Glow &glow : _glows)
        _shining.push_back(lampAt(glow.place, glow.color, glow.radius, 1 - glow.age / glow.length));
    for (const Flash &flash : _flashes)
        if (const auto actor = _actors.find(flash.fighter);
            actor != _actors.end() && flash.age < flash.weapon->flashLightLength)
            _shining.push_back(lampAt(actor->second.muzzle, flash.weapon->flashLight, flash.weapon->flashLightRadius,
                                      1 - flash.age / flash.weapon->flashLightLength));
    _particles.update(seconds, eye);
    for (const auto &fighter : battle.fighters())
        if (fighter->player && fighter->vehicle < 0)
            updateArms(seconds, *fighter);
}

std::vector<gfx::VertexLight> BattleScene::lamps(const gfx::Vec3 &eye) const {
    std::vector<gfx::VertexLight> out = _shining;
    std::stable_sort(out.begin(), out.end(), [&](const gfx::VertexLight &a, const gfx::VertexLight &b) {
        return length(minus(a.position, eye)) - a.radius < length(minus(b.position, eye)) - b.radius;
    });
    return out;
}

SoldierAnimator::Step BattleScene::stepOf(int fighter) const {
    const auto actor = _actors.find(fighter);
    return actor != _actors.end() && actor->second.animator ? actor->second.animator->step()
                                                            : SoldierAnimator::Step::kNone;
}

float BattleScene::shake(const gfx::Vec3 &eye) const {
    float most = 0;
    for (const Shake &shake : _shakes)
        most = std::max(most,
                        shake.type->shake * (1 - shake.age / shake.type->shakeLength) *
                            falloff(length(minus(shake.place, eye)), shake.type->shakeInner, shake.type->shakeOuter));
    return most;
}

void BattleScene::drawWeapon(const Actor &actor, const Fighter &fighter, const Light &light, Pass pass) {
    const Weapon *weapon = fighter.shown();
    if (!weapon || weapon->type().geometry.empty() || !fighter.body.alive())
        return;
    // A grenade that's been thrown isn't in the hand.
    if (weapon->type().kind == WeaponKind::kGrenade && weapon->isEmpty())
        return;
    const DrawnModel *model = _assets.model(weapon->type().geometry, weapon->type().file);
    if (!model)
        return;
    const gfx::Mat4 grip = onBone(*actor.model, actor.animator->pose(), "hp_weapons", fighter.body.frame());
    _assets.draw(*model, grip, model->rest, light, pass);
}

void BattleScene::drawShield(const Actor &actor, const Fighter &fighter, const Light &light) {
    const Weapon *weapon = fighter.shield();
    const Effect *effect = weapon ? _effects.find(weapon->type().shieldEffect, weapon->type().file) : nullptr;
    if (!effect || !effect->shield || actor.shield <= 0)
        return;
    if (!_ball) {
        constexpr uint32_t kAround = 24;
        constexpr uint32_t kUp = 12;
        std::vector<gfx::Vertex> vertices;
        std::vector<uint32_t> indices;
        for (uint32_t row = 0; row <= kUp; ++row) {
            const float down = std::numbers::pi_v<float> * float(row) / float(kUp);
            for (uint32_t column = 0; column <= kAround; ++column) {
                const float way = 2 * std::numbers::pi_v<float> * float(column) / float(kAround);
                gfx::Vertex vertex{};
                vertex.pos[0] = vertex.normal[0] = maths::sin(down) * maths::sin(way);
                vertex.pos[1] = vertex.normal[1] = maths::cos(down);
                vertex.pos[2] = vertex.normal[2] = maths::sin(down) * maths::cos(way);
                vertex.uv[0] = 2 * float(column) / float(kAround);
                vertex.uv[1] = float(row) / float(kUp);
                vertices.push_back(vertex);
                const uint32_t at = row * (kAround + 1) + column;
                if (row < kUp && column < kAround)
                    for (const uint32_t corner :
                         {at, at + kAround + 1, at + 1, at + 1, at + kAround + 1, at + kAround + 2})
                        indices.push_back(corner);
            }
        }
        _ballIndices = uint32_t(indices.size());
        if (Error err = _renderer.createMesh(vertices, indices, _ball)) {
            _assets.report("shield: " + err.message);
            return;
        }
    }
    const EffectShield &shield = *effect->shield;
    const gfx::Mat4 frame = fighter.body.frame();
    gfx::Shading shading = light.shading();
    shading.ambientTop = shading.ambientBottom = {1, 1, 1};
    shading.sun = {};
    shading.fogColor = {};
    gfx::DrawCall call;
    call.mesh = _ball;
    call.indexCount = _ballIndices;
    call.texture = _assets.texture(shield.texture, weapon->type().file);
    call.shading = &shading;
    call.color = shield.color;
    call.color[3] *= actor.shield;
    call.model =
        frameOf(times(axisOf(frame, 0), shield.radius), times(axisOf(frame, 1), shield.height),
                times(axisOf(frame, 2), shield.radius), gfx::transformPoint(frame, weapon->type().shieldOffset));
    call.state.src = gfx::Blend::kSrcAlpha;
    call.state.dst = gfx::Blend::kOne;
    call.state.depthWrite = false;
    call.state.cull = gfx::Cull::kBack;
    _renderer.draw(call);
}

void BattleScene::drawShot(const Shot &shot, const BattleView &view, const Light &light, Pass pass) {
    if (shot.type->kind == OrdnanceKind::kBolt) {
        if (pass == Pass::kTranslucent)
            addBolt(shot, view.eye);
        return;
    }
    const DrawnModel *model =
        shot.type->geometry.empty() ? nullptr : _assets.model(shot.type->geometry, shot.type->file);
    if (!model)
        return;
    const gfx::Mat4 place = shot.resting ? standingOn(shot.place, shot.up) : facing(shot.place, shot.velocity);
    _assets.draw(*model, place, model->rest, light, pass);
}

void BattleScene::draw(const Battle &battle, const BattleView &view, const Light &light, Pass pass) {
    const Fighter *hidden = battle.fighter(view.hidden);
    _vehicles.draw(battle, hidden ? hidden->vehicle : -1, light, pass);
    for (const auto &fighter : battle.fighters()) {
        const auto it = _actors.find(fighter->id);
        if (it == _actors.end() || !it->second.model || fighter->id == view.hidden)
            continue;
        const Actor &actor = it->second;
        if (const Seat *seat = battle.seatOf(*fighter)) {
            if (seat->type->pilot != SeatClass::Pilot::kHidden && !(hidden && hidden->vehicle == fighter->vehicle))
                _assets.draw(*actor.model, fighter->body.frame(), actor.animator->pose(), light, pass);
            continue;
        }
        _assets.draw(*actor.model, fighter->body.frame(), actor.animator->pose(), light, pass);
        drawWeapon(actor, *fighter, light, pass);
        if (pass != Pass::kTranslucent)
            continue;
        addShadow(*fighter);
        drawShield(actor, *fighter, light);
        const Weapon *weapon = fighter->shown();
        if (weapon && weapon->type().kind == WeaponKind::kMelee && fighter->body.alive())
            if (const DrawnModel *hilt = _assets.model(weapon->type().geometry, weapon->type().file))
                addBlade(weapon->type(), *hilt,
                         onBone(*actor.model, actor.animator->pose(), "hp_weapons", fighter->body.frame()), view.eye);
    }
    for (const Shot &shot : battle.shots())
        drawShot(shot, view, light, pass);
    if (pass != Pass::kTranslucent)
        return;
    addFlashes(battle, view, false);
    for (const Bolt &bolt : _bolts)
        addLightning(bolt, view.eye);
    addParticles(view, light);
    if (Error err = _sprites.draw(view.eye, light))
        _assets.report("sprites: " + err.message);
}

// The arms' own animations: standing, running and shooting, mixed (0x43c590).
void BattleScene::updateArms(float seconds, const Fighter &fighter) {
    const SoldierClass &type = fighter.body.type();
    if (_arms.type != &type) {
        if (_arms.model)
            _assets.release(*_arms.model);
        _arms = {};
        _arms.type = &type;
        if (!type.firstPerson.empty())
            _arms.model = _assets.ownModel(type.firstPerson, type.file, type.texture);
        // Most models haven't got the camera's bone: the animations have it (0x43c716).
        if (_arms.model && _arms.model->skeleton.find("hp_camera") < 0)
            _arms.model->skeleton.bones.push_back(
                {"hp_camera", _arms.model->skeleton.find("DummyRoot"), gfx::identity()});
    }
    const Weapon *weapon = fighter.shown();
    if (!_arms.model || !weapon)
        return;
    const std::string bank = isDroideka(fighter) ? "droideka" : fs::toLower(weapon->type().bank);
    const auto find = [&](const std::string &move) {
        const Animation *own = _animations.find("_1st_" + bank + "_" + move);
        return own ? own : _animations.find("_1st_rifle_" + move);
    };
    const Skeleton &bones = _arms.model->skeleton;
    const auto at = [](const Animation &animation, float frame, bool loops) {
        const float last = float(animation.frames - 1);
        return loops && last > 0 ? std::fmod(frame, last) : std::min(frame, last);
    };
    _arms.sinceShot += seconds;
    const bool inAir = !fighter.body.onGround();
    _arms.air = inAir ? _arms.air + seconds : 0;
    const gfx::Vec3 &velocity = fighter.body.velocity();
    const float speed2 = velocity[0] * velocity[0] + velocity[2] * velocity[2];
    constexpr float kRunsBy = 0.05f; // of the speed's square
    constexpr float kEases = 8;      // a second
    const float runs = inAir ? 0 : std::min(1.0f, speed2 * kRunsBy);
    _arms.running += (runs - _arms.running) * std::min(1.0f, seconds * kEases);
    _arms.moveFrame += seconds * kAnimationRate;

    std::vector<gfx::Mat4> locals;
    if (const Animation *idle = find("idle"))
        locals = idle->locals(bones, at(*idle, _arms.moveFrame, true));
    else
        for (const Bone &bone : bones.bones)
            locals.push_back(bone.local);
    if (const Animation *run = find("run"); run && _arms.running > 0)
        blendInto(locals, run->locals(bones, at(*run, _arms.moveFrame, true)), _arms.running);
    constexpr float kJumpAfter = 0.15f;
    if (const Animation *jump = find("jump"); jump && _arms.air > kJumpAfter)
        blendInto(locals, jump->locals(bones, at(*jump, _arms.air * kAnimationRate, false)),
                  std::min(1.0f, (_arms.air - kJumpAfter) * kEases));
    if (weapon->state() == WeaponState::kReload && weapon->type().reloadTime > 0) {
        if (const Animation *reload = find("reload")) {
            const float share = std::min(1.0f, weapon->stateTime() / weapon->type().reloadTime);
            constexpr float kMixed = 0.1f; // at each end
            blendInto(locals, reload->locals(bones, share * float(reload->frames - 1)),
                      std::min({1.0f, share / kMixed, (1 - share) / kMixed}));
        }
    } else if (const Animation *shoot = find("shoot")) {
        const float left = std::max(0.0f, 1 - _arms.sinceShot * 3);
        if (left > 0)
            blendInto(locals, shoot->locals(bones, at(*shoot, _arms.sinceShot * kAnimationRate, false)),
                      1 - (1 - left) * (1 - left));
    }
    _arms.pose = bones.pose(locals);
    if (Error err = _assets.bend(*_arms.model, _arms.pose))
        _assets.report(type.firstPerson + ": " + err.message);
}

void BattleScene::drawArms(const Battle &battle, const BattleView &view, const Light &light) {
    const Fighter *fighter = battle.fighter(view.hidden);
    if (const Seat *seat = fighter ? battle.seatOf(*fighter) : nullptr) {
        _vehicles.drawInside(*battle.vehicleOf(*fighter), *seat,
                             frameOf(view.facing.right, view.facing.up, view.facing.back, view.eye), light);
        return;
    }
    const Weapon *weapon = fighter ? fighter->shown() : nullptr;
    if (!weapon || !fighter->body.alive() || !_arms.model || _arms.pose.empty() || _arms.type != &fighter->body.type())
        return;
    // The model's own camera goes where the eye is: it looks along z, its x to the left.
    const gfx::Mat4 eye = frameOf(times(view.facing.right, -1), view.facing.up, times(view.facing.back, -1), view.eye);
    const int camera = _arms.model->skeleton.find("hp_camera");
    _arms.place = camera >= 0 ? gfx::multiply(eye, undone(_arms.pose[size_t(camera)])) : eye;
    Light near = light;
    near.fadeNear = near.fadeFar = near.showFrom = 0;
    const WeaponClass &type = weapon->type();
    const DrawnModel *held =
        type.firstPersonGeometry.empty() ? nullptr : _assets.model(type.firstPersonGeometry, type.file);
    if (type.kind == WeaponKind::kGrenade && weapon->isEmpty())
        held = nullptr;
    const gfx::Mat4 grip = onBone(*_arms.model, _arms.pose, "hp_weapons", _arms.place);
    for (const Pass pass : {Pass::kOpaque, Pass::kTranslucent}) {
        _assets.draw(*_arms.model, _arms.place, _arms.pose, near, pass);
        if (held)
            _assets.draw(*held, grip, held->rest, near, pass);
    }
    if (Actor &actor = _actors[fighter->id]; held && actor.type) {
        const gfx::Mat4 end = onBone(*held, held->rest, type.firePoint, grip);
        actor.muzzle = originOf(end);
        actor.ahead = unit(axisOf(end, 2), actor.ahead);
    }
    addFlashes(battle, view, true);
    if (Error err = _sprites.draw(view.eye, near))
        _assets.report("sprites: " + err.message);
}

} // namespace reluva::zero
