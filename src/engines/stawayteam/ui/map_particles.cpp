// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The maps' particle systems, and entities made by actions
// (docs/engines/stawayteam/systems/particles.md).

#include "engines/stawayteam/ui/button.h"
#include "engines/stawayteam/ui/layout.h"
#include "engines/stawayteam/ui/map_screen.h"

#include <algorithm>
#include <cmath>

namespace reluva::stawayteam {

namespace {

std::string lower(std::string s) {
    for (char &c : s)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

} // namespace

void MapScreen::addEmitter(size_t part, const TextObject *ai) {
    if (ai->className != "CGenericParticleSystemAI")
        return;
    Emitter e{part, ParticleSystem(*ai, uint32_t(part) * 2654435761u + uint32_t(_emitters.size())), ai};
    // A falling particle bounces by its model's Bounce Factor and Friction.
    for (size_t k = 0; k < e.system.kinds().size(); ++k) {
        ParticleSystem::Kind &kind = e.system.kind(k);
        const ModelInfo &info = modelInfo(kind.model);
        kind.bounceFactor = info.bounceFactor;
        kind.bounceFriction = info.bounceFriction;
        kind.minBounce = info.minBounce;
        kind.minBounceFriction = info.minBounceFriction;
    }
    _emitters.push_back(std::move(e));
}

void MapScreen::turnEmitters(size_t part, bool on) {
    for (Emitter &e : _emitters)
        if (e.part == part)
            e.system.turn(on);
}

void MapScreen::updateEmitters(float seconds) {
    // Each runs while its part's active and there; each burst plays one of
    // its Sounds, by the game's own random numbers or the burst's size
    // (0x524fd2). What stops a particle is told, as any mover's
    // (0x4efac9), once all have moved: a collide trigger's action may
    // change the emitters.
    std::vector<size_t> struck;
    for (Emitter &e : _emitters) {
        const PartState &state = _partStates[e.part];
        if (!state.active || state.deleted)
            continue;
        const auto enemy = _enemyOfPart.find(e.part);
        const float angle = enemy != _enemyOfPart.end() ? _enemies[enemy->second].angle : _map.parts[e.part].angle;
        // Its particles' way on the map: about the emitter point, the
        // across-the-map part foreshortened, tried as a thrown thing's is.
        float ox = 0.0f;
        float oy = 0.0f;
        placeOf(e.part, ox, oy);
        ox += e.system.offsetX();
        oy += e.system.offsetY();
        constexpr float kYToX = ParticleSystem::kYToX;
        const ParticleSystem &system = e.system;
        const auto blocker = [&](size_t kind, float u0, float v0, float u1, float v1, float &vu, float &vv) {
            float vx = vu;
            float vy = vv * kYToX;
            const ModelInfo &info = modelInfo(system.kinds()[kind].model);
            size_t part = SIZE_MAX;
            if (throwPasses(ox + u0, oy + v0 * kYToX, ox + u1, oy + v1 * kYToX, vx, vy, &part, &info))
                return true;
            struck.push_back(part);
            vu = vx;
            vv = vy / kYToX;
            return false;
        };
        const int bursts = e.system.update(seconds, angle, blocker);
        const std::vector<std::string> &sounds = e.system.sounds();
        if (bursts > 0 && !sounds.empty() && _mixer) {
            _random = _random * 1103515245u + 12345u;
            if (auto sound = gameSound(_data, sounds[size_t(e.system.burstSound(_random >> 16))]))
                _mixer->play(sound, audio::SoundType::kEffects);
        }
    }
    for (size_t part : struck)
        if (part != SIZE_MAX)
            collided(part, kNobody, true);
    placeParticleWalls();
}

void MapScreen::placeParticleWalls() {
    // Each Collidable particle is Collideable itself (0x524e11), so in
    // the way of what moves along the ground, by its model's Bounds Poly
    // where it stands; there while its emitter's part is.
    _particleWalls.clear();
    for (const Emitter &e : _emitters) {
        if (_partStates[e.part].deleted)
            continue;
        float ox = 0.0f;
        float oy = 0.0f;
        placeOf(e.part, ox, oy);
        ox += e.system.offsetX();
        oy += e.system.offsetY();
        for (const ParticleSystem::Particle &p : e.system.particles()) {
            const ParticleSystem::Kind &kind = e.system.kinds()[p.kind];
            if (!kind.collidable)
                continue;
            const std::vector<std::pair<float, float>> &shape = modelInfo(kind.model).footprint;
            if (shape.size() < 3)
                continue;
            const float x = ox + p.u;
            const float y = oy + p.v * ParticleSystem::kYToX;
            std::vector<std::pair<float, float>> &outline = _particleWalls.emplace_back();
            for (const auto &[sx, sy] : shape)
                outline.emplace_back(x + sx, y + sy);
        }
    }
}

std::vector<MapScreen::ParticleDrawn> MapScreen::particlesDrawn() {
    // Each particle its model's Default Sequence's frame: played at its
    // rate over and over (Obey Sequence FPS), else once over its life, or
    // its first for one not Animated (0x51f1d0); where it is about the
    // emitter point, the map's way foreshortened, raised by its height
    // (0x524e75). It's an entity of the map (0x524e5e), its height its
    // Rendering Height (0x493a20), so it's sorted among the models as
    // they are, by where it stands.
    std::vector<ParticleDrawn> out;
    for (const Emitter &e : _emitters) {
        if (_partStates[e.part].deleted)
            continue;
        float ox = 0.0f;
        float oy = 0.0f;
        placeOf(e.part, ox, oy);
        ox += e.system.offsetX();
        oy += e.system.offsetY();
        for (const ParticleSystem::Particle &p : e.system.particles()) {
            const ParticleSystem::Kind &kind = e.system.kinds()[p.kind];
            const ModelInfo &info = modelInfo(kind.model);
            const Animation &a = animation(kind.model, info.defaultSequence.empty() ? "Idle" : info.defaultSequence);
            const int frames = a.perDirection();
            if (frames <= 0)
                continue;
            int frame = 0;
            if (kind.animated && kind.obeyFps)
                frame = int(p.age * a.fps) % frames;
            else if (kind.animated && p.life > 0.0f)
                frame = std::min(frames - 1, int(float(frames) * p.age / p.life));
            const float ground = oy + p.v * ParticleSystem::kYToX;
            const float key = (ground + float(info.sortingY) + float(a.sortingY)) * 8.0f;
            out.push_back({key, a.frame(frame, 0), int(std::lround(ox + p.u)), int(std::lround(ground - p.z))});
        }
    }
    return out;
}

size_t MapScreen::spawnEntity(const TextField &entity, float x, float y, int instigator) {
    // A CCreateCustomEntityAction's Entity, at its New Location: a part of
    // the map, its AIs running, its CActionAIs' actions at once (inferred:
    // as a model's entity put down).
    MapPart p = entity.object ? readPart(entity.value, *entity.object) : MapPart{};
    p.x = x;
    p.y = y;
    return addPart(std::move(p), instigator);
}

size_t MapScreen::clonePart(size_t source, const std::string &name, float x, float y, int instigator) {
    // Active, though every one copied is put down inactive: Mission 18's pod
    // infection area's copy is deleted again unactivated (inferred).
    MapPart p = _map.parts[source];
    p.name = name;
    p.active = true;
    p.x = x;
    p.y = y;
    const size_t part = addPart(std::move(p), instigator);
    // A character's copy is one more of them, of its CBorgAI (Mission 09's
    // guards at the stairs).
    if (const auto e = _enemyOfPart.find(source); e != _enemyOfPart.end() && !_map.parts[part].model.empty()) {
        const TextObject *ai = _enemies[e->second].ai;
        addEnemy(part, ai);
        armEnemy(_enemies.back());
        _enemies.back().unheld = !_scripts.empty() && _scripts.front().holdsActors;
    }
    return part;
}

size_t MapScreen::addPart(MapPart made, int instigator) {
    const size_t part = _map.parts.size();
    _map.parts.push_back(std::move(made));
    const MapPart &p = _map.parts.back();
    _partStates.push_back({p.active, p.visible, false, p.collideable});
    if (!p.name.empty())
        _byName[lower(p.name)].push_back(part);
    if (p.visible && !p.model.empty())
        _standing.push_back(part);
    // A copy: an action run here can add parts, moving this one.
    const std::vector<const TextObject *> activities = p.activities;
    for (const TextObject *ai : activities) {
        addTrigger(part, ai);
        addEmitter(part, ai);
        if (ai->className == "CActionAI")
            runAction(ai->object("Action"), instigator, int(part));
    }
    return part;
}

} // namespace reluva::stawayteam
