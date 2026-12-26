// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/sfc/host/battle.h"

#include <cstdint>
#include <deque>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace reluva::sfc {

/**
 * Flies the player's ship in a battle by the game's own keys and clicks,
 * choosing them from what the battle holds each moment (Battle): for
 * testing the missions headless, where inputs fixed in advance lose any
 * fight that needs answering. It targets the game's nearest enemy as the
 * game counts the sides, follows it with the helm, slows to turn when it's
 * close and off the bow, fires each kind of weapon when the enemy is
 * within its reach (photons only within 90 degrees of the bow) and
 * reinforces the weaker of the shields facing it.
 * (docs/engines/sfc/games/sfc2/systems/battle.md, The pilot)
 */
class Pilot {
public:
    /** One input: a key (Reluva's key code), or a click on the screen where key is 0 (none it makes now). */
    struct Action {
        uint32_t key = 0;
        int x = 0;
        int y = 0;
        /** For a click, false to move the pointer there only: the ESG panel's OFFLINE took a click only after it. */
        bool down = true;
        /** For a key, held with Ctrl, as Ctrl+1 sets weapon group 1. */
        bool ctrl = false;
        /** For a click, held with Shift, as a Shift-click takes a weapon out of those selected. */
        bool shift = false;
    };

    /** The pilot of the program running on this CPU. */
    explicit Pilot(const x86::Cpu &cpu) : _battle(cpu) {}

    /**
     * The input for this frame, pressed now and released at the next;
     * called each frame the game shows.
     * @param frame frames shown since the program started
     */
    std::optional<Action> step(uint64_t frame);
    /**
     * Keeps close by the ship of this name instead of seeking a fight, as
     * when its screen is all that's safe (a minefield).
     */
    void escort(const std::string &ship) { _escort = ship; }
    /**
     * While escorting, runs in once to the object of this name, beams it
     * the cargo of the transporters' first BEAM OUT icon and goes back;
     * while capturing, tows the prize to it.
     */
    void deliver(const std::string &object) { _deliver = object; }
    /**
     * Flies first to the ship of this name, round the asteroids in the
     * way, steering by clicks on the view; then fights as usual.
     */
    void approach(const std::string &ship) { _approach = ship; }
    /**
     * Fights the ships of this name first, one after another, though the
     * game doesn't count them enemies: a neutral the mission needs gone
     * (J'Accuse's jamming platforms). Flies to each round what's in the
     * way, as an approach does, then fights it; then fights as usual.
     */
    void attack(const std::string &ship) { _attack.push_back(ship); }
    /**
     * Fights the ships of this name as attack() does, but only once every
     * ship to board is taken: Massacre's transport, chased after its
     * station is boarded.
     */
    void attackAfter(const std::string &ship) { _attackAfter.push_back(ship); }
    /**
     * Circles the body of this name with the helm's orbit, and fires from
     * there on the ships named to attack, else on an enemy, else on the
     * body: Orion Moon's base fires on what comes closer. For a while after
     * the ship it fired on dies it fires on the body at any charge: the
     * base is open to harm just after a ship it launched dies.
     */
    void orbit(const std::string &body) { _orbit = body; }
    /**
     * Fights ships from between two ranges, not close in: within `nearest`
     * it turns away and runs till a little beyond it, then comes back; it
     * fires only within `farthest`, and leaves fighters alone while a ship
     * is in reach. For drone ships against ESGs, which destroy drones
     * launched close by.
     */
    void standOff(float nearest, float farthest) {
        _standNear = nearest;
        _standFar = farthest;
    }
    /**
     * Before all else, flies to the object of this name, slowing as it
     * nears, and hails it: targets it, then clicks the communications
     * icon, HAIL and the first offer (The Battle of Claw's Edge's relay
     * offers REINFORCEMENTS); then goes on as asked otherwise. Given
     * more than one, hails each in turn: Temple In The Sky's pulsar is
     * hailed with the secret Sevrin's transport sends.
     * @param from the frame before which this hail waits, going on as
     *        asked otherwise: Bomber Men's freighter takes its order for
     *        the second base only once its bomb is off.
     * @param reach the range this one is hailed from, for this hail alone;
     *        0 for hailFrom's: The Wheel of Pain's freighter and Mirak are
     *        hailed from the usual range, its planet from beyond its radius.
     */
    void hail(const std::string &object, uint64_t from = 0, float reach = 0) { _hail.push_back({object, from, reach}); }
    /**
     * Hails from this range rather than kHailReach's: Homeworld Bound's
     * Romulans lower their shields only to a hail from transporter range.
     */
    void hailFrom(float range) { _hailReach = range; }
    /**
     * Slows for a hail this far out from its reach rather than the moon's
     * braking distance: Dilithium Dance's cargo, a few hops of 15 to 70 each,
     * was crawled to at kHailSpeed from the start.
     */
    void hailSlowFrom(float range) { _hailSlow = range; }
    /**
     * Uses the Mirak's tractor panel, laid out apart from the Federation's:
     * ENGAGE below its banner, ROTATE a dial beside BEAM STRENGTH.
     */
    void mirakPanels() { _mirak = true; }
    /** Flies by this place, in the world's units, on the way to the ship to approach, board or attack. */
    void via(float x, float y) { _via = {x, y}; }
    /**
     * Approaches the ship of this name and holds it with the tractor beam,
     * then tows it toward the map's nearest side, or to the object named
     * by deliver(). Ships named by attack() are fought first: Tug of War's
     * guards wore a battleship down while it towed.
     */
    void capture(const std::string &ship) {
        _approach = ship;
        _capture = ship;
    }
    /**
     * Fires on the ship captured while it's towed: its phasers as in a
     * fight, and Z whenever a plasma torpedo or PPD is armed. For a prize
     * to destroy, not deliver: The War Criminals' freighter, held from
     * Organia while it was shot.
     */
    void fireWhileTowing() { _towFire = true; }
    /**
     * Keeps the ship's ESG offline, so that Z doesn't spend it at any range,
     * till a hostile ship or drone is near its sphere's edge; then
     * puts it online by its panel's radius button and fires. The ESG's mount
     * is clicked at this place in the weapons display to bring up its panel
     * ((60, 291) on the L-FF). Clicking it leaves the ESG the only weapon
     * selected, so the others are first saved as weapon group 1, the ESGs
     * Shift-clicked out of it, and selected again by 1 after; the ESG is
     * fired by its mount and Z alone, not by the fight's Z. Given once for
     * each ESG, in the order of the ship's mounts.
     */
    void esgMount(int x, int y) { _esgAt.emplace_back(x, y); }
    /**
     * Boards the ship of this name, after any named before: closes on it
     * (by the place to pass first, if one is given), sends the marines across to capture it and goes on to the next once
     * it's no longer the enemy's or gone; then fights as usual. One yet to come is waited for, fighting meanwhile.
     */
    void board(const std::string &ship) { _board.push_back(ship); }
    /**
     * Brings down the shield facing it of each ship it boards before
     * sending marines: holds off at this range and fires till it's down,
     * as a ship is destroyed by the phasers' full weight close in. Not by
     * default: A Thief In The Night's transports were taken by sending the
     * marines again, and firing on them changed what the campaign offered after.
     */
    void unshield(float range) { _unshieldFrom = range; }
    /**
     * Holds at this range from the ship of this name and fires on it till
     * it's gone, then fights as usual: Dropping The Hammer's planet and
     * Operation Tyr's starbase destroy what comes closer, but not what
     * fires from beyond their guns' reach.
     */
    void bombard(const std::string &ship, float range) {
        _bombard = ship;
        _bombardFrom = range;
    }
    /**
     * From this frame goes no faster than this: at full speed a
     * dreadnought's phasers charged little or not at all, the power
     * going to the engines.
     * @param most the speed; 0 for the ship's most
     */
    void speedCap(uint64_t from, float most) {
        _speedCapFrom = from;
        _speedCap = most;
    }
    /**
     * The bearing nearest this one, in degrees from the bow and positive
     * to the right, along which the ship's way ahead misses the asteroids
     * given; this one when every way is blocked.
     */
    static float clearCourse(const Battle::Object &player, const std::vector<Battle::Object> &asteroids, float bearing);
    /** A line saying what it saw and chose last, for a log; empty when nothing changed. */
    const std::string &note() const { return _note; }

private:
    /** What to do now, by what the battle holds; queued, as step gives one a frame. */
    std::vector<Action> decide(uint64_t frame);
    /** What to do now as an escort: keep by the ship escorted, or deliver. */
    std::vector<Action> escorting(uint64_t frame, const Battle::Object &player,
                                  const std::vector<Battle::Object> &ships);
    /**
     * Shields and weapons, against this target: the weaker facing toward it reinforced, what reaches fired.
     * @param eager fire phasers on any charge, not waiting for a volley
     */
    void fire(uint64_t frame, const Battle::Object &player, const Battle::Object &target, std::vector<Action> &out,
              bool eager = false);
    /**
     * T, until the player's target is this object; false once it is.
     * @param ally press the game's Select Ally (U) instead, which goes round the player's side only
     */
    bool aim(uint64_t frame, const Battle::Object &player, const Battle::Object &object, std::vector<Action> &out,
             bool ally = false);
    /**
     * Along the clear way nearest this bearing, steering by clicks on the view; that way's bearing.
     * @param wanted the speed to go at; below 0, its most
     */
    float travel(uint64_t frame, const Battle::Object &player, const std::vector<Battle::Object> &asteroids,
                 float bearing, std::vector<Action> &out, float wanted = -1);
    /** On the way to the place to pass first; false once it's passed, or when there's none. */
    bool passing(uint64_t frame, const Battle::Object &player, const std::vector<Battle::Object> &asteroids,
                 std::vector<Action> &out);
    /** What to do now to hail the object named: going to it, targeting it, clicking. */
    std::vector<Action> hailing(uint64_t frame, const Battle::Object &player, const std::vector<Battle::Object> &ships,
                                const std::vector<Battle::Object> &asteroids);
    /** What to do now on the way to the ship to approach. */
    std::vector<Action> approaching(uint64_t frame, const Battle::Object &player,
                                    const std::vector<Battle::Object> &ships,
                                    const std::vector<Battle::Object> &asteroids);
    /** Following and firing on this enemy, one of so many hostile. */
    /** The fight from standOff's ranges, at the nearest ship among `foes`; none when no ship is left. */
    std::optional<std::vector<Action>> holdingOff(uint64_t frame, const Battle::Object &player,
                                                  const std::vector<Battle::Object> &ships,
                                                  const std::vector<Battle::Object> &asteroids,
                                                  const std::set<int> &foes);
    /** Takes the ESG offline, or brings it online and fires it; true when it has input to give. */
    bool esg(uint64_t frame, const Battle::Object &player, const std::vector<Battle::Object> &ships,
             const std::vector<Battle::Object> &seekers, const std::vector<Battle::Object> &asteroids,
             const std::set<int> &foes, std::vector<Action> &out);
    std::vector<Action> fight(uint64_t frame, const Battle::Object &player, const Battle::Object &target,
                              size_t hostile);
    /** Orbiting this body and firing from there. */
    std::vector<Action> orbiting(uint64_t frame, const Battle::Object &player, const Battle::Object &body,
                                 const std::vector<Battle::Object> &ships);
    /** What to do now to capture the ship approached. */
    /** The way to the map's side nearest the prize, from its edges' corners; none without two. */
    static std::optional<std::pair<float, float>> nearestSide(const Battle::Object &prize,
                                                              const std::vector<Battle::Object> &edges);
    /** Turns a tow toward the way (dx, dy), which needn't be of unit length. */
    void tow(uint64_t frame, const Battle::Object &player, float dx, float dy, std::vector<Action> &out);
    std::vector<Action> capturing(uint64_t frame, const Battle::Object &player,
                                  const std::vector<Battle::Object> &ships, const std::vector<Battle::Object> &edges);
    /** What to do now to board the first of the ships to board. */
    std::vector<Action> boarding(uint64_t frame, const Battle::Object &player, const std::vector<Battle::Object> &ships,
                                 const std::vector<Battle::Object> &asteroids);
    /** What to do now to fire on the ship to bombard from its range. */
    std::vector<Action> bombarding(uint64_t frame, const Battle::Object &player, const Battle::Object &target);
    /** The 2D map shown, then clicked to turn the ship this many degrees, positive to the right. */
    void head(uint64_t frame, const Battle::Object &player, float bearing, std::vector<Action> &out);
    /** Follow and speed, to come up to this object at this speed. */
    /** The most it may go at by this frame: the ship's most, or speedCap's when that's lower. */
    float most(uint64_t frame, const Battle::Object &player) const;
    void steer(uint64_t frame, const Battle::Object &player, const Battle::Object &object, float wanted,
               std::vector<Action> &out);
    /** Ships the game counts against the player's side. */
    static std::set<int> hostiles(const std::vector<Battle::Object> &ships, int player);

    Battle _battle;
    std::deque<Action> _queue;
    std::string _note;
    std::string _lastNote;
    int _playerId = -1;    ///< the ship it's flying
    bool _started = false; ///< red alert given
    int _shield = -1;      ///< the shield last reinforced: 0 forward, round to the right
    // The frames from which it may press each thing again, and the target it followed.
    uint64_t _nextSelect = 0;
    uint64_t _nextFire = 0;
    uint64_t _nextFollow = 0;
    uint64_t _nextSpeed = 0;
    float _peakCharge = 0;   ///< the phasers' most charge since they last fired
    uint64_t _peakSince = 0; ///< the frame that charge was reached
    int _followed = -1;
    uint64_t _alertCheck = 0; ///< the next frame to see whether red alert is on
    float _alertCharge = 0;   ///< the phasers' lowest charge since the last look
    bool _alertFirst = false; ///< the next look is the first, after the press
    uint64_t _nextHelm = 0;
    uint64_t _mapFrom = 0; ///< the frame the 2D map, called up, may be clicked from; 0 when not called
    std::string _approach;
    /** An object to hail, from its frame and range. */
    struct Hail {
        std::string object;
        uint64_t from = 0;
        float reach = 0; ///< 0 for _hailReach's
    };
    std::deque<Hail> _hail;                      ///< the objects to hail first, in turn
    int _hailed = 0;                             ///< the hail's clicks given
    float _hailReach = 0;                        ///< the range to hail from; 0 for kHailReach
    float _hailSlow = 0;                         ///< how far beyond the reach a hail slows; 0 for the moon's
    bool _mirak = false;                         ///< the tractor panel laid out as the Mirak's
    uint64_t _nextHail = 0;                      ///< the frame the next may be
    std::optional<std::pair<float, float>> _via; ///< the place to pass first, till passed
    bool _arrived = false;                       ///< it has come up to the ship to approach
    std::vector<std::string> _attack;            ///< the ships to fight first, whatever their side
    std::set<std::string> _attackSeen;           ///< those of them seen standing
    std::vector<std::string> _attackAfter;       ///< the ships to fight once the boardings are done
    float _standNear = 0;                        ///< standOff's ranges; 0 to close in
    float _standFar = 0;
    bool _opening = false; ///< running out to _standFar
    std::string _orbit;    ///< the body to circle
    int _orbited = -1;     ///< the body the orbit was pressed on
    int _foe = -1;         ///< the ship last fired on from the orbit
    uint64_t _window = 0;  ///< till when the body is fired on at every chance
    std::string _capture;
    bool _tractored = false;                 ///< J and ENGAGE pressed on the ship to capture
    bool _towFire = false;                   ///< fireWhileTowing()
    std::vector<std::pair<int, int>> _esgAt; ///< esgMount()
    uint64_t _esgFrom = 0;                   ///< the frame the ESG is first managed, once red alert has settled
    bool _grouped = false;                   ///< all weapons saved as group 1
    uint64_t _nextEsg = 0;
    uint64_t _towFrom = 0; ///< the frame the tow's turning begins
    int _turning = 0;      ///< ROTATE held: 1 right, -1 left, 0 stopped
    uint64_t _nextTurn = 0;
    std::string _escort;
    std::string _deliver;
    std::deque<std::string> _board; ///< the ships still to board, the first now
    bool _boardSeen = false;        ///< the first has come
    float _unshieldFrom = 0;        ///< the range to bring down a boarded ship's shield from; 0 not to
    bool _shieldDown = false;       ///< the first's shield facing the player was seen down since marines last went
    int _boardClicks = 0;           ///< the security panel's clicks given of three, 0 when none are owed
    uint64_t _nextBoardClick = 0;   ///< the frame the next of them is given
    uint64_t _beamAgain = 0;        ///< the frame marines may be sent to the first again; 0 before they first are
    std::string _bombard;           ///< the ship to fire on from afar
    float _bombardFrom = 0;         ///< the range it's fired on from
    uint64_t _speedCapFrom = 0;     ///< the frame speedCap's speed holds from
    float _speedCap = 0;            ///< speedCap's speed; 0 for the ship's most
    bool _attacked = false;         ///< it or the ship it escorts has been hurt
    /** Where a delivery stands: not begun, running in, beamed and going back, done. */
    enum class Delivery { kWaiting, kRunning, kReturning, kDone };
    Delivery _delivery = Delivery::kWaiting;
    int _energized = 0; ///< presses of ENERGIZE given
    uint64_t _nextEnergize = 0;
};

} // namespace reluva::sfc
