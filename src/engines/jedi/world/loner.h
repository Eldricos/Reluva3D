// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/actor.h"
#include "engines/jedi/world/minds.h"
#include "engines/jedi/world/turns.h"

#include <cstdint>
#include <optional>

namespace reluva::jedi {

/**
 * Something in a mission that has a task of its own, unlike an Actor: what it
 * does is one long routine, with waits in it. The object it's of may be gone
 * before that is done.
 */
class Loner {
public:
    /** What it can be told besides a Notice. */
    enum Message : int { kNoticed = 1, kLost, kSwitchedOn, kSwitchedOff };

    Loner(Stage &stage, const Arms &arms, int number)
        : _stage(stage), _arms(arms), _number(number), _turns(stage.clock) {}
    virtual ~Loner() = default;
    Loner(const Loner &) = delete;
    Loner &operator=(const Loner &) = delete;

    /** Has it start in its next turn. */
    void start() { _turns.start(live()); }
    /** What it decides to do, in its first turn in a frame. */
    virtual void think() { _turns.run(); }
    /** How it moves, in its second. */
    virtual void move() {}
    /** @return For a hit that it throws back, the angle of what was hit. */
    virtual std::optional<int> heed(const Notice &) { return std::nullopt; }
    /** Another object goes. */
    virtual void miss(int /*object*/) {}

    /** The object's. */
    int number() const { return _number; }
    bool isGone() const { return _isGone; }
    void forget() { _isGone = true; }
    void tell(int message, int argument = 0) { _turns.tell(message, argument); }

protected:
    /** What it does, for one whose think isn't its own. */
    virtual Task live() { return {}; }

    /** Waits so many ticks, or till it's told something. */
    Task rest(uint32_t ticks);
    /** Takes its object away. */
    void leave();
    int play(const char *sound) const;

    SceneObject &object() { return _stage.object(_number); }
    const SceneObject &object() const { return _stage.object(_number); }
    const SceneObject &player() const { return _stage.object(_stage.state.object); }
    /** Whether the player is in a straight line of sight, whatever the light. */
    bool hasSightOfPlayer() const { return canSee(_stage.scene, object(), player()); }
    int angleToPlayer() const;
    /** As far as roughDistance goes, seen from above. */
    Fixed flatDistanceToPlayer() const;
    /** The same and how much higher the one is than the other. */
    Fixed distanceToPlayer() const;
    /** Hits the player past their shields, as all of these do (0x2ecf0). */
    void hitPlayer() const;
    /** Whether so many or fewer come of a throw from 0 to 100. */
    bool happens(int inHundred) { return _stage.dice.upTo(100) <= inHundred; }

    Stage &_stage;
    Arms _arms;
    const int _number;
    Turns _turns;
    bool _isTold = false; // something in its last wait that it's still to act on
    bool _isGone = false;
};

/** One that moves, or turns at least, and can be destroyed. What it does goes by a state, 0 for being asleep. */
class LoneEnemy : public Loner {
public:
    LoneEnemy(Stage &stage, const Arms &arms, int number, Fixed health)
        : Loner(stage, arms, number), _drive(stage, number), _health(health) {}

    /** 0x267a0 */
    void move() override;
    std::optional<int> heed(const Notice &notice) override;

protected:
    static constexpr int kAsleep = 0;
    static constexpr uint32_t kLookEvery = 0x91; // while asleep

    /** Does what its state asks for. */
    virtual Task act() = 0;
    /** Acts on what it was told last, or drops it. */
    virtual Task suffer() = 0;

    Task live() override;
    /** Waits, acting on what it's told, till there's no more of that. */
    Task pause(uint32_t ticks);
    /** The same till its sprite's action is over. */
    Task pauseTillPlayed();
    /** Waits for that without minding what it's told. */
    Task endure();
    /** Waits while asleep, till something wakes it into a state. */
    Task doze(int awake);

    /** Lowers its health. @return Whether that's all of it: then it's to die, and nothing's left to act on. */
    bool lose(Fixed harm, int dying);
    void begin(int action, bool isOnce);
    Course &course() { return _drive.course(); }

    Drive _drive;
    Playing _playing;
    Fixed _health;
    int _state = kAsleep;
    Notice _notice; // the last
    std::optional<int> _thrownBack;
    bool _isAlive = true;
};

/** One with a sprite that hunts the player, and is a boss perhaps. */
class Hunter : public LoneEnemy {
public:
    using LoneEnemy::LoneEnemy;

protected:
    /** How it goes looking for the player: for longer at a time whenever something stops it, up to a limit. */
    struct Search {
        uint32_t longer = 0x48;
        uint32_t longest = 0x48d;
        uint32_t knowsUntil = 0; // where the player was seen last
        uint32_t until = 0;
        uint32_t step = kShortest;
        bool isToChoose = true;
        uint32_t lastAside = 0;

        static constexpr uint32_t kShortest = 0x48;
    };
    Search newSearch(uint32_t longer, uint32_t longest) const;
    /** One frame of it. @return Whether something was in its way. */
    bool goOn(Search &search);

    /** The same as hasSightOfPlayer, and remembers where. */
    bool sees();
    bool isFacing() const { return object().yaw == _drive.course().yaw; }
    /** Heads for the player, or, once they're dead, anywhere. */
    void charge(int turnSpeed, Fixed speed);
    /** Turns that way, and goes on the way it looks as it does. */
    void head(int yaw, int turnSpeed, Fixed speed);
    /** Goes about the player, turned aside. */
    void circle(bool isBack, Fixed distance, int aside);
    /** Cries out, instead of what it has cried out last. */
    void cry(const char *sound);
    /** Goes through an action, whatever it's told, and then on with the one before. @param rate 0 for the sprite's. */
    Task stagger(int action, int rate = 0);
    /** What a blast does: it's all of its throw, not more. */
    void beThrown(int part);
    void beginFall(const char *sound);
    /** Waits till it's on the ground, and leaves its remains, unless in water. */
    Task settle();
    bool isInWater() const;
    void lieDead();
    /** Tells the mission's machines that a boss is dead (0x2693c). */
    void announceDeath() const;

    int _crying = 0;
    Level::Vertex _lastSeen;
};

} // namespace reluva::jedi
