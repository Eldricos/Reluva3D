// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/awe/formats/model.h"

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// A character's animations as the game plays them on Granny controls
// (motoe.exe's model instance, 0x4275d0..0x42a650): up to ten at once, on
// three layers. The body's (0) are blended bone by bone by their weights
// times their track masks: a full-body "base" animation (idle1, walk,
// rotatel) under gestures that weigh only the bones they move. The head's
// (1) and the eyes' (2) are laid over the body's pose, each bone pulled
// toward theirs by its mask. See docs/engines/awe/games/motoe/systems/characters.md.

namespace reluva::awe {

/** A character's animations playing, and the pose they make. */
class Animator {
public:
    /** How many animations may play at once: Orient Express's (setSlots). */
    static constexpr int kSlots = 10;
    /** The layers a slot plays on. */
    enum Layer { kBody = 0, kHead = 1, kEyes = 2, kFace = 3, kPose = 4 };
    /** A slot's state: playing, easing out at its end, or stopped and easing out. */
    enum State { kPlaying = 0, kEnding = 1, kStopped = 2 };

    /** An animation playing, and how. */
    struct Slot {
        std::string name; // as asked for, lower case ("idle1", "headleft")
        std::shared_ptr<const Animation> animation;
        int layer = kBody;
        bool base = false;
        int loops = 1;   // 0: for ever
        float clock = 0; // seconds since it started
        float ease = 0;  // the ease in, and out when stopped
        // easing out from outStart, for outLength
        float outStart = -1;
        float outLength = 0;
        int state = kPlaying;
        std::vector<float> mask;     // per model bone
        float maskWeight = 0;        // the weight it was played with
        std::vector<float> poseMask; // the pose's mask it was played under (per model bone; empty: none)
        // How far a loop carries the root (Bip01) along and turns it, taken
        // out as it plays: a walk's, a run's or a turn's (Actor::motion).
        float carried[3] = {0, 0, 0};
        float carriedTurn = 0; // degrees about the model's up
        /** Its weight now: eased in and out (Granny's smooth curve). */
        float weight() const;
        /** Seconds into the animation. */
        float time() const;
        /**
         * How its curves go on past their ends: wrapping round while it
         * loops for ever, or into the loop before or after when there is
         * one (granny2.dll's control loop state, 0x5001bbe0).
         */
        CurveLoop loop() const;
    };

    /** Nothing playing, on `model`, which must outlive it. */
    explicit Animator(const Model &model) : _model(&model) {}
    /** The character's model. */
    const Model &model() const { return *_model; }

    /**
     * Plays an animation (0x429f50): `loops` times (0: for ever), easing
     * in over `ease` seconds. `weight`, if not 0, replaces its mask's
     * weights (a gesture played lightly over what's under it). A base
     * animation eases the last base out. False if all ten slots are
     * taken.
     */
    bool play(std::string_view name, std::shared_ptr<const Animation> animation, int layer, bool base, int loops,
              float ease, float weight = 0);
    /**
     * The pose's mask (0x429f50, rebuilt as each base animation plays): a
     * weight by model bone that limits what plays over the base, so that a
     * seated character's gestures leave its legs to the base (MODL's
     * "TrackMasksit"). Empty: none.
     */
    ///@{
    void setPoseMask(std::vector<float> mask) { _poseMask = std::move(mask); }
    const std::vector<float> &poseMask() const { return _poseMask; }
    ///@}
    /**
     * A model's track mask by name ("sit": its bones' "TrackMasksit"), each
     * bone without a weight taking its parent's; empty if it has none.
     */
    static std::vector<float> modelMask(const Model &model, std::string_view name);

    /** The last animation played carries the root so far each loop (see Slot::carried). */
    void setCarry(const float carried[3], float turn);
    /**
     * Eases out (over `seconds`, or each one's own ease if negative) and
     * stops the slots `which` picks; a stopped slot doesn't report its end.
     */
    void stop(const std::function<bool(const Slot &)> &which, float seconds = -1);
    /**
     * Moves the clocks on. A finite animation eases out over its last
     * ease's time ("ending"), then ends ("finished", unless stopped).
     */
    void update(float seconds);
    /** The body's pose, with the head, eyes, face and pose over it. */
    void pose(Pose &out, const std::vector<BoneTurn> *turns = nullptr) const;
    /**
     * Another model posed by the same animations, by its bones' names: a
     * prop the character holds, whose bones its animations move too.
     */
    void poseFor(const Model &other, Pose &out) const;

    /**
     * Evil Under the Sun's animator: `slots` at once (its 15), and the
     * layers over the body laid on by the sum of their slots' weights,
     * each times its play's weight under 1, over the bones the layer's
     * latest animation has tracks for (euts.exe 0x429b04, 0x42c500).
     * Else Orient Express's: by the strongest slot, over its mask.
     */
    void setLayerRules(int slots, bool summed) { _slotCount = slots, _summed = summed; }

    /** The slots in use, in the order played. */
    const std::vector<Slot> &slots() const { return _slots; }
    /** The slot playing `name` (not stopped), or null. */
    const Slot *find(std::string_view name) const;
    /** Whether a slot whose name contains `part` is playing. */
    bool playing(std::string_view part) const;
    /** The base animation playing last (not stopped), or null. */
    const Slot *base() const;

    // Told, after update() has moved every clock, of a finite animation
    // that has started easing out at its end, and of one that has ended
    // (not one stopped).
    std::function<void(const Slot &)> onEnding;
    std::function<void(const Slot &)> onFinished;

private:
    // The slot's mask on `model`: its animation's track mask (`weight`
    // replacing its weights if not 0) times the pose's mask it was played
    // under, by bone name if `model` isn't the character's.
    std::vector<float> buildMask(const Model &model, const Animation *animation, float weight,
                                 const std::vector<float> &poseMask) const;
    // The slot's motion its loop has carried so far taken out of the
    // skeleton (its mask and the bones it has tracks for as blend has them).
    static void carryBack(const Model &model, const Slot &s, const std::vector<float> &mask,
                          const std::vector<bool> &bound, std::vector<BoneTransform> &local);
    // Blends the layer's slots: each bone's transform weighed by the
    // slots' weights times their masks; bones that weigh nothing stay at
    // rest. The strongest slot is returned through `strongest`.
    void blend(const Model &model, int layer, std::vector<BoneTransform> &out, std::vector<float> &total,
               const Slot **strongest) const;

    const Model *_model;
    std::vector<Slot> _slots;
    std::vector<float> _poseMask;
    int _slotCount = kSlots;
    bool _summed = false;
    std::array<std::vector<float>, 5> _layerTracks; // by layer, with _summed: 1 where its latest animation has a track
};

} // namespace reluva::awe
