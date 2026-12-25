// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What of a battle is drawn as pictures facing the eye: shots, flashes,
// blades, lightning, shadows and particles.

#include "common/fs.h"
#include "common/maths.h"
#include "common/random.h"
#include "engines/zero/battle/vectors.h"
#include "engines/zero/render/battle_scene.h"

#include <algorithm>
#include <cmath>

namespace reluva::zero {

namespace {

// Two ways across the view, turned.
std::array<gfx::Vec3, 2> turnedAxes(const Facing &facing, float turn, float size) {
    const float s = maths::sin(turn) * size;
    const float c = maths::cos(turn) * size;
    return {along(times(facing.right, c), facing.up, s), along(times(facing.up, c), facing.right, -s)};
}

} // namespace

// The picture's line and a wider glow, both narrower at the back (0x4dc2fc).
void BattleScene::addBolt(const Shot &shot, const gfx::Vec3 &eye) {
    const OrdnanceClass &type = *shot.type;
    const auto trails = _trails.find(shot.id);
    const float gone = trails != _trails.end() ? length(minus(shot.place, trails->second.from)) : type.laserLength;
    const float line = std::min(gone, type.laserLength);
    if (line <= 0)
        return;
    const gfx::Vec3 back = along(shot.place, unit(shot.velocity), -line);
    Sprite sprite;
    sprite.blend = SpriteBlend::kAdditive;
    sprite.texture = _assets.texture(type.laserTexture, type.file);
    // It flickers.
    sprite.setLine(shot.place, back, type.laserWidth * random::between(_random, 0.1f, 1.0f), eye);
    const auto narrow = [&](float share) {
        const gfx::Vec3 middle = times(plus(sprite.corners[2], sprite.corners[3]), 0.5f);
        for (const size_t corner : {2, 3})
            sprite.corners[corner] = along(middle, minus(sprite.corners[corner], middle), share);
    };
    narrow(0.5f);
    _sprites.add(sprite);
    sprite.texture = _assets.texture("lightglow", _file);
    sprite.setLine(shot.place, back, type.laserWidth * 2, eye);
    narrow(0.8f);
    sprite.setColor(type.laserColor);
    _sprites.add(sprite);
}

// From what tows it, or its other end once it's wound up, about the legs it holds on to.
void BattleScene::addCable(const Battle &battle, const Shot &shot, const gfx::Vec3 &eye) {
    Sprite sprite;
    sprite.blend = SpriteBlend::kNormal;
    sprite.setColor({0.15f, 0.15f, 0.15f, 1});
    const Vehicle *source = shot.from < 0 ? nullptr : battle.vehicle(shot.from);
    const Vehicle *walker = shot.stuckTo < 0 ? nullptr : battle.vehicle(shot.stuckTo);
    std::vector<gfx::Vec3> points;
    if (walker)
        for (const gfx::Vec3 &coil : shot.coils)
            points.push_back(gfx::transformPoint(walker->frame(), coil));
    else
        points.push_back(shot.place);
    if (source)
        points.push_back(source->place());
    for (size_t i = 1; i < points.size(); ++i) {
        sprite.setLine(points[i - 1], points[i], shot.type->laserWidth, eye);
        _sprites.add(sprite);
    }
}

void BattleScene::addFlashes(const Battle &battle, const BattleView &view, bool arms) {
    for (const Flash &flash : _flashes) {
        const auto actor = _actors.find(flash.fighter);
        if (flash.age >= flash.time || actor == _actors.end() || !battle.fighter(flash.fighter) ||
            (flash.fighter == view.hidden) != arms)
            continue;
        const float share = 1 - flash.age / flash.time;
        std::array<float, 4> color = flash.weapon->flashColor;
        color[3] *= share;
        const gfx::Vec3 &from = actor->second.muzzle;
        Sprite sprite;
        sprite.blend = SpriteBlend::kAdditive;
        sprite.setColor(color);
        sprite.texture = _assets.texture("muzzleflash", _file);
        const auto [across, up] = turnedAxes(view.facing, flash.turn, flash.wide);
        sprite.setCorners(from, across, up);
        _sprites.add(sprite);
        sprite.texture = _assets.texture("muzzleflashstreak", _file);
        sprite.setLine(from, along(from, actor->second.ahead, flash.ahead * (0.5f + share / 2)), flash.wide * 1.5f,
                       view.eye);
        _sprites.add(sprite);
    }
}

// A line along the hilt, and two wider ones that flicker over it (0x4eadc0).
void BattleScene::addBlade(const WeaponClass &weapon, const DrawnModel &hilt, const gfx::Mat4 &place,
                           const gfx::Vec3 &eye) {
    const int bone = hilt.skeleton.find(weapon.firePoint);
    const gfx::Vec3 base = originOf(bone >= 0 ? gfx::multiply(place, hilt.rest[size_t(bone)]) : place);
    const gfx::Vec3 tip =
        gfx::transformPoint(frameOf(axisOf(place, 0), axisOf(place, 1), axisOf(place, 2), base), {0, 0.8f, 0.5f});
    constexpr float kWidth = 0.08f;
    Sprite sprite;
    sprite.blend = SpriteBlend::kAdditive;
    sprite.texture = _assets.texture(weapon.texture, weapon.file);
    sprite.setLine(tip, base, kWidth, eye);
    _sprites.add(sprite);
    sprite.texture = _assets.texture("lightsabreglow", _file);
    sprite.setColor({1, 1, 1, 100 / 255.0f});
    for (int i = 0; i < 2; ++i) {
        sprite.setLine(tip, base, kWidth * random::between(_random, 1.5f, 2.5f), eye);
        _sprites.add(sprite);
    }
}

void BattleScene::addLightning(const Bolt &bolt, const gfx::Vec3 &eye) {
    constexpr int kPieces = 10;
    constexpr float kStray = 0.06f; // of its length
    constexpr float kChanges = 20;  // times a second
    // The way it takes changes, but not with every frame.
    std::mt19937 random(bolt.seed + uint32_t(bolt.age * kChanges));
    const float stray = length(minus(bolt.to, bolt.from)) * kStray;
    Sprite sprite;
    sprite.blend = SpriteBlend::kAdditive;
    sprite.texture = _assets.texture(bolt.type->texture, bolt.file);
    std::array<float, 4> color = bolt.type->color;
    color[3] *= 1 - bolt.age / bolt.type->fadeTime;
    sprite.setColor(color);
    gfx::Vec3 from = bolt.from;
    for (int i = 1; i <= kPieces; ++i) {
        gfx::Vec3 to = along(bolt.from, minus(bolt.to, bolt.from), float(i) / kPieces);
        if (i < kPieces)
            for (float &part : to)
                part += random::between(random, -stray, stray);
        sprite.setLine(from, to, bolt.type->width, eye);
        _sprites.add(sprite);
        from = to;
    }
}

// A dark round place under whoever stands on the ground.
void BattleScene::addShadow(const Fighter &fighter) {
    const Soldier &body = fighter.body;
    if (!body.onGround())
        return;
    constexpr float kSize = 0.6f;
    constexpr float kAbove = 0.03f;
    const gfx::Vec3 up = unit(body.groundNormal());
    const gfx::Vec3 x = unit(cross(up, {maths::sin(body.yaw()), 0, maths::cos(body.yaw())}), {1, 0, 0});
    Sprite sprite;
    sprite.texture = _assets.texture("player_shadow", _file);
    sprite.setColor({0, 0, 0, 0.6f});
    sprite.setCorners(along(body.place(), up, kAbove), times(x, kSize), times(cross(x, up), kSize));
    _sprites.add(sprite);
}

void BattleScene::addParticles(const BattleView &view, const Light &light) {
    const std::vector<ParticleSeen> seen = _particles.seen(view.eye);
    for (size_t i = 0; i < seen.size(); ++i) {
        const ParticleSeen &one = seen[i];
        const EffectEmitter &emitter = *one.emitter;
        // The third way bends what's behind it, which isn't done.
        if (emitter.blend == ParticleBlend::kBlur)
            continue;
        if (emitter.shape == ParticleShape::kModel) {
            const DrawnModel *model = _assets.model(emitter.model, one.file);
            if (!model)
                continue;
            const auto [across, up] = turnedAxes({{1, 0, 0}, {0, 0, 1}, {}}, one.turn, one.size);
            const gfx::Mat4 place = frameOf(across, {0, one.size, 0}, up, one.place);
            for (const Pass pass : {Pass::kOpaque, Pass::kTranslucent})
                _assets.draw(*model, place, model->rest, light, pass, one.color);
            continue;
        }
        Sprite sprite;
        sprite.texture = _assets.texture(emitter.texture, one.file);
        sprite.blend = emitter.blend == ParticleBlend::kAdditive ? SpriteBlend::kAdditive : SpriteBlend::kNormal;
        sprite.setColor(one.color);
        const float half = one.size / 2;
        switch (emitter.shape) {
        case ParticleShape::kSpark:
            sprite.setLine(one.place, along(one.place, one.speed, -emitter.sparkLength), one.size, view.eye);
            break;
        case ParticleShape::kStreak: {
            if (i + 1 >= seen.size() || seen[i + 1].ribbon != one.ribbon)
                continue;
            sprite.setLine(one.place, seen[i + 1].place, one.size, view.eye);
            sprite.colors[1] = seen[i + 1].color;
            break;
        }
        case ParticleShape::kFlat: {
            // Level, or tilted about x by its turn (0x60f928).
            const gfx::Vec3 back{0, maths::sin(one.turn) * half, maths::cos(one.turn) * half};
            sprite.setCorners(one.place, {half, 0, 0}, back);
            break;
        }
        default: {
            const auto [across, up] = turnedAxes(view.facing, one.turn, half);
            sprite.setCorners(one.place, across, up);
            if (emitter.shape == ParticleShape::kAnimated) {
                const float left = float(one.frame % 4) / 4;
                const float top = float(one.frame / 4) / 4;
                sprite.uv = {{{left, top}, {left + 0.25f, top}, {left, top + 0.25f}, {left + 0.25f, top + 0.25f}}};
            }
            break;
        }
        }
        _sprites.add(sprite);
    }
}

} // namespace reluva::zero
