// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tgb/formats/effect.h"
#include "engines/tgb/scene/scene_object.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

// What a scene has of particle effects: the orbs
// (docs/engines/tgb/games/majestymanor/formats/eff.md, How particles move).

namespace reluva::tgb {

/** The particles that one of an effect's emitters has in the air. */
class ParticleStream {
public:
    /** Both have to outlive it. `random` gives the next number from 0 to 1. */
    ParticleStream(const Effect &effect, const Emitter &emitter, std::function<float()> random);

    struct Particle {
        Spot place;
        Spot speed; ///< In a second, before what its speed over its life makes of it.
        float age = 0;
        float life = 0; ///< In seconds, as its age.
        // What it was made with, that its life's graphs are shares of.
        Spot fullSize;
        float fullSpeed = 0;
        // As it is now.
        Spot size;
        Colour colour;
    };

    /** Moves them on, and makes the new ones that `effectAge` calls for, if it still does, at a place. */
    void advance(float seconds, float effectAge, bool makesMore, Spot place);
    /** The oldest first, which is how they're drawn. */
    const std::vector<Particle> &particles() const { return _particles; }
    /** None is left, and it starts again. */
    void clear();
    void restart() { _waiting = 0; }

private:
    // A graph of the emitter's, its spread, and the share of both that the effect takes.
    struct Range {
        const Graph *base;
        const Graph *spread;
        const Graph *share; // may be null
    };

    float pick(const Range &range, float effectAge);
    float between(float from, float to);
    Particle make(float effectAge, Spot place);
    void update(Particle &particle, float seconds) const;

    const Emitter &_emitter;
    std::function<float()> _random;
    Range _life;
    Range _quantity;
    Range _width;
    Range _height;
    Range _speed;
    Range _force;
    Range _angle;
    Range _arc;
    const Graph *_widthOverLife;
    const Graph *_heightOverLife;
    const Graph *_speedOverLife;
    const Graph *_red;
    const Graph *_green;
    const Graph *_blue;
    const Graph *_visibility;
    const Graph *_effectVisibility;
    std::vector<Particle> _particles;
    float _waiting = 0; // the time not made into particles yet
};

/** What of an emitter isn't supported, for the log; empty for nothing. */
std::string unsupportedPart(const Effect &effect, const Emitter &emitter);

/** t2dParticleEffect: an effect, which shows once it's played. */
class ParticleEffect : public SceneObject {
public:
    using SceneObject::SceneObject;
    static void describe(Fields &fields);

    /** Reads its file; false, and logged, if it can't. It keeps the place and size it had. */
    bool load(const std::string &name);
    /** `restarts` takes away the particles there are. False, and logged, if it can't. */
    bool play(bool restarts);
    /** Makes no more particles; those in the air go on if `lets`. The script is told once there are none. */
    void stop(bool lets);

    void advance(float seconds) override;
    void draw(const SceneView &view) const override;

private:
    void end();

    std::string _file;
    std::unique_ptr<const Effect> _effect;
    std::vector<ParticleStream> _streams; // one for each emitter
    float _age = 0;
    bool _isPlaying = false;
    bool _isStopping = false;
};

void addParticles(Interface &interface);

} // namespace reluva::tgb
