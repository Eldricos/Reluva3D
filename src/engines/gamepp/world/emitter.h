// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/scene/scene.h"
#include "engines/gamepp/snapshot.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::gamepp {

/** The random numbers of every emitter: two rows of their own, which nothing else of the game draws from. */
struct EmitterChance {
    uint32_t whole = 0xabbadaba;
    uint32_t fraction = 0xabbadaba;
    void keep(Snapshot &s) { s(whole, fraction); }

    /** From -range up to, but not, range. */
    int32_t around(int32_t range);
    /** Within `range` either way; not a float, for what's then made whole. */
    double within(float range);
    /** From 0 to 1. */
    double share();
};

/**
 * Smoke, dust, sparks and flames: small pictures turned to the camera,
 * each of which goes through stages of movement, size, turning and colour
 * (docs/engines/gamepp/systems/particles.md). Lengths of time are in the
 * game's frames, and so are speeds.
 */
class Emitter {
public:
    /** A value and how far from it, either way, one can be. */
    template<typename Value>
    struct Spread {
        Value middle{};
        Value range{};
        void keep(Snapshot &s) { s(middle, range); }
    };
    struct Stage {
        int32_t next = -1;   ///< The stage after it; -1 for none.
        int32_t life = 0;    ///< In frames.
        int32_t lives = 0;   ///< How far from that.
        int32_t becomes = 1; ///< How many there are of each in the stage after.

        Spread<Model::Vec3> velocity;
        Spread<Model::Vec3> acceleration;
        Model::Vec3 moreAcceleration{}; ///< In each frame.
        Model::Vec3 fastest{10000, 10000, 10000};
        bool keepsVelocity = false; ///< Adds to what it had in the stage before.

        Spread<float> size{1, 0};
        Spread<float> growth;
        float moreGrowth = 0;
        float fastestGrowth = 10000;
        bool keepsSize = false;
        bool keepsGrowth = false;

        Spread<int32_t> angle; ///< In 65536ths of a turn.
        Spread<int32_t> spin;
        bool keepsAngle = false;
        bool keepsSpin = false;

        std::array<uint32_t, 2> colours{}; ///< Color values of the scripts', at its start and its end.
        std::array<int32_t, 2> pictures{};

        int32_t trail = -1; ///< The stage of what it leaves behind; -1 for nothing.
        int32_t trails = 0; ///< How many in a frame.

        float owed = 0; ///< The part of one that the rate still asks for.
        std::optional<Model::Vec3> last;
        void keep(Snapshot &s) {
            s(next, life, lives, becomes, velocity, acceleration, moreAcceleration, fastest, keepsVelocity, size,
              growth, moreGrowth, fastestGrowth, keepsSize, keepsGrowth, angle, spin, keepsAngle, keepsSpin, colours,
              pictures, trail, trails, owed, last);
        }
    };

    Emitter() = default;
    /** @param rate How many come at each place given, for what asks at every frame. */
    void start(float rate) { *this = Emitter(rate); }
    /** @param part Its left, top, right and bottom, 0 to 1. */
    void addPicture(const std::string &name, const std::array<float, 4> &part);
    void setStage(int32_t stage) { _sceneStage = stage; }
    void show(bool shown) { _shown = shown; }
    /** As new, whatever it was; nullptr past the most there can be. */
    Stage *newStage(int32_t number);
    /** nullptr for one that hasn't been made. */
    Stage *stage(int32_t number);

    /** @param smooth Spread along the way from where the last ones of the stage came. */
    void emit(EmitterChance &chance, int32_t stage, const Model::Vec3 &place, bool smooth);
    /** Anywhere on the way from one place to another. */
    void emitAlong(EmitterChance &chance, int32_t stage, const Model::Vec3 &from, const Model::Vec3 &to);
    /** One frame. */
    void update(EmitterChance &chance);
    /** Adds them to what their stage draws. @param part How far it is to the next frame. */
    void draw(Scene &scene, float part) const;

    size_t count() const { return _particles.size(); }
    void keep(Snapshot &s) { s(_rate, _room, _sceneStage, _shown, _pictures, _stages, _particles); }

private:
    struct Picture {
        std::string name;
        std::array<float, 4> part{};
        void keep(Snapshot &s) { s(name, part); }
    };
    struct Particle {
        Model::Vec3 place{};
        Model::Vec3 before{}; ///< A frame ago, as the rest that end so.
        Model::Vec3 velocity{};
        Model::Vec3 acceleration{};
        float size = 0;
        float sizeBefore = 0;
        float growth = 0;
        int32_t angle = 0;
        int32_t angleBefore = 0;
        int32_t spin = 0;
        int32_t life = 0;
        int32_t age = 0;
        int32_t stage = 0;
        void keep(Snapshot &s) {
            s(place, before, velocity, acceleration, size, sizeBefore, growth, angle, angleBefore, spin, life, age,
              stage);
        }
    };

    explicit Emitter(float rate) : _rate(rate) {}
    /** Room for more, the first time there's none in a command or for each in an update. */
    void grow();
    bool isFull() const { return _particles.size() >= _room; }
    /** @param place Where a new one comes; nullptr for one that goes on from another stage. */
    void begin(EmitterChance &chance, Particle &p, int32_t stage, const Model::Vec3 *place) const;
    void move(Particle &p) const;

    float _rate = 8;
    size_t _room = 0;
    int32_t _sceneStage = -1;
    bool _shown = true;
    std::vector<Picture> _pictures;
    std::vector<std::optional<Stage>> _stages;
    std::vector<Particle> _particles;
};

} // namespace reluva::gamepp
