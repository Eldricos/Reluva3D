// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/world/emitter.h"

#include "engines/gamepp/script/angles.h"

#include "common/random.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace reluva::gamepp {

namespace {

constexpr size_t kMostParticles = 256;
constexpr size_t kMoreParticles = 64;
constexpr int32_t kMostStages = 1024; // the game's have up to 77

constexpr int32_t kMostColour = 127; // of red, green and blue, which have a sign
constexpr int32_t kMostAlpha = 255;

void limit(float &value, float most) {
    if (std::fabs(value) > most)
        value = value > 0 ? most : -most;
}

// Both ends by their share, each rounded down by itself (0x5803e0), which
// takes the program's own precision.
SceneColour between(const std::array<uint32_t, 2> &ends, double t) {
    SceneColour out{};
    for (size_t i = 0; i < out.size(); ++i) {
        const bool isAlpha = i == 3;
        const int32_t most = isAlpha ? kMostAlpha : kMostColour;
        const auto part = [&](uint32_t colour, double much) {
            const auto bits = uint8_t(colour >> (8 * i));
            const int32_t whole = isAlpha ? bits : int8_t(bits);
            return std::clamp(int32_t(whole * much), isAlpha ? 0 : -most - 1, most);
        };
        out[i] = float(std::clamp(part(ends[0], float(1 - t)) + part(ends[1], t), 0, most)) / float(most);
    }
    return out;
}

} // namespace

// 0x582040
int32_t EmitterChance::around(int32_t range) {
    range = std::abs(range);
    return range ? random::msvcRand(whole) % (2 * range) - range : 0;
}

// 0x582070
double EmitterChance::within(float range) {
    if (range == 0)
        return 0;
    const double much = share();
    return (much + much - 1) * range;
}

double EmitterChance::share() {
    constexpr float kOne = 1.0f / 32767;
    return random::msvcRand(fraction) * double(kOne);
}

void Emitter::addPicture(const std::string &name, const std::array<float, 4> &part) {
    _pictures.push_back({name, part});
}

Emitter::Stage *Emitter::newStage(int32_t number) {
    if (number < 0 || number >= kMostStages)
        return nullptr;
    if (_stages.size() <= size_t(number))
        _stages.resize(size_t(number) + 1);
    return &_stages[size_t(number)].emplace();
}

Emitter::Stage *Emitter::stage(int32_t number) {
    if (number < 0 || size_t(number) >= _stages.size() || !_stages[size_t(number)])
        return nullptr;
    return &*_stages[size_t(number)];
}

void Emitter::grow() {
    if (isFull() && _room < kMostParticles)
        _room += kMoreParticles;
}

// 0x583690, 0x583990
void Emitter::emit(EmitterChance &chance, int32_t number, const Model::Vec3 &place, bool smooth) {
    Stage *s = stage(number);
    if (!s)
        return;
    grow();
    const float all = _rate + s->owed;
    const float whole = std::floor(std::max(all, 0.0f));
    for (float i = 1; i <= whole && !isFull(); ++i) {
        Model::Vec3 at = place;
        if (smooth && s->last)
            for (size_t k = 0; k < at.size(); ++k)
                at[k] = (place[k] - (*s->last)[k]) * (i / all) + (*s->last)[k];
        begin(chance, _particles.emplace_back(), number, &at);
    }
    s->owed = all - whole;
    s->last = place;
}

// 0x583c00
void Emitter::emitAlong(EmitterChance &chance, int32_t number, const Model::Vec3 &from, const Model::Vec3 &to) {
    Stage *s = stage(number);
    if (!s)
        return;
    grow();
    const float all = _rate + s->owed;
    const float whole = std::floor(std::max(all, 0.0f));
    for (float i = 1; i <= whole && !isFull(); ++i) {
        const double much = chance.share();
        Model::Vec3 at;
        for (size_t k = 0; k < at.size(); ++k)
            at[k] = float((to[k] - from[k]) * much) + from[k];
        begin(chance, _particles.emplace_back(), number, &at);
    }
    s->owed = all - whole;
    s->last = from;
}

// 0x581a50
void Emitter::begin(EmitterChance &chance, Particle &p, int32_t number, const Model::Vec3 *place) const {
    if (number < 0 || size_t(number) >= _stages.size() || !_stages[size_t(number)])
        return;
    const Stage &s = *_stages[size_t(number)];
    const bool goesOn = !place;
    for (size_t k = 0; k < 3; ++k) {
        const float velocity = s.velocity.middle[k] + float(chance.within(s.velocity.range[k]));
        p.velocity[k] = velocity + (goesOn && s.keepsVelocity ? p.velocity[k] : 0);
        limit(p.velocity[k], s.fastest[k]);
    }
    for (size_t k = 0; k < 3; ++k)
        p.acceleration[k] = s.acceleration.middle[k] + float(chance.within(s.acceleration.range[k]));
    const float size = s.size.middle + float(chance.within(s.size.range));
    p.size = size + (goesOn && s.keepsSize ? p.size : 0);
    const float growth = s.growth.middle + float(chance.within(s.growth.range));
    p.growth = growth + (goesOn && s.keepsGrowth ? p.growth : 0);
    limit(p.growth, s.fastestGrowth);
    const int32_t angle = s.angle.middle + chance.around(s.angle.range);
    p.angle = angle + (goesOn && s.keepsAngle ? p.angle : 0);
    const double spin = s.spin.middle + chance.within(float(s.spin.range));
    p.spin = int32_t(spin + (goesOn && s.keepsSpin ? p.spin : 0));
    if (place) {
        p.sizeBefore = p.size;
        p.angleBefore = s.angle.middle;
        for (size_t k = 0; k < 3; ++k)
            p.place[k] = (*place)[k] + p.velocity[k];
        p.before = *place;
    }
    p.age = 0;
    p.life = s.life + chance.around(s.lives);
    p.stage = number;
}

void Emitter::move(Particle &p) const {
    const Stage &s = *_stages[size_t(p.stage)];
    p.before = p.place;
    for (size_t k = 0; k < 3; ++k) {
        p.acceleration[k] += s.moreAcceleration[k];
        p.velocity[k] += p.acceleration[k];
        limit(p.velocity[k], s.fastest[k]);
        p.place[k] += p.velocity[k];
    }
    p.sizeBefore = p.size;
    p.growth += s.moreGrowth;
    limit(p.growth, s.fastestGrowth);
    p.size += p.growth;
    p.angleBefore = p.angle;
    p.angle += p.spin;
}

// 0x5814f0
void Emitter::update(EmitterChance &chance) {
    const size_t before = _particles.size(); // those made now don't move yet
    for (size_t i = 0; i < before; ++i) {
        // A copy of it, which then goes its own way.
        const auto copy = [&](int32_t stage) {
            grow();
            if (isFull())
                return false;
            const Particle own = _particles[i];
            begin(chance, _particles.emplace_back(own), stage, nullptr);
            return true;
        };
        const Stage &was = *_stages[size_t(_particles[i].stage)];
        if (++_particles[i].age >= _particles[i].life && was.next != -1) {
            const int32_t next = was.next;
            const Stage *then = stage(next);
            begin(chance, _particles[i], next, nullptr);
            for (int32_t k = 1; then && k < then->becomes && copy(next); ++k) {}
        }
        if (_particles[i].age >= _particles[i].life)
            continue;
        move(_particles[i]);
        // The program works out places along its way for these, and then has them all where it is.
        const Stage &is = *_stages[size_t(_particles[i].stage)];
        if (is.trail != -1)
            for (int32_t k = 0; k < std::max(is.trails, 1) && copy(is.trail); ++k) {}
    }
    std::erase_if(_particles, [](const Particle &p) { return p.age == p.life; });
}

// 0x580210
void Emitter::draw(Scene &scene, float part) const {
    if (!_shown || _sceneStage < 0 || _particles.empty())
        return;
    const Placed camera = scene.cameraOf(_sceneStage);
    std::vector<SceneBatch> batches(_pictures.size());
    for (const Particle &p : _particles) {
        const Stage &s = *_stages[size_t(p.stage)];
        if (p.life <= 0)
            continue;
        const double t = (p.age + double(part)) / p.life;
        const auto picture = int32_t(t * (s.pictures[1] - s.pictures[0]) + s.pictures[0]);
        if (picture < 0 || size_t(picture) >= _pictures.size())
            continue;
        SceneVertex middle{.colour = between(s.colours, t)};
        for (size_t k = 0; k < 3; ++k)
            middle.place[k] = (p.place[k] - p.before[k]) * part + p.before[k];
        const float size = (p.size - p.sizeBefore) * part + p.sizeBefore;
        const auto angle = int32_t(float(p.angle - p.angleBefore) * part + float(p.angleBefore));
        const auto corners = spriteCorners(size, size, angle);
        const std::array<float, 4> &of = _pictures[size_t(picture)].part;
        for (const size_t i : {0, 1, 2, 2, 1, 3}) {
            SceneVertex v = middle;
            const Model::Vec3 beside = camera.turned({corners[i][0], corners[i][1], 0});
            for (size_t k = 0; k < 3; ++k)
                v.place[k] += beside[k];
            v.uv = {of[i % 2 ? 2 : 0], of[i / 2 ? 3 : 1]};
            batches[size_t(picture)].vertices.push_back(v);
        }
    }
    std::vector<SceneBatch> &drawn = scene.stage(_sceneStage).drawn;
    for (size_t i = 0; i < batches.size(); ++i) {
        if (batches[i].vertices.empty())
            continue;
        batches[i].texture = _pictures[i].name;
        batches[i].blended = true;
        batches[i].adds = isAdded(_pictures[i].name);
        drawn.push_back(std::move(batches[i]));
    }
}

} // namespace reluva::gamepp
