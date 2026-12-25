// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/classes.h"

#include <cstdint>
#include <vector>

namespace reluva::zero {

/** What a weapon is doing. */
enum class WeaponState : uint8_t {
    kIdle,
    kCharge, ///< Its trigger is held, for more strength.
    kFire,
    kReload,
    kOverheat,
};

/** What a weapon did, for its sounds, its flash and its holder's animation. */
enum class WeaponEvent : uint8_t { kShot, kEmpty, kReload, kReloaded, kOverheat, kCooled, kCharge, kSwing };

/** One shot, throw, or blow of a weapon's. */
struct Release {
    const WeaponClass *type; ///< With what its strength makes of it.
    float strength = 1;      ///< 0 to 1.
    float yawSpread = 0;     ///< Radians it may go off by, either way.
    float pitchSpread = 0;
    int barrel = 0; ///< How many shots came before it: they take turns.
};

/** A weapon in a soldier's hands: its trigger, rounds and heat (0x4e2b50). */
class Weapon {
public:
    /** How it's held. */
    struct Hold {
        bool pressed = false; ///< The trigger.
        bool reload = false;
        bool ready = true; ///< Whether its holder can use it now.
        bool moving = false;
        Posture posture = Posture::kStand;
    };

    /** The class must outlive it. `clips` come beyond the one that's in it. */
    Weapon(const WeaponClass &type, int clips);

    /** Goes on. @return What it let go. */
    std::vector<Release> update(float seconds, const Hold &hold);
    /** What it did since the last time this was asked. */
    std::vector<WeaponEvent> takeEvents();

    const WeaponClass &type() const { return *_type; }
    WeaponState state() const { return _state; }
    float stateTime() const { return _stateTime; }
    int rounds() const; ///< In the clip.
    int clips() const { return _clips; }
    /** Adds clips, up to what it started with. @return Whether it took any. */
    bool addClips(float clips);
    float heat() const { return _heat; } ///< 0 to 1.
    float strength() const;              ///< How far it's charged, 0 to 1.
    bool isEmpty() const;
    /** A shield's strength left, and whether it's on. */
    float shield() const { return _shield; }
    bool shieldOn() const { return _shieldOn; }
    /** Takes a hit on the shield. @return What it didn't stop. */
    float hitShield(float amount);

private:
    void enter(WeaponState state);
    void shoot(const Hold &hold, float strength, std::vector<Release> &out);
    void fire(float seconds, const Hold &hold, std::vector<Release> &out);
    void updateShield(float seconds, const Hold &hold);
    void updateMelee(float seconds, const Hold &hold, std::vector<Release> &out);
    bool canShoot() const;
    void afterShot(const Hold &hold);

    const WeaponClass *_type;
    WeaponState _state = WeaponState::kIdle;
    float _stateTime = 0;
    float _clip = 1; // what's left of it
    int _clips;
    int _mostClips;
    float _partClip = 0; // what power-ups gave that doesn't make one yet
    float _heat = 0;
    bool _hot = false;
    float _sinceShot = 1000;
    float _spread = 0;
    int _salvosLeft = 0;
    float _salvoWait = 0;
    float _strength = 1;
    int _barrel = 0;
    bool _was = false; // the trigger
    float _shield;
    bool _shieldOn = false;
    bool _struck = false; // this swing
    std::vector<WeaponEvent> _events;
};

} // namespace reluva::zero
