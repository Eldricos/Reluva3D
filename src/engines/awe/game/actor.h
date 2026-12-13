// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/awe/formats/ac2.h"
#include "engines/awe/game/animator.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// A character's behaviour in motoe.exe (its ANIM part, 0x403e10..0x405940,
// and the turns of 0x4411f0..0x4420b0): which file an animation's name
// plays, full-body or over it; blinking and idle variations; its head
// turned and its eyes; its body rotated at the pace of its turning
// animation; talking. The scripts' character verbs (anim, turn, look,
// rotate, animate) end here. See docs/engines/awe/games/motoe/systems/characters.md.

namespace reluva::awe {

/**
 * An animation's file name (after `<who>_`) for the engine's name of it:
 * the idles the engine counts and picks (idle1, talkidle1, sitidle1...)
 * end in as many digits as the game's files have (GameInfo::
 * animationDigits); any other name is a script's own, as it is.
 */
std::string animationFileName(const std::string &name, int digits);

/** A character's animations as the game drives them, for one character in a scene. */
class Actor {
public:
    /** How it loads `<who>_<name>.gr2`: null if there's no such file. */
    using Loader = std::function<std::shared_ptr<const Animation>(const std::string &name)>;
    /** Whether a condition holds (the renamed animations', MODL's). */
    using Test = std::function<bool(const std::string &condition)>;

    /** Its settings from the scene's record (MODL, ANIM; defaults else). */
    Actor(const Model &model, const Ac2Record *record, Loader load, Test test, unsigned seed = 1);

    /** The animations it plays. */
    ///@{
    Animator &animator() { return _animator; }
    const Animator &animator() const { return _animator; }
    ///@}

    /** A full-body animation (idle1, walk, rotatel...: 0x4049e0), which replaces the last; else one laid over it. */
    static bool isBase(std::string_view name);
    /**
     * Plays an animation (0x404b00): its renamed file, or with MODL's
     * prefix (sitidle1), or itself; `loops` 0 for ever; `ease` 0 for the
     * default; `weight` 0 for its mask's; `asBase` in the base's slot
     * whatever its name. The name played, "" if none.
     */
    std::string play(std::string_view name, int loops, float ease, float weight = 0, bool asBase = false);
    /** Placed in a scene (0x4052d0): idle1 for ever, or walk. */
    void activate(bool walking = false);

    /**
     * "anim `<name>` [w] [loops] [ease]" (0x40c367): finite gestures fade
     * first. The name it plays as ("" if none: no file); onAnimDone(that
     * name) when it ends.
     */
    std::string anim(std::string_view name, float weight, int loops, float ease, bool asBase = false);
    /**
     * The finite gestures on the body eased out (0x4048f0): as a gesture
     * is played, as a line starts, and as a walk starts.
     */
    void stopGestures();
    /**
     * How long the gestures ease out (setEases), and a talking idle as
     * another replaces it: Orient Express's 0.3 s for both (0x4048f0,
     * 0x4043af); negative, each over its own ease in.
     */
    void setEases(float gestures, float talkIdle) { _gestureEase = gestures, _talkIdleEase = talkIdle; }
    /**
     * "turn": the head toward a heading (degrees, the game's: 0 faces +Z,
     * more is to the character's left), up (1), down (2) or level (0)
     * (0x4412b0); within 2 degrees of the body's (`body`), nothing.
     * @param ease The seconds the new turn eases in over.
     */
    void turnHead(float heading, float body, int upDown, float ease = 0.5f);
    /**
     * "turn up|down [w]" (headup, headdown), and "turn home"; `seconds`
     * the ease out, each animation's own if negative.
     */
    ///@{
    void headAnimation(std::string_view name, float weight, float ease = 0.5f);
    void headHome(float seconds = -1);
    ///@}
    /**
     * Evil Under the Sun's eyes, face and pose (euts.exe 0x442190,
     * 0x442210, 0x442290): what plays on the layer eases out over
     * `seconds` (each its own if 0), then `name` plays at `weight`, easing
     * in over `seconds` or 0.25; "home" plays nothing.
     */
    void playOn(int layer, std::string_view name, float seconds, float weight);
    /** "look `<left|right|home>` [w]": the eyes (0x4411f0). */
    void look(std::string_view where, float weight);
    /**
     * "rotate": the body from `from` to a heading in degrees (0x441c90),
     * the shorter way with the turning animation for how far; false if
     * it's within 2 degrees already. onRotateDone() when it gets there.
     */
    bool rotateTo(float heading, float from);
    /** Whether rotateTo()'s turn is under way. */
    bool rotating() const { return _rotating; }
    /** "animate `<seconds>`": the animations' clocks jump on. */
    void advance(float seconds);

    /**
     * Dialogue: a line starts (0x404720), the mouth moves or not
     * (0x4046c0, 0x4046f0), the line ends (0x404760).
     */
    ///@{
    void lineStart();
    void mouth(bool on);
    void lineEnd();
    ///@}
    /** While a conversation is on screen idle variations wait. */
    void setConversation(bool on) { _conversation = on; }

    /**
     * Moves on by `seconds`: blinks, idle variations, the animations, a
     * rotation (the heading in degrees is the character's, turned here).
     */
    void update(float seconds, float &heading);

    /**
     * How far a base animation carries the body in one play: along the
     * model's axes, and turned (degrees). From its root bone (Bip01).
     * `carried` and `carriedTurn` are what's left of that in the pose
     * played as the base: its mask can leave the bones that carry it at
     * rest (the walks and runs leave GrannyRootBone out), and then the
     * body doesn't go along with the clip at all.
     */
    struct Motion {
        float drift[3] = {0, 0, 0};
        float turn = 0;
        float carried[3] = {0, 0, 0};
        float carriedTurn = 0;
    };
    /** An animation's Motion on this character, worked out once and kept. */
    Motion motion(const Animation &animation);

    // An "anim"'s animation has ended (by the name anim() gave), and a
    // rotateTo() has got there.
    std::function<void(const std::string &name)> onAnimDone;
    std::function<void()> onRotateDone;

private:
    std::shared_ptr<const Animation> load(const std::string &name);
    std::string resolve(std::string_view name);
    int rand();
    void resetIdleTimer();
    void idleVariation();
    void ending(const Animator::Slot &s);

    Animator _animator;
    Loader _loader;
    Test _test;
    const Ac2Record *_record;
    std::map<std::string, std::shared_ptr<const Animation>> _loaded;
    std::map<const Animation *, Motion> _motions;
    float _talkEase = 0.15f;
    float _gestureEase = 0.3f;
    float _talkIdleEase = 0.3f;
    float _blinkMin = 5;
    float _blinkMax = 8;
    float _idleMin = 8;
    float _idleMax = 12;
    int _chance2 = 50;
    int _chance3 = 30;
    int _chance4 = 20;
    int _idles = 0;
    int _talkIdles = 0;
    float _blinkLeft = 0;
    float _idleLeft = 0;
    bool _conversation = false;
    bool _rotating = false;
    float _target = 0;  // degrees
    int _direction = 1; // +1 left, -1 right
    float _pace = 200;  // degrees a second
    unsigned _random;
};

/** Degrees in [0, 360). */
float normalizeDegrees(float d);

} // namespace reluva::awe
