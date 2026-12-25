// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/soldier.h"
#include "engines/zero/battle/weapon.h"
#include "engines/zero/formats/animations.h"
#include "engines/zero/formats/catalog.h"

#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::zero {

/** The animations' own speed. */
constexpr float kAnimationRate = 30; // frames a second

/** Animations by name, out of the sets added. */
class AnimationBook {
public:
    /** The catalog must outlive it. */
    explicit AnimationBook(const Catalog &catalog) : _catalog(catalog) {}

    /** Adds those people move by, and the first person's arms. */
    void addPeople(size_t file);
    /** Adds a set, once. */
    void add(const std::string &set, size_t file);
    /** One by its name; null without it. */
    const Animation *find(std::string_view name) const;
    /**
     * Whoever holds a weapon of a bank: "stand_shoot" of "bazooka". What
     * it doesn't move, or all of it without one, is the rifle's.
     */
    const Animation *find(const std::string &bank, const std::string &move) const;
    /** Whether a bank has one of its own. */
    bool has(const std::string &bank, const std::string &move) const;

private:
    const Catalog &_catalog;
    std::set<std::string> _added;
    std::vector<std::unique_ptr<AnimationSet>> _sets;
    std::map<uint32_t, const Animation *> _byName;
    mutable std::map<const Animation *, Animation> _filled; // with the rifle's bones, as they're asked for
};

/** Which way a pose is turned and bent, over its animation. */
struct Bend {
    float travel = 0; ///< The legs' turn towards where they go, in radians to the left.
    float pitch = 0;  ///< The arms' and head's, up.
};

/**
 * What moves a soldier's bones: by what they do, how fast they go and what
 * they hold (docs/engines/zero/games/swbf/systems/animation.md).
 */
class SoldierAnimator {
public:
    /** All given must outlive it. */
    SoldierAnimator(const AnimationBook &book, const Skeleton &skeleton) : _book(book), _skeleton(skeleton) {}

    /** Goes on. `weapon` is what they hold; null without anything. */
    void update(float seconds, const Soldier &body, const Weapon *weapon);
    /** The same in a seat, moving by an animation. */
    void ride(float seconds, const Animation &pose);
    /**
     * Holding on to something that turns: between the nine frames of `pose`.
     * @param across 0 to 2, the way they aim, from left to right.
     * @param up 0 to 2, from up to down.
     */
    void hold(const Animation &pose, float across, float up);
    /** They've just been hit: 0 from the front, 1 the back, 2 the left, 3 the right. */
    void hit(int from);
    /** They've just shot, or swung. */
    void shot() { _sinceShot = 0; }
    /** A foot that has just come down. */
    enum class Step : uint8_t { kNone, kLeft, kRight };
    Step step() const { return _step; }
    /** Each bone now, in the model's space, which their Soldier::frame places. */
    const std::vector<gfx::Mat4> &pose() const { return _pose; }

private:
    // An animation being played.
    struct Playing {
        const Animation *animation = nullptr;
        float frame = 0;
        float rate = 1;
        bool loops = false;
        float roll = 0; // the whole body's turn while it plays
    };

    void choose(const Soldier &body, const std::string &bank, float seconds);
    void chooseMove(const Soldier &body, const std::string &bank, float seconds);
    void chooseThrown(const Soldier &body);
    void chooseDroideka(const Soldier &body);
    void play(const Animation *animation, bool loops, float blend, float roll = 0);
    void playUpper(const Animation *animation, float frame);
    std::vector<gfx::Mat4> localsOf(const Playing &playing) const;
    void turnFrom(int bone, const gfx::Mat4 &turn);
    void findStep(const Soldier &body);
    bool hangsFrom(int bone, int from) const;

    const AnimationBook &_book;
    const Skeleton &_skeleton;
    Playing _lower;
    std::vector<gfx::Mat4> _before; // what the last animation left, to blend from
    float _blend = 0;               // seconds of it left
    float _blendLength = 0;
    Playing _upper;
    float _upperShare = 0;
    Bend _bend;
    SoldierState _state = SoldierState::kStand;
    float _sinceShot = 1000;
    float _sinceHit = 1000;
    int _hitFrom = 0;
    float _lastYaw = 0;
    float _turning = 0; // radians a second, eased
    bool _landed = false;
    bool _leftFoot = false;
    std::vector<gfx::Mat4> _pose;
    Step _step = Step::kNone;
    bool _leftLower = false; // which foot was, the last time
};

/** Sets each bone partly to what another pose has: 0 none of it, 1 all. */
void blendInto(std::vector<gfx::Mat4> &locals, const std::vector<gfx::Mat4> &other, float share);

/** How far an animation's root goes in a second, played at its own speed. */
float groundSpeed(const Animation &animation);

} // namespace reluva::zero
