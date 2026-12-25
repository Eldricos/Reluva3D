// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/effects.h"
#include "graphics/gfx3d.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <random>
#include <vector>

namespace reluva::zero {

/** A particle as it is now, to be drawn. */
struct ParticleSeen {
    const EffectEmitter *emitter = nullptr; ///< What it looks like.
    size_t file = 0;                        ///< The catalog's, where its texture is looked for first.
    int ribbon = 0;                         ///< The same for those of one streak, from the oldest on.
    gfx::Vec3 place{};
    gfx::Vec3 speed{};
    float size = 0; ///< Metres across.
    float turn = 0; ///< Radians.
    std::array<float, 4> color{};
    int frame = 0; ///< Which sixteenth of its picture an animated one shows.
};

/** Effects as they go on, and their particles. */
class Particles {
public:
    explicit Particles(uint32_t seed) : _random(seed) {}

    /**
     * Starts an effect, which must outlast it: x, y and z of its settings
     * are `frame`'s.
     * @return Its number, for the other calls; one that has ended is ignored there.
     */
    int start(const Effect &effect, size_t file, const gfx::Mat4 &frame, const gfx::Vec3 &velocity = {});
    /** Moves it. What it gives off until the next update comes from all along the way. */
    void move(int id, const gfx::Mat4 &frame);
    /** Lets it give off no more; its particles go on. */
    void stop(int id);
    void clear() { _sources.clear(); }

    /** Goes on by `seconds`. What's too far from `eye` gives off nothing. */
    void update(float seconds, const gfx::Vec3 &eye);
    /** Everything there is to draw. */
    std::vector<ParticleSeen> seen(const gfx::Vec3 &eye) const;
    /** How many effects go on. */
    size_t size() const { return _sources.size(); }

private:
    struct Particle;
    // An emitter at work.
    struct Running {
        const EffectEmitter *emitter = nullptr;
        float next = 0; // when it bursts next, by its source's age
        int left = 0;   // below 0: without an end
        int ribbon = 0;
        std::vector<Particle> particles;
    };
    struct Particle {
        float born = 0; // by its source's age
        gfx::Vec3 place{};
        gfx::Vec3 speed{};
        float size = 0;
        float turn = 0;
        float turning = 0;
        std::array<float, 4> color{};
        std::vector<Running> carried;
    };
    struct Source {
        size_t file = 0;
        gfx::Mat4 frame{};
        gfx::Vec3 before{}; // where it was at the last update
        gfx::Vec3 velocity{};
        float age = 0;
        bool stopped = false;
        std::vector<Running> running;
    };
    // Where an emitter is and how it moves, at an age of its source's.
    struct Moment {
        gfx::Mat4 frame{};
        gfx::Vec3 velocity{};
    };

    std::vector<Running> begin(const std::vector<EffectEmitter> &emitters, float age);
    // Where an emitter is by an age.
    using Path = std::function<Moment(float)>;
    void run(Running &running, float age, float until, bool gives, const gfx::Vec3 &eye, const Path &at);
    Particle make(const EffectEmitter &emitter, float born, const Moment &moment);
    static void see(const Running &running, float age, size_t file, const gfx::Vec3 &eye,
                    std::vector<ParticleSeen> &out);

    std::map<int, Source> _sources;
    std::mt19937 _random;
    int _next = 1;
    int _ribbons = 0;
};

} // namespace reluva::zero
