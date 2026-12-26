// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/belongings.h"
#include "engines/jedi/world/shots.h"
#include "engines/jedi/world/stage.h"
#include "engines/jedi/world/turns.h"

#include <array>
#include <cstdint>
#include <map>
#include <string_view>

namespace reluva::jedi {

/**
 * The weapon in the player's hand: what it shows, and what firing it does
 * (docs/engines/jedi/games/darkforces/systems/fighting.md).
 */
class Weapon {
public:
    /** By the game's own numbers. */
    enum Kind : int {
        kFist,
        kPistol,
        kRifle,
        kDetonator,
        kRepeater,
        kFusionCutter,
        kMortar,
        kMine,
        kConcussionRifle,
        kCannon,
        kKinds,
    };
    /** For `choose`: the one before this. */
    static constexpr int kLast = -1;

    /** @param stage And the shots have to outlive it; its state's belongings say which is in hand. */
    Weapon(Stage &stage, Shots &shots);

    /** Whether one that's empty gives way to the next best: a setting of the game. */
    void setAutomatic(bool automatic) { _isAutomatic = automatic; }

    /** One tick of the clock: how soon each trigger can be pulled again (0x1efb0). */
    void tick();
    /** Its turn in a frame (0x428f0). */
    void run() { _turns.run(); }
    /** The super charge's (0x48238). */
    void runCharge() { _charge.run(); }

    /** Pulls a trigger, and lets go of both. */
    ///@{
    void pull(bool second) { _turns.tell(kPull, second); }
    void letGo() { _turns.tell(kLetGo); }
    ///@}
    /** Takes another in hand. It has to be there. */
    void choose(int kind);
    /** Shows the hand as it is now that there's more of it. */
    void lookAgain() { _picture = restingPicture(); }
    /** The same with a hand that goes down first. */
    void showAgain() { _turns.tell(kSwitch, _kind); }
    /** Takes the next or the one before of those that there are (0x2e834). */
    void chooseNext(bool forwards);
    /** Puts it away, or takes it out again. */
    void stow() { _turns.tell(kStow); }
    /** Fires faster for a while, and uses half as much. */
    void charge();
    void endCharge();

    /** Whether there's one to be had. */
    static bool isCarried(const Belongings &carried, int kind);

    /** What's drawn: the weapon, its picture, and how far that's moved from its place. */
    ///@{
    int kind() const { return _kind; }
    int picture() const { return _picture; }
    int offsetX() const { return _offsetX; }
    int offsetY() const { return _offsetY; }
    /** Whether the player's steps don't sway it: one that's fired is held steady. */
    bool isSteady() const { return _isSteady[size_t(_kind)]; }
    /** Whether it's put away, and not drawn. */
    bool isStowed() const { return _isStowed; }
    ///@}
    /** Whether a trigger is held. */
    bool isPulled() const { return _isPulled; }
    /** Whether the super charge is on, and shown so: it blinks before it ends. */
    ///@{
    bool isCharged() const { return _isCharged; }
    bool showsCharge() const { return _showsCharge; }
    ///@}
    /** The light it makes, in 32nds of the most. */
    int light() const { return _light; }

private:
    // What it's told.
    static constexpr int kSwitch = 1;
    static constexpr int kPull = 2;
    static constexpr int kLetGo = 3;
    static constexpr int kStow = 4;

    /** Where a shot goes. */
    struct Aim {
        int pitch = 0;
        int yaw = 0;
        Fixed sinPitch = 0;
        Fixed cosPitch = 0;
        Fixed x = 0;
        Fixed z = 0;
    };
    /** How often a trigger that's held is due (0x1eef2). */
    struct Trigger {
        int period = 0; // in ticks; 0 for never
        int count = 0;
        int due = 1;
    };
    struct Gun;

    const Belongings &carried() const { return _stage.state.carried; }
    int ammunition() const;
    const SceneObject &player() const { return _stage.object(_stage.state.object); }
    int pick(int normal, int charged) const { return _isCharged ? charged : normal; }

    Task loop();
    /** Obeys what it was told in the last wait, but for a switch, which has to wait (0x47c90). */
    Task heed();
    /** Shows a picture for so long, and all over again if it's told something. */
    Task show(int picture, int ticks);
    Task hold(int ticks);
    /** Moves the picture, step by step (0x47d9c). @param delay Of each step, in ticks. */
    Task slide(int picture, int x, int y, int dx, int dy, int steps, int delay);
    Task raise();
    Task lower();
    Task changeOver();
    /** Takes the best that's left in hand. */
    Task giveWay();
    Task fire();
    Task fireFist();
    Task firePistol();
    Task fireRifle();
    Task throwDetonator();
    Task fireRepeater();
    Task fireFusionCutter();
    Task fireMortar();
    Task layMine();
    Task fireConcussionRifle();
    Task fireCannon();
    Task clickEmpty(const char *sound);
    Task chargeUp();

    int restingPicture() const;
    void stopRepeating();
    void restartTriggers();
    void spend(Supply supply, int count);
    /** Has the enemies near enough hear it. */
    void makeNoise();
    /** Plays a sound of its own, from its start again if it's still heard. */
    void play(const char *name);
    /** Where shots come from: the eyes. */
    Vector3 eyes() const;
    Vector3 fromEyes(const Vector3 &way) const;
    Aim aimAt(int pitch, int yaw) const;
    /** Straight ahead, but for a scatter. */
    Aim scatter(int spread, int pitch = 0);
    /** The same, or at an enemy in sight that's nearly there (0x48028). */
    Aim takeAim(const Vector3 &muzzle, int spread);
    /** Fires one, and one more for each that was due since. */
    void shoot(const Gun &gun, Trigger &trigger, const Aim &aim);
    /** @param ahead how much farther on it already is. */
    void shootOne(int kind, const Aim &aim, const Vector3 &muzzle, const Vector3 &ahead);
    /** How much farther on a shot is that should have been fired earlier. */
    static Vector3 along(const Aim &aim, Fixed gone);

    Stage &_stage;
    Shots &_shots;
    Turns _turns;
    Turns _charge;
    Aim _lastAim; // of whichever weapon

    int _kind = kFist;
    int _last = kPistol;
    int _next = kFist; // what it was last told to be
    bool _mustSwitch = false;
    bool _isAutomatic = false;
    bool _isStowed = false;
    bool _isPulled = false;
    bool _isSecond = false; // which trigger
    /** For each of them: one changed for another while fired stays so until it's let go of (0x42a13, 0x42a57). */
    std::array<bool, kKinds> _isSteady{};
    bool _isCharged = false;
    bool _showsCharge = false;
    int _rounds = 0;
    int _tube = 1; // of the fusion cutter's four
    bool _tubesGoDown = false;
    Trigger _first;
    Trigger _second;

    int _picture = 0;
    int _offsetX = 0;
    int _offsetY = 0;
    int _light = 0;

    std::map<std::string_view, int> _sounds; // the last of each
    int _repeating = 0;                      // the repeater's, as long as it's fired
};

} // namespace reluva::jedi
