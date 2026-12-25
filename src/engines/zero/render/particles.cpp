// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/render/particles.h"

#include "common/random.h"
#include "engines/zero/battle/vectors.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace reluva::zero {

namespace {

constexpr int kMostInBurst = 127;       // (0x5018d8)
constexpr size_t kMostParticles = 1000; // of an emitter's
constexpr float kLeastWait = 0.001f;
constexpr float kFades = 0.8f; // from this share of the furthest it's seen (0x503946)

float draw(std::mt19937 &random, const EffectRange &range) {
    return range.at(random::unit(random));
}

} // namespace

int Particles::start(const Effect &effect, size_t file, const gfx::Mat4 &frame, const gfx::Vec3 &velocity) {
    Source source;
    source.file = file;
    source.frame = frame;
    source.before = originOf(frame);
    source.velocity = velocity;
    source.running = begin(effect.emitters, 0);
    const int id = _next++;
    _sources.emplace(id, std::move(source));
    return id;
}

void Particles::move(int id, const gfx::Mat4 &frame) {
    if (const auto it = _sources.find(id); it != _sources.end())
        it->second.frame = frame;
}

void Particles::stop(int id) {
    if (const auto it = _sources.find(id); it != _sources.end())
        it->second.stopped = true;
}

std::vector<Particles::Running> Particles::begin(const std::vector<EffectEmitter> &emitters, float age) {
    std::vector<Running> out;
    for (const EffectEmitter &emitter : emitters) {
        Running running;
        running.emitter = &emitter;
        running.next = age + draw(_random, emitter.startDelay);
        running.left = emitter.most.low < 0 ? -1 : int(draw(_random, emitter.most));
        running.ribbon = ++_ribbons;
        out.push_back(std::move(running));
    }
    return out;
}

Particles::Particle Particles::make(const EffectEmitter &emitter, float born, const Moment &moment) {
    Particle out;
    out.born = born;
    gfx::Vec3 way{};
    for (size_t i = 0; i < 3; ++i)
        way[i] = draw(_random, emitter.spread[i]);
    if (emitter.even)
        way = unit(way);
    gfx::Vec3 from{};
    for (size_t i = 0; i < 3; ++i)
        from[i] = draw(_random, emitter.offset[i]);
    from = along(from, way, draw(_random, emitter.placeScale));
    out.place = gfx::transformPoint(moment.frame, from);
    out.speed = times(turned(moment.frame, way), draw(_random, emitter.speed));
    out.speed = along(out.speed, moment.velocity, draw(_random, emitter.inherit));
    out.size = draw(_random, emitter.size);
    out.size *= draw(_random, emitter.scale);
    for (size_t i = 0; i < 4; ++i)
        out.color[i] = draw(_random, emitter.first[i]);
    out.turn = draw(_random, emitter.turn);
    out.turning = draw(_random, emitter.turning);
    out.carried = begin(emitter.carried, born);
    return out;
}

// What an emitter gives off from one age of its source's to the next, and
// what its particles that are emitters do. `at` says where it is by then.
void Particles::run(Running &running, float age, float until, bool gives, const gfx::Vec3 &eye, const Path &at) {
    const EffectEmitter &emitter = *running.emitter;
    if (gives && emitter.farthest > 0 && length(minus(originOf(at(until).frame), eye)) > emitter.farthest)
        gives = false;
    while (gives && running.left != 0 && running.next <= until) {
        const Moment moment = at(emitter.follows ? until : std::max(age, running.next));
        int count = std::clamp(int(draw(_random, emitter.burstCount)), 1, kMostInBurst);
        if (running.left > 0) {
            count = std::min(count, running.left);
            running.left -= count;
        }
        // One long past, as after a stall, is only counted.
        if (running.next + emitter.life > until)
            for (int i = 0; i < count && running.particles.size() < kMostParticles; ++i)
                running.particles.push_back(make(emitter, running.next, moment));
        running.next += std::max(kLeastWait, draw(_random, emitter.burstDelay));
    }
    if (!gives)
        running.next = std::max(running.next, until);

    for (Particle &particle : running.particles)
        for (Running &carried : particle.carried)
            run(carried, age, until, until < particle.born + emitter.life, eye, [&](float when) {
                Moment moment;
                moment.frame = gfx::identity();
                const float lived = std::max(0.0f, when - particle.born);
                const gfx::Vec3 place = plus(particle.place, stagedWay(emitter.speeds, particle.speed, lived));
                std::copy(place.begin(), place.end(), moment.frame.begin() + 12);
                const std::array<float, 4> speed =
                    staged(emitter.speeds, {particle.speed[0], particle.speed[1], particle.speed[2], 0}, lived, 3);
                moment.velocity = {speed[0], speed[1], speed[2]};
                return moment;
            });
    std::erase_if(running.particles, [&](const Particle &particle) {
        return until >= particle.born + emitter.life &&
               std::all_of(particle.carried.begin(), particle.carried.end(),
                           [](const Running &carried) { return carried.particles.empty(); });
    });
}

void Particles::update(float seconds, const gfx::Vec3 &eye) {
    if (seconds <= 0)
        return;
    for (auto it = _sources.begin(); it != _sources.end();) {
        Source &source = it->second;
        const float age = source.age;
        const float until = age + seconds;
        const gfx::Vec3 now = originOf(source.frame);
        const gfx::Vec3 step = minus(now, source.before);
        const auto at = [&](float when) {
            Moment moment{source.frame, plus(source.velocity, times(step, 1 / seconds))};
            const gfx::Vec3 place = along(source.before, step, std::clamp((when - age) / seconds, 0.0f, 1.0f));
            std::copy(place.begin(), place.end(), moment.frame.begin() + 12);
            return moment;
        };
        bool over = true;
        for (Running &running : source.running) {
            run(running, age, until, !source.stopped, eye, at);
            over = over && running.particles.empty() && (source.stopped || running.left == 0);
        }
        source.age = until;
        source.before = now;
        it = over ? _sources.erase(it) : std::next(it);
    }
}

void Particles::see(const Running &running, float age, size_t file, const gfx::Vec3 &eye,
                    std::vector<ParticleSeen> &out) {
    const EffectEmitter &emitter = *running.emitter;
    for (const Particle &particle : running.particles) {
        for (const Running &carried : particle.carried)
            see(carried, age, file, eye, out);
        const float lived = age - particle.born;
        if (lived < 0 || lived >= emitter.life || emitter.shape == ParticleShape::kEmitter)
            continue;
        ParticleSeen seen;
        seen.emitter = &emitter;
        seen.file = file;
        seen.ribbon = running.ribbon;
        seen.place = plus(particle.place, stagedWay(emitter.speeds, particle.speed, lived));
        seen.color = staged(emitter.colors, particle.color, lived, 4);
        for (size_t i = 0; i < 4; ++i)
            seen.color[i] = std::clamp(seen.color[i], 0.0f, 1.0f) * emitter.color[i];
        if (emitter.hues) {
            const std::array<float, 3> color = colorOfHue(seen.color[0], seen.color[1], seen.color[2]);
            std::copy(color.begin(), color.end(), seen.color.begin());
        }
        if (lived < emitter.fadeIn)
            seen.color[3] *= lived / emitter.fadeIn;
        if (emitter.farthest > 0) {
            const float share = length(minus(seen.place, eye)) / emitter.farthest;
            seen.color[3] *= std::clamp((1 - share) / (1 - kFades), 0.0f, 1.0f);
        }
        seen.size = staged(emitter.sizes, {particle.size, 0, 0, 0}, lived, 1)[0];
        if (seen.color[3] <= 0 || seen.size <= 0)
            continue;
        const std::array<float, 4> speed =
            staged(emitter.speeds, {particle.speed[0], particle.speed[1], particle.speed[2], 0}, lived, 3);
        seen.speed = {speed[0], speed[1], speed[2]};
        seen.turn = (particle.turn + particle.turning * lived) * std::numbers::pi_v<float> / 180;
        constexpr int kFrames = 16;
        if (emitter.frameTime > 0)
            seen.frame = int(lived / emitter.frameTime) % kFrames;
        out.push_back(seen);
    }
}

std::vector<ParticleSeen> Particles::seen(const gfx::Vec3 &eye) const {
    std::vector<ParticleSeen> out;
    for (const auto &[id, source] : _sources)
        for (const Running &running : source.running)
            see(running, source.age, source.file, eye, out);
    return out;
}

} // namespace reluva::zero
