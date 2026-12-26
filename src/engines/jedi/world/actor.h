// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/collision.h"
#include "engines/jedi/world/stage.h"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace reluva::jedi {

/** What a body is to do next; each of its parts has one, and the last to give theirs is heeded. */
struct Course {
    Vector3 place;
    int pitch = 0;
    int yaw = 0;
    int roll = 0;
    /** A second. */
    ///@{
    Fixed speed = 0;
    Fixed rise = 0;
    ///@}
    int turnSpeed = 0; // the same, in angle units; 0 for at once
    /** Which of these count. */
    ///@{
    bool goes = false; // seen from above
    bool climbs = false;
    bool turns = false;
    ///@}
    bool stays = false; // whatever the rest says

    /** Whether an object is just so (0x2610c). */
    bool isMet(const SceneObject &object) const;
};

/** Moves and turns an object that has a goal, and what throws it about (0x289b8). */
class Drive {
public:
    /** What it can do, and get over. */
    struct Body {
        Fixed step = 0x38000;
        Fixed drop = 4 * kOne;
        bool isOnGround = true; // it doesn't climb by itself
        bool falls = true;
        bool slides = false; // along what's in its way
    };

    Drive(Stage &stage, int object);

    Body body;
    Vector3 knock; // what it has been thrown by, a second

    /** For one that takes more room than its object does. */
    void setHeight(Fixed height) { _height = height; }
    void setRadius(Fixed radius) { _radius = radius; }
    /** 0x28ad4 */
    void take(const Course &course);
    /** Its goal, for what has no actor to change as it goes. */
    ///@{
    Course &course() { return _course; }
    const Course &course() const { return _course; }
    ///@}
    /** Throws it up so that it comes down about a place, the way it looks (0x255e4). @param extra Of its pitch. */
    void leap(const Vector3 &to, Fixed speed, int extra);
    /** Has it go nowhere by itself, till it has a goal again. */
    void stay() { _course.stays = true; }
    /** Slows the throw, and has it fall (0x29054). @return Whether it came down too hard. */
    bool fall();
    /** 0x28a60 */
    void run();
    /** Whether it has come to lie, or is under water (0x264c0). */
    bool isSettled() const;

    /** The same with the fall, for what has no actor: its goal stays till it has another (0x267a0). */
    void runLoose();
    /** Whether a wall stopped it in this frame. */
    bool hitWall() const { return _wall.wall >= 0; }
    /** The same, or another object. */
    bool hitAnything() const { return hitWall() || _obstacle.object >= 0; }

    /** Whether something stopped it. One that flies climbs through an opening instead, if it can (0x29280). */
    bool isBlocked(Course &course) const;
    /** Sends it along what's in its way (0x29398). @param last When it was last done. */
    void turnAside(Course &course, uint32_t &last);

private:
    void turn();
    void move();
    /** Loses what of the throw goes into the last thing in its way. */
    void turnKnock();
    /** @return Whether something was in its way. */
    bool push(const Vector3 &by, Fixed drop);

    SceneObject &object() { return _stage.object(_object); }
    const SceneObject &object() const { return _stage.object(_object); }

    Stage &_stage;
    int _object;
    Fixed _height;
    Fixed _radius;
    Course _course;
    Vector3 _thrown; // in this frame
    /** From the last time that something stopped it, or didn't. */
    ///@{
    bool _isStopped = false;
    Obstacle _obstacle;
    ///@}
    WallPlace _wall; // that stopped it in this frame
    WallPlace _slid; // that it went along
};

/** What an enemy is doing, by the original's numbers for it: each kind has its own action of its sprite for them. */
enum class Doing {
    kWalk,
    kAttack,
    kDiePunched,
    kDie,
    kLieDead,
    kSleep,
    kEndAttack,
    kThrow,
    kEndThrow,
    kFlinch = 12,
    kSurface = 14,
    kKinds = 16,
};
/** Which action each is; -1 for none. */
using Actions = std::array<int, size_t(Doing::kKinds)>;

/** A sprite's action being gone through (0x26214). */
struct Playing {
    int action = -1;
    int rate = 5;  // frames a second, about
    int first = 0; // of its frames
    int frames = 1;
    bool isOnce = false;
    bool isOver = false;
    bool isNew = true;
    uint32_t last = 0;
    Fixed at = 0;
};

/** How a blast throws one that's hurt by it. */
Vector3 thrownBy(const Notice &notice, const SceneObject &object);

class Actor;

/** One of the things that an actor minds, in its own time. */
class Part {
public:
    /** What `heed` says when it leaves its next turn as it was, and `run` for one that needs none any more. */
    static constexpr uint32_t kNever = ~uint32_t(0);

    explicit Part(Actor &actor) : _actor(actor) {}
    virtual ~Part() = default;
    Part(const Part &) = delete;
    Part &operator=(const Part &) = delete;

    /** @return The clock after which it's to run again. */
    virtual uint32_t run() = 0;
    /** @return The same. */
    virtual uint32_t heed(const Notice &) { return kNever; }

    /** Says when it goes to sleep, if it's what does that. */
    virtual void sleepAt(uint32_t /*clock*/) {}

    uint32_t next = 0;

protected:
    Actor &_actor;
    Course _course;
    Playing _playing;
};

/**
 * An enemy, or another thing that can be hurt
 * (docs/engines/jedi/games/darkforces/systems/enemies.md).
 */
class Actor {
public:
    static constexpr uint32_t kLookEvery = 0x48; // while asleep

    /** What sounds it makes when it sees the player. */
    enum class Voice { kOwn, kOfficer, kTrooper };

    Actor(Stage &stage, int number, const Actions &actions) : stage(stage), number(number), _actions(actions) {}

    Stage &stage;
    const int number; // the object's
    std::unique_ptr<Drive> drive;

    bool isAsleep = true;
    bool wakes = true;
    Voice voice = Voice::kOwn;
    const char *alert = nullptr;
    int view = 0x2555;    // how much it sees of what's far
    bool walks = false;   // and shows it
    int alertPlaying = 0; // the sound's number
    uint32_t nextLook = kLookEvery;
    /** Whether it sees the player now, and where it last did. */
    ///@{
    bool sees = false;
    Level::Vertex lastSeen;
    ///@}

    /** Adds what it minds less than all it has already. */
    void takeOn(std::unique_ptr<Part> part) { _parts.insert(_parts.begin(), std::move(part)); }

    /** Its turn in a frame, awake (0x25ff2). */
    void run();
    /** 0x265c4, but for waking up. */
    void heed(const Notice &notice);
    /** Puts off its next look about while asleep. */
    void look();
    /** 0x263e4 */
    void sleep();
    /** Has it be awake, without a word, till the clock says so; Part::kNever for always. */
    void stayAwake(uint32_t sleepsAt);
    /** Takes it, and its object, away (0x26480). */
    void leave();
    bool isGone() const { return _isGone; }
    /** Its object has been taken away. */
    void forget() { _isGone = true; }

    SceneObject &object() { return stage.object(number); }
    bool isSprite() const { return stage.object(number).kind == SceneObject::Kind::kSprite; }
    int actionFor(Doing doing) const { return _actions[size_t(doing)]; }
    /** 0x262fc */
    void begin(Playing &playing, Doing doing) const;
    /** Shows it in this frame, unless a part that it minds more shows its own (0x263d8). */
    void show(Playing &playing) {
        if (playing.action >= 0)
            _shown = &playing;
    }
    void throwBy(const Vector3 &by) const {
        if (drive)
            drive->knock = drive->knock + by;
    }
    /** Whether the player is in sight, now (0x334ac). */
    bool seesPlayer() { return canSeePlayer(stage, number); }

    /** 0x334ac */
    static bool canSeePlayer(Stage &stage, int from);
    /** The same for one that looks ahead, but for what's near (0x3353c). */
    static bool notices(Stage &stage, int from, int view, Fixed near);
    /** Goes on with an action (0x26214). */
    static void advance(Playing &playing, SceneObject &object, uint32_t clock);
    /** Has one go on at another rate (0x262c0). */
    static void setRate(Playing &playing, int rate, uint32_t clock);
    /** Starts an action from its first frame. */
    static void begin(Playing &playing, const Stage &stage, const SceneObject &object, int action);

private:
    Actions _actions;
    std::vector<std::unique_ptr<Part>> _parts;
    Playing *_shown = nullptr;
    bool _isGone = false;
};

} // namespace reluva::jedi
