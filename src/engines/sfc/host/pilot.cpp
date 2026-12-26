// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/sfc/host/pilot.h"

#include "common/events.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace reluva::sfc {

namespace {

using Action = Pilot::Action;

Action press(uint32_t key) {
    return Action{key, 0, 0};
}

// The game's keys (Assets/specs/bindings.ini, and the readme's list).
constexpr uint32_t kRedAlert = 'r';
constexpr uint32_t kFaster = 's';
constexpr uint32_t kSlower = 'a';
constexpr uint32_t kFire = 'z';
constexpr int kEsg = 17;
constexpr uint32_t kNearestEnemy = '`';
constexpr uint32_t kNextTarget = 't';
// T went round Claw's Edge's Mirak and never came to the allied relay by them.
constexpr uint32_t kNextAlly = 'u';
constexpr uint32_t kDeselect = '\\'; // DeSelect in the game's bindings.ini
constexpr uint32_t kTransporters = 'n';
constexpr uint32_t kTractor = 'j';
// On the transporters' panel: the first icon under BEAM OUT, and ENERGIZE
// (docs/engines/sfc/games/sfc2/systems/hosting.md).
constexpr int kBeamOutX = 50;
constexpr int kBeamOutY = 427;
constexpr int kEnergizeX = 62;
constexpr int kEnergizeY = 380;
// The keypad's shield keys, by the shield facing the enemy: forward, then
// round to the right (ReinforceForwardShield, ...RightShield, ...).
constexpr uint32_t kReinforce[6] = {key::kKp0 + 8, key::kKp0 + 9, key::kKp0 + 3,
                                    key::kKp0 + 2, key::kKp0 + 1, key::kKp0 + 7};

// The helm's own steering: hold course on the target (HelmHold). Pressed
// again every so often, as the inputs that won Convoy Escort did, so that
// it follows whatever the target now is. Steering by clicks on the view
// let raiders sit off the beam as often.
constexpr uint32_t kFollow = key::kKpMultiply;
// The helm's orbit (HelmOrbit), for a target bigger than kObstacle: the
// follow flew a battleship into Orion Moon's base (radius 80).
constexpr uint32_t kOrbit = key::kKpPeriod;

// Steering by the 2D map (TAB, the panel at the top left): a click on it
// turns the ship toward the place clicked, the ship at kMapX, kMapY and
// north (the world's +y) up, whatever the view shows. Clicks on the view
// were reckoned from a camera a target turned, and at The War Criminals
// fell on Organia or the ships beside it and didn't steer. TAB leaves
// the map up if it's up; the click waits kMapSettle for it, since on the
// helm's panel it would land on a High Energy Turn. Within kOnCourse it
// holds on. Seen in play, 19 December 2026.
constexpr uint32_t kMap = key::kTab;
constexpr int kMapX = 87;
constexpr int kMapY = 128;
constexpr float kMapReach = 50.0f;
constexpr uint64_t kMapSettle = 20;
constexpr float kOnCourse = 5.0f;
constexpr uint64_t kHelmSettle = 30;
// A way is clear when no asteroid comes within kClearance of the ship's
// path for kLookAhead ahead (in the world's units, ten to a unit of
// range; the asteroids lie 100 apart); ways are tried kCourseStep degrees
// apart, nearest the one wanted first. Within kArrived of the ship to
// approach, it fights as usual.
// Anything bigger than kObstacle, a planet, blocks a way as an asteroid
// does, kClearance beyond its radius: the helm's follow and an approach
// to range 30 flew a battleship into Organia (radius 150).
constexpr float kClearance = 70.0f;
constexpr float kObstacle = 50.0f;
constexpr float kLookAhead = 250.0f;
constexpr float kCourseStep = 15.0f;
constexpr float kArrived = 30.0f;
// T picked Organia at range 88, not freighters 130 off.
constexpr float kPickReach = 80.0f;

// A hail (The Battle of Claw's Edge's relay, which answers "Target out of
// range!" from 230): flown to at full speed, slowed to kHailSpeed within
// kHailSlow (a moving one followed and caught up on as an escort is),
// and within kHailReach the helm let be, the object targeted,
// and the communications icon, HAIL and the first offer clicked
// kHailSettle apart, all three in one place on the panel
// (docs/engines/sfc/games/sfc2/systems/hosting.md). Held at speed beside
// the relay's moon, a battleship ran into it; a step of speed a
// kSpeedSettle, slowed from 80 out, it came to the moon at 13, and from
// 130 it was down to kHailSpeed by 44.
constexpr float kHailSlow = 130.0f;
constexpr float kHailReach = 50.0f;
constexpr float kHailSpeed = 3.0f;
constexpr float kHailInside = 1.0f;
constexpr uint64_t kHailSettle = 60;
constexpr int kCommsX = 183;
constexpr int kCommsY = 114;
constexpr int kHailX = 85;
constexpr int kHailY = 212;
constexpr int kHailClicks = 3;

// A capture (Nor Iron Bars A Cage): the ship to capture targeted and
// followed, closed to kTractorReach as an escort closes (at its speed and
// kCatchUp more for each unit of range beyond: run in at full speed, a
// battleship rammed a freighter and destroyed it), and held there by the
// tractor beam (J, then its panel's ENGAGE), the helm still following it:
// put to maneuvering (HelmManeuver), the beam let go. Not boarded: the
// prison freighter was destroyed each time it was, and the mission lost.
constexpr int kEngageX = 57;
constexpr int kEngageY = 380;
constexpr float kTractorReach = 3.0f;
// Closed on as if to this, inside kTractorReach: run in on the reach
// itself, the speed asked for fell below a press's worth and Talon stayed
// at 3.1 from Tug of War's freighter for 100,000 frames.
constexpr float kTractorClose = 2.0f;
// A tow is turned by the tractor panel's ROTATE: held to the right or
// left, the ship and what it holds go round in circles that way (Nor Iron
// Bars A Cage, some 150 across, a quarter turn in about 1,000 frames), its
// middle stops them. Begun kTowSettle after the beam holds, it turns them
// toward the map's nearest side, or the object to deliver to if one is
// named, until within kTowOnCourse of it.
constexpr int kRotateLeftX = 132;
constexpr int kRotateStopX = 165;
constexpr int kRotateRightX = 181;
constexpr int kRotateY = 447;
// The Mirak's panel, from a screenshot of it in Tug of War: ENGAGE under
// the banner, where the Federation's place hits the banner, and ROTATE a
// dial whose sides and middle stand for the Federation's three.
constexpr int kMirakEngageX = 68;
constexpr int kMirakEngageY = 392;
constexpr int kMirakRotateLeftX = 148;
constexpr int kMirakRotateStopX = 163;
constexpr int kMirakRotateRightX = 178;
constexpr int kMirakRotateY = 432;
constexpr uint64_t kTowSettle = 300;
constexpr float kTowOnCourse = 15.0f;
constexpr uint64_t kTurnSettle = 60;

// It fires photons with the target within kFireArc degrees of the bow
// (the frigate's tubes bear forward) and their reach, once a tube is
// armed; phasers whenever they're at least kVolley charged
// and it's within their reach, wherever it bears: the game fires only the
// mounts whose arcs hold it. Firing phasers at every
// chance left a damaged frigate's at a quarter, its shots soaked by a
// raider that repaired as fast. Breaking off when hurt lost fights:
// raiders are faster.
constexpr float kFireArc = 90.0f;
constexpr float kVolley = 0.75f;
// Phasers whose charge hasn't risen in kChargeStalled frames fire at
// kLeastVolley: Iron Cage's battleship's stopped at two thirds, short of
// power, and it waited.
constexpr float kLeastVolley = 0.4f;
constexpr uint64_t kChargeStalled = 120;
// Phasers fired eagerly need this much: a hit of any size counts.
constexpr float kEagerVolley = 0.05f;
// Z fires every armed weapon, so armed hellbores hold it until the
// target is within kHellboreClose: a hit does 13 to 20 there, 4 to 10
// from 9 to 41 (0x7c554c).
constexpr float kHellboreClose = 9.0f;
// Overloaded disruptors, once armed, hold Z until the target is within
// kDisruptorClose: an overloaded shot is fired only within 90, a tenth of
// it range 9 (0x4c8048). A shot not overloaded goes from 41, and isn't
// held: closing to 9 on Massacre's Lyrans, Talon wore them to 0.95 and
// was lost.
constexpr float kDisruptorClose = 9.0f;
// While a hellbore or a disruptor is short of its charge the ship goes no
// faster than kArmingSpeed of its most. At full speed a Dragoon's
// hellbores rose to 2.5 of the 6 a shot takes, then drained, and it lost
// to a Mirak cruiser; capped at a quarter it won, its hellbores fired from
// range 5 in. Capped at a third and at a half it lost. A Mirak
// battleship's disruptors drained the same way once it reached full
// speed, and held their 2 with the ship left at its launch speed.
constexpr float kArmingSpeed = 0.25f;
// How long after the ship it fired on dies the orbit fires on the body:
// Orion Moon's base is open for half a script time unit after a ship it
// launched dies (0x10001b67, the timer 0xfa0); a unit was some 800 to 1,000
// frames in All Doors Must Open.
constexpr uint64_t kWindow = 450;
// Presses the game is given time to answer before the same again: a shot,
// a change of target, a turn the follow begins, a step of speed.
constexpr uint64_t kFireSettle = 30;
constexpr uint64_t kSelectSettle = 4;
constexpr uint64_t kFollowSettle = 60;
constexpr uint64_t kSpeedSettle = 30;
// R raises red alert, and pressed again leaves it raised (only the alert
// lights lower it), so pressing again is safe: phasers still uncharged
// kAlertCheck after the press, or under kLeastVolley and not risen from
// their lowest since the last look, every kAlertEvery, mean it isn't up.
// Iron Cage with a fleet saw its full phasers drain after the press, for
// a reason not known.
constexpr uint64_t kAlertCheck = 150;
constexpr uint64_t kAlertEvery = 600;
// Follow is pressed again once the target is this far off the bow.
constexpr float kOffCourse = 20.0f;
// With the target nearer than kCloseIn and more than kTurnArc degrees off
// the bow, it slows to kTurnSpeed of its most: slower ships turn tighter,
// and at full speed raiders sat on its beam. They turn more slowly too (a
// battleship 8 degrees in 100 frames at speed 3 to 5, 14 at 9 to 12), but
// faster turns at close range drained its weapons and did less harm.
constexpr float kCloseIn = 15.0f;
constexpr float kTurnArc = 60.0f;
constexpr float kTurnSpeed = 0.5f;
// A nearer enemy is taken when it's this much nearer than the one held.
constexpr float kNearer = 0.7f;
// Fighters are kFighter or less across (3, a destroyer 3.9, a cruiser 15).
constexpr float kFighter = 3.5f;
// standOff turns back in once the range is this much beyond its nearest.
constexpr float kStandMargin = 2.0f;

// What the ship's weapons reach: the photons', the phasers', and whether
// it has weapons whose reach isn't known (then any range will do).
struct Reach {
    float photons = 0;
    float phasers = 0;
    bool unknown = false;
};

Reach reach(const Battle::Object &ship) {
    Reach r;
    for (const Battle::Object::Mount &m : ship.mounts) {
        const int w = m.weapon;
        const float range = Battle::weaponRange(w);
        if (range == 0)
            r.unknown = true;
        else if (w == 0)
            r.photons = std::max(r.photons, range);
        else
            r.phasers = std::max(r.phasers, range);
    }
    if (ship.mounts.empty())
        r.unknown = true;
    return r;
}

// Of the facing the target is on and the one it is nearer, the weaker
// against its most: the one a hit would break first.
int weakerFacing(const Battle::Object &ship, float bearing) {
    const float sector = (bearing + 360.0f) / 60.0f;
    const int facing = static_cast<int>(std::floor(sector + 0.5f)) % 6;
    const int next = (sector + 0.5f - std::floor(sector + 0.5f)) >= 0.5f ? (facing + 1) % 6 : (facing + 5) % 6;
    auto strength = [&](int i) {
        return ship.shieldMax[i] > 0 ? float(ship.shield[i]) / float(ship.shieldMax[i]) : 1.0f;
    };
    return strength(next) < strength(facing) ? next : facing;
}

// An escort keeps kStation from the ship escorted, its speed that ship's
// and kCatchUp more for each unit of range beyond. Promises to Keep's
// freighter screens what's within range 15 of it from the mines.
constexpr float kStation = 4.0f;
// Once it or the ship escorted has been hurt, it fires on enemies within
// kDefend of that ship from where it is, keeping by it: chased, Promises
// to Keep's police ships drew it out of the freighter's screen, and fired
// on before they had attacked, they turned on it.
constexpr float kDefend = 12.0f;
constexpr float kCatchUp = 2.0f;
constexpr uint64_t kAimSettle = 8;
constexpr uint64_t kAllySettle = 40;
// A delivery is run when the escort is on the inside of the ship escorted,
// kInside nearer the destination than it, and that ship is within
// kNearDestination of it (Promises to Keep's freighter circles the colony
// about 33 out, outside the colony's mines: run in from outside that
// circle, a battleship was lost to them in a minute); the cargo is beamed
// within kBeamReach (13.6 in orbit), ENERGIZE pressed kEnergizePresses
// times, kEnergizeEvery frames apart.
constexpr float kInside = 3.0f;
constexpr float kNearDestination = 40.0f;
constexpr float kBeamReach = 13.0f;
constexpr int kEnergizePresses = 4;
constexpr uint64_t kEnergizeEvery = 20;

// A boarding: the ship closed to kBoardReach as an escort closes, and
// marines sent across from the security officer's panel (the officers'
// strip at kSecurity), CAPTURE then ALL MARINES, kBoardSettle apart; again
// kBoardRetry later if the ship is still the enemy's. Given in one frame,
// the two later clicks fell on the panel still shown, the helm's, and the
// security panel opened in HIT & RUN: Interceptor's courier, marines sent
// so, lost half its health and was not taken. A Thief In The Night's crewless
// freighters were taken so, at red alert, by the transporters' count of
// marines; the transporters' own BEAM OUT and ENERGIZE beamed none.
constexpr float kBoardReach = 4.0f;
constexpr uint64_t kBoardRetry = 600;
constexpr uint64_t kBoardSettle = 20;
constexpr uint64_t kMarinesGone = 200;
constexpr int kSecurityX = 183;
constexpr int kSecurityY = 75;
constexpr int kCaptureX = 45;
constexpr int kCaptureY = 43;
constexpr int kAllMarinesX = 88;
constexpr int kAllMarinesY = 217;
// Told to unshield it, the ship fires from the range given, kStandOff
// either way: a volley at range 4 halved Cuckoo's Egg's freighter (FSPh).
constexpr float kStandOff = 2.0f;
constexpr float kBoardInside = 2.0f;

Action click(int x, int y) {
    return Action{0, x, y};
}

Action point(int x, int y) {
    return Action{0, x, y, false};
}

// The ESG panel's OFFLINE switch, and its RADIUS buttons 0 to 3; a radius
// button puts an ESG that is offline online first (0x486702).
constexpr int kEsgOfflineX = 122;
constexpr int kEsgOfflineY = 381;
constexpr int kEsgRadiusX[4] = {93, 118, 145, 170};
constexpr int kEsgRadiusY = 455;
// Red alert puts weapons online, so the ESG is left alone till it has
// been pressed: taken offline before it, the ESG was online again after.
constexpr uint64_t kEsgSettle = 300;
constexpr uint64_t kEsgClickSettle = 60;
// Frames to wait for the panel to come up after its mount is clicked, and
// for a switch to take its click before 1 changes the view: clicked only
// 3 frames after the mount, and with 1 the frame after, OFFLINE did nothing.
constexpr int kEsgPanelWait = 30;
// The sphere seems to hurt a ship as it crosses the edge, not one inside
// it as it forms: from radius 1, six fired at a ship 0.8 to 2.5 away took
// 256 off a shield as they collapsed, three fired at 0.2 to 0.5 ran their
// 1,500 frames out and hurt nothing. So it's fired at one in this band;
// two fired at 1.5 and 1.8 still missed, as the ship kept its distance.
constexpr float kEsgInside = 0.75f;
constexpr float kEsgOutside = 1.5f;
// The Mirak's drifting drones come out some 4 away and strike 150 frames
// later, sooner than a panel's clicks follow one into the band; so a drone
// or an enemy ship within this much beyond the edge already brings the
// sphere online, ready to fire.
constexpr float kEsgWatch = 12.0f;

const Battle::Object *named(const std::vector<Battle::Object> &ships, const std::string &name) {
    for (const Battle::Object &s : ships)
        if (s.called(name))
            return &s;
    return nullptr;
}

// Whether a ship named to attack is still to fight. A body bigger than
// kObstacle stays one at 0 health: Orion Moon's base, worn to 0, wasn't
// destroyed, and its script says it is open only while it launches a ship.
bool standing(const Battle::Object &o) {
    return o.health > 0 || o.radius > kObstacle;
}

// Whether a body bigger than kObstacle lies across the way to the target,
// kClearance beyond its radius: chasing a ship on the far side of Orion
// Moon's base, the helm's follow flew a battleship into it.
bool across(const Battle::Object &from, const Battle::Object &to, const std::vector<Battle::Object> &obstacles) {
    const float tx = to.x - from.x;
    const float ty = to.y - from.y;
    const float length = std::hypot(tx, ty);
    if (length <= 0)
        return false;
    for (const Battle::Object &body : obstacles) {
        if (body.radius <= kObstacle || body.id == to.id)
            continue;
        const float bx = body.x - from.x;
        const float by = body.y - from.y;
        const float along = (bx * tx + by * ty) / length;
        if (along > 0 && along < length && std::fabs(bx * ty - by * tx) / length < kClearance + body.radius)
            return true;
    }
    return false;
}

float bearingOf(const Battle::Object &from, const Battle::Object &to) {
    // In degrees from the bow, positive to the right: the heading turned
    // a quarter clockwise is the right.
    const float dx = to.x - from.x;
    const float dy = to.y - from.y;
    const float ahead = dx * from.headingX + dy * from.headingY;
    const float right = dx * from.headingY - dy * from.headingX;
    return std::atan2(right, ahead) * 57.29578f;
}

} // namespace

void Pilot::fire(uint64_t frame, const Battle::Object &player, const Battle::Object &target, std::vector<Action> &out,
                 bool eager) {
    const float range = Battle::range(player, target);
    const float bearing = bearingOf(player, target);
    if (const int shield = weakerFacing(player, bearing); shield != _shield) {
        _shield = shield;
        out.push_back(press(kReinforce[shield]));
    }
    const Reach r = reach(player);
    const float charge = player.phaserCapacity > 0 ? player.phaserCharge / player.phaserCapacity : 1.0f;
    const bool photons = std::fabs(bearing) <= kFireArc && (r.unknown || range <= r.photons) && player.photonsArmed > 0;
    if (player.phaserCharge > _peakCharge) {
        _peakCharge = player.phaserCharge;
        _peakSince = frame;
    }
    const bool full = (eager && charge >= kEagerVolley) || charge >= kVolley ||
                      (charge >= kLeastVolley && frame >= _peakSince + kChargeStalled);
    const bool phasers = (r.unknown || range <= r.phasers) && full;
    const bool hellbores = player.hellboresArmed > 0;
    if (hellbores && range > kHellboreClose)
        return;
    // A body is orbited from beyond kDisruptorClose, so nothing would fire.
    const bool disruptors = player.disruptorsArmed > 0;
    if (player.disruptorsOverloaded > 0 && range > kDisruptorClose && target.radius <= kObstacle)
        return;
    // Drones fired from beyond it flew past Massacre's Lyrans and off the map.
    if (_standFar > 0 && range > _standFar)
        return;
    if (frame >= _nextFire && (photons || phasers || hellbores || disruptors)) {
        _nextFire = frame + kFireSettle;
        out.push_back(press(kFire));
        if (phasers)
            _peakCharge = 0;
    }
}

bool Pilot::aim(uint64_t frame, const Battle::Object &player, const Battle::Object &object, std::vector<Action> &out,
                bool ally) {
    // The order T goes through what's near isn't fixed: pressed until it's there.
    if (player.target == object.id)
        return false;
    // A press still on its way would pass the object once the one before
    // reached it: U, at Claw's Edge, took longer than kAimSettle to show.
    if (frame >= _nextSelect && (!ally || _queue.empty())) {
        _nextSelect = frame + (ally ? kAllySettle : kAimSettle);
        out.push_back(press(ally ? kNextAlly : kNextTarget));
    }
    return true;
}

float Pilot::most(uint64_t frame, const Battle::Object &player) const {
    return _speedCap > 0 && frame >= _speedCapFrom ? std::min(_speedCap, player.maxSpeed) : player.maxSpeed;
}

void Pilot::steer(uint64_t frame, const Battle::Object &player, const Battle::Object &object, float wanted,
                  std::vector<Action> &out) {
    const float bearing = bearingOf(player, object);
    if ((object.id != _followed || std::fabs(bearing) > kOffCourse) && frame >= _nextFollow) {
        _followed = object.id;
        _nextFollow = frame + kFollowSettle;
        out.push_back(press(kFollow));
    }
    wanted = std::clamp(wanted, 0.0f, most(frame, player));
    if (std::fabs(player.speed - wanted) > 0.5f && frame >= _nextSpeed) {
        _nextSpeed = frame + kSpeedSettle;
        out.push_back(press(player.speed < wanted ? kFaster : kSlower));
    }
}

std::vector<Pilot::Action> Pilot::escorting(uint64_t frame, const Battle::Object &player,
                                            const std::vector<Battle::Object> &ships) {
    std::vector<Action> out;
    const Battle::Object *escorted = named(ships, _escort);
    if (!escorted)
        return out;
    const Battle::Object *to = _deliver.empty() ? nullptr : named(ships, _deliver);
    const float apart = Battle::range(player, *escorted);
    const Battle::Object *foe = nullptr;
    if (to && _delivery == Delivery::kWaiting && Battle::range(*escorted, *to) < kNearDestination &&
        Battle::range(player, *to) < Battle::range(*escorted, *to) - kInside)
        _delivery = Delivery::kRunning;
    if (to && _delivery == Delivery::kRunning) {
        if (aim(frame, player, *to, out))
            return out;
        steer(frame, player, *to, player.maxSpeed, out);
        if (Battle::range(player, *to) <= kBeamReach) {
            out.push_back(press(kTransporters));
            out.push_back(click(kBeamOutX, kBeamOutY));
            _nextEnergize = frame + kEnergizeEvery;
            _delivery = Delivery::kReturning;
        }
    } else {
        if (_delivery == Delivery::kReturning && apart <= kStation)
            _delivery = Delivery::kDone;
        if (_delivery == Delivery::kReturning && _energized < kEnergizePresses && frame >= _nextEnergize) {
            ++_energized;
            _nextEnergize = frame + kEnergizeEvery;
            out.push_back(click(kEnergizeX, kEnergizeY));
        }
        const float wanted =
            _delivery == Delivery::kReturning ? player.maxSpeed : escorted->speed + kCatchUp * (apart - kStation);
        for (const Battle::Object &s : ships)
            if (s.hostile() && Battle::range(s, *escorted) < kDefend &&
                (!foe || Battle::range(player, s) < Battle::range(player, *foe)))
                foe = &s;
        _attacked = _attacked || player.health < 1.0f || escorted->health < 1.0f;
        if (foe && _attacked && _delivery != Delivery::kReturning) {
            // The helm holds on the ship escorted while the target is the enemy.
            if (player.target != foe->id && frame >= _nextSelect) {
                _nextSelect = frame + kAimSettle;
                out.push_back(press(kNearestEnemy));
            }
            if (std::fabs(player.speed - wanted) > 0.5f && frame >= _nextSpeed) {
                _nextSpeed = frame + kSpeedSettle;
                out.push_back(press(player.speed < wanted ? kFaster : kSlower));
            }
            if (player.target == foe->id)
                fire(frame, player, *foe, out);
        } else {
            if (aim(frame, player, *escorted, out))
                return out;
            steer(frame, player, *escorted, wanted, out);
        }
    }
    char line[300];
    std::snprintf(line, sizeof line,
                  "pilot: health %.2f shields %d %d %d %d %d %d, escorting %d at range %.1f, speed %.1f of its %.1f; "
                  "%s at %.1f, %s; foe %d, target %d, phasers %.1f/%.1f",
                  double(player.health), player.shield[0] / 128, player.shield[1] / 128, player.shield[2] / 128,
                  player.shield[3] / 128, player.shield[4] / 128, player.shield[5] / 128, escorted->id, double(apart),
                  double(player.speed), double(escorted->speed), _deliver.c_str(),
                  to ? double(Battle::range(player, *to)) : 0.0,
                  _delivery == Delivery::kWaiting     ? "waiting"
                  : _delivery == Delivery::kRunning   ? "running in"
                  : _delivery == Delivery::kReturning ? "going back"
                                                      : "delivered",
                  foe ? foe->id : -1, player.target, double(player.phaserCharge), double(player.phaserCapacity));
    if (_lastNote != line)
        _note = _lastNote = line;
    return out;
}

std::set<int> Pilot::hostiles(const std::vector<Battle::Object> &ships, int player) {
    // As the game reckons the sides (Battle::Object::relation): neutrals,
    // as a peace conference's delegates, are left alone.
    std::set<int> foes;
    for (const Battle::Object &s : ships)
        if (s.id != player && s.hostile())
            foes.insert(s.id);
    return foes;
}

std::optional<Pilot::Action> Pilot::step(uint64_t frame) {
    // One input a frame: the game reads them as Windows' messages and
    // drops presses that come together (six presses of S in one frame
    // left the speed at 1).
    for (const Action &a : decide(frame))
        _queue.push_back(a);
    if (_queue.empty())
        return std::nullopt;
    const Action a = _queue.front();
    _queue.pop_front();
    return a;
}

float Pilot::clearCourse(const Battle::Object &player, const std::vector<Battle::Object> &asteroids, float bearing) {
    const auto clear = [&](float course) {
        const float a = course / 57.29578f;
        // The heading turned by the course; the right is the heading turned a quarter clockwise.
        const float dx = player.headingX * std::cos(a) + player.headingY * std::sin(a);
        const float dy = player.headingY * std::cos(a) - player.headingX * std::sin(a);
        for (const Battle::Object &rock : asteroids) {
            const float rx = rock.x - player.x;
            const float ry = rock.y - player.y;
            // Only what lies ahead along the way blocks it: a rock beside or behind is being left.
            const float along = rx * dx + ry * dy;
            if (along <= 0 || along > kLookAhead + kClearance + rock.radius)
                continue;
            if (std::fabs(rx * dy - ry * dx) < kClearance + rock.radius)
                return false;
        }
        return true;
    };
    for (int step = 0; step * kCourseStep <= 180.0f; ++step)
        for (const float side : {1.0f, -1.0f}) {
            float course = bearing + side * float(step) * kCourseStep;
            course = std::remainder(course, 360.0f);
            if (clear(course))
                return course;
        }
    return bearing;
}

void Pilot::head(uint64_t frame, const Battle::Object &player, float bearing, std::vector<Action> &out) {
    if (std::fabs(bearing) < kOnCourse) {
        _mapFrom = 0;
        return;
    }
    if (frame < _nextHelm)
        return;
    if (_mapFrom == 0) {
        _mapFrom = frame + kMapSettle;
        out.push_back(press(kMap));
        return;
    }
    if (frame < _mapFrom)
        return;
    _mapFrom = 0;
    _nextHelm = frame + kHelmSettle;
    // The heading turned by the bearing, clockwise as the bearing is.
    const float a = bearing / 57.29578f;
    const float dx = player.headingX * std::cos(a) + player.headingY * std::sin(a);
    const float dy = player.headingY * std::cos(a) - player.headingX * std::sin(a);
    const float length = std::hypot(dx, dy);
    if (length <= 0)
        return;
    out.push_back(
        click(kMapX + int(std::lround(kMapReach * dx / length)), kMapY - int(std::lround(kMapReach * dy / length))));
}

float Pilot::travel(uint64_t frame, const Battle::Object &player, const std::vector<Battle::Object> &asteroids,
                    float bearing, std::vector<Action> &out, float wanted) {
    wanted = wanted < 0 ? most(frame, player) : std::min(wanted, most(frame, player));
    const float course = clearCourse(player, asteroids, bearing);
    // A target held is let go first, so no follow of it is left to turn the ship off the course.
    if (player.target >= 0) {
        if (frame >= _nextSelect) {
            _nextSelect = frame + kSelectSettle;
            out.push_back(press(kDeselect));
        }
        return course;
    }
    head(frame, player, course, out);
    if (std::fabs(player.speed - wanted) > 0.5f && frame >= _nextSpeed) {
        _nextSpeed = frame + kSpeedSettle;
        out.push_back(press(player.speed < wanted ? kFaster : kSlower));
    }
    return course;
}

bool Pilot::passing(uint64_t frame, const Battle::Object &player, const std::vector<Battle::Object> &asteroids,
                    std::vector<Action> &out) {
    if (!_via)
        return false;
    Battle::Object place;
    place.x = _via->first;
    place.y = _via->second;
    const float range = Battle::range(player, place);
    if (range < kArrived) {
        _via.reset();
        return false;
    }
    const float bearing = bearingOf(player, place);
    travel(frame, player, asteroids, bearing, out);
    char line[200];
    std::snprintf(line, sizeof line, "pilot: health %.2f, passing %.0f %.0f at range %.1f bearing %.0f, speed %.1f",
                  double(player.health), double(place.x), double(place.y), double(range), double(bearing),
                  double(player.speed));
    if (_lastNote != line)
        _note = _lastNote = line;
    return true;
}

std::vector<Pilot::Action> Pilot::approaching(uint64_t frame, const Battle::Object &player,
                                              const std::vector<Battle::Object> &ships,
                                              const std::vector<Battle::Object> &asteroids) {
    std::vector<Action> out;
    const Battle::Object *to = named(ships, _approach);
    if (!to || passing(frame, player, asteroids, out))
        return out;
    const float range = Battle::range(player, *to);
    if (range < kArrived) {
        _arrived = true;
        _nextSelect = frame + kSelectSettle;
        if (!_capture.empty())
            return out;
        return {press(kNearestEnemy)};
    }
    const float bearing = bearingOf(player, *to);
    const float course = travel(frame, player, asteroids, bearing, out);
    char line[200];
    std::snprintf(line, sizeof line,
                  "pilot: health %.2f, approaching %d at range %.1f bearing %.0f, steering %.0f, speed %.1f",
                  double(player.health), to->id, double(range), double(bearing), double(course), double(player.speed));
    if (_lastNote != line)
        _note = _lastNote = line;
    return out;
}

std::vector<Pilot::Action> Pilot::capturing(uint64_t frame, const Battle::Object &player,
                                            const std::vector<Battle::Object> &ships,
                                            const std::vector<Battle::Object> &edges) {
    std::vector<Action> out;
    const Battle::Object *prize = named(ships, _capture);
    if (!prize)
        return out;
    // It doesn't stop to fight the prize's guards: Iron Cage's two cruisers
    // wore a battleship down each time it did, and are slower than its tow.
    if (aim(frame, player, *prize, out))
        return out;
    const float range = Battle::range(player, *prize);
    // Towed at its most: at the freighter's own speed it hardly moved, at
    // 19 to 28 a battleship towed it 800 toward the map's side.
    steer(frame, player, *prize, _tractored ? player.maxSpeed : prize->speed + kCatchUp * (range - kTractorClose), out);
    if (range <= kTractorReach && !_tractored) {
        _tractored = true;
        _towFrom = frame + kTowSettle;
        out.push_back(press(kTractor));
        out.push_back(_mirak ? click(kMirakEngageX, kMirakEngageY) : click(kEngageX, kEngageY));
    }
    if (_tractored && frame >= _towFrom) {
        // Insurrection's transport, towed to its station past the rebels
        // that wore it down on its own course.
        if (const Battle::Object *to = _deliver.empty() ? nullptr : named(ships, _deliver))
            tow(frame, player, to->x - prize->x, to->y - prize->y, out);
        else if (const auto way = nearestSide(*prize, edges))
            tow(frame, player, way->first, way->second, out);
    }
    if (_tractored && _towFire) {
        fire(frame, player, *prize, out);
        if (player.heavyArmed > 0 && frame >= _nextFire) {
            _nextFire = frame + kFireSettle;
            out.push_back(press(kFire));
        }
    }
    char line[200];
    std::snprintf(line, sizeof line,
                  "pilot: health %.2f, capturing %d (health %.2f) at range %.1f, %s, at %.0f %.0f, turning %d",
                  double(player.health), prize->id, double(prize->health), double(range),
                  _tractored ? "tractored" : "closing", double(player.x), double(player.y), _turning);
    if (_lastNote != line)
        _note = _lastNote = line;
    return out;
}

std::vector<Pilot::Action> Pilot::hailing(uint64_t frame, const Battle::Object &player,
                                          const std::vector<Battle::Object> &ships,
                                          const std::vector<Battle::Object> &asteroids) {
    std::vector<Action> out;
    const Battle::Object *to = named(ships, _hail.front().object);
    if (!to) {
        _hailed = kHailClicks;
        return out;
    }
    if (passing(frame, player, asteroids, out))
        return out;
    const float range = Battle::range(player, *to);
    const float reach = _hail.front().reach > 0 ? _hail.front().reach : _hailReach > 0 ? _hailReach : kHailReach;
    // Slowed as far out from a nearer reach as from kHailReach: the braking seen to keep off the moon.
    const float slow = reach + (_hailSlow > 0 ? _hailSlow : kHailSlow - kHailReach);
    if (range > reach && _hailed == 0) {
        // Not the clear way: that leads round the body being flown to.
        const float bearing = bearingOf(player, *to);
        // Followed too while the helm follows what was hailed before: the
        // clicks don't steer then, and Temple In The Sky's ship circled
        // Sevrin's transport instead of making for the pulsar.
        // And anything smaller than a body: the clicks are reckoned from the
        // view, which a target held before leaves turned, and from Dilithium
        // Dance's first cargo the ship circled the second.
        const bool small = to->radius < kObstacle;
        if (to->speed > kHailSpeed || small || (_followed >= 0 && _followed != to->id)) {
            // Followed by the helm, as an escort is: The Firm Hand Of
            // Diplomacy's transport, run in on at kHailSpeed by the view's
            // clicks, left the map first, and the clicks didn't turn a ship
            // the helm held in orbit round the planet it had fought over.
            // Closed on as if to inside the reach when it's still, as for a
            // tow: on the reach itself the speed asked for dies away short.
            const float aimAt = to->speed > kHailSpeed ? reach : reach - kHailInside;
            if (!aim(frame, player, *to, out, to->friendly()))
                steer(frame, player, *to, to->speed + kCatchUp * (range - aimAt), out);
        } else {
            travel(frame, player, {}, bearing, out, range > slow ? player.maxSpeed : kHailSpeed);
        }
    } else {
        if (player.speed > kHailSpeed + 0.5f && frame >= _nextSpeed) {
            _nextSpeed = frame + kSpeedSettle;
            out.push_back(press(kSlower));
        }
        if (!aim(frame, player, *to, out, to->friendly()) && frame >= _nextHail) {
            _nextHail = frame + kHailSettle;
            out.push_back(_hailed == 0 ? click(kCommsX, kCommsY) : click(kHailX, kHailY));
            ++_hailed;
        }
    }
    char line[200];
    std::snprintf(line, sizeof line,
                  "pilot: health %.2f, hailing %d (radius %.0f) at range %.1f bearing %.0f, speed %.1f, target %d, %d "
                  "clicked",
                  double(player.health), to->id, double(to->radius), double(range), double(bearingOf(player, *to)),
                  double(player.speed), player.target, _hailed);
    if (_lastNote != line)
        _note = _lastNote = line;
    return out;
}

std::vector<Pilot::Action> Pilot::boarding(uint64_t frame, const Battle::Object &player,
                                           const std::vector<Battle::Object> &ships,
                                           const std::vector<Battle::Object> &asteroids) {
    std::vector<Action> out;
    const Battle::Object *prize = named(ships, _board.front());
    if (!prize || prize->friendly()) {
        // Taken, or gone (a freighter taken leaves the system): the next.
        _note = "pilot: boarded " + _board.front();
        _board.pop_front();
        if (_board.empty()) {
            _attack.insert(_attack.end(), _attackAfter.begin(), _attackAfter.end());
            _attackAfter.clear();
        }
        _beamAgain = 0;
        _shieldDown = false;
        _boardClicks = 0;
        _boardSeen = false;
        return out;
    }
    // Round by the place to pass before anything's targeted: the clicks
    // that steer turn the ship as described only with no target.
    if (passing(frame, player, asteroids, out) || aim(frame, player, *prize, out))
        return out;
    // While marines sent are at work, held off from the enemy as in a fight.
    // A prize goes to the ship whose marines boarded first: kept beside
    // Massacre's station, Talon sent a second party and the station fell to
    // it after it was lost, staying Lyran; held off, Talon sent one, and
    // Blood Urn's took it. Not till kMarinesGone after ALL MARINES: they
    // went some 100 frames after it, and a target changed sooner sent none.
    if (_standFar > 0 && frame < _beamAgain && _boardClicks == 0 && frame >= _nextBoardClick + kMarinesGone)
        if (std::optional<std::vector<Action>> held =
                holdingOff(frame, player, ships, asteroids, hostiles(ships, player.id)))
            return *held;
    const float range = Battle::range(player, *prize);
    // Its facing toward the player, as the player's toward a target.
    const int facing = static_cast<int>(std::floor((bearingOf(*prize, player) + 360.0f) / 60.0f + 0.5f)) % 6;
    // Once seen down it's closed on without firing again till marines go:
    // the facing came back 3 boxes within some 500 frames, and turning back
    // to fire each time kept Cuckoo's Egg's freighter out of reach.
    if (_unshieldFrom > 0 && prize->shield[facing] == 0)
        _shieldDown = true;
    const bool unshielding = _unshieldFrom > 0 && !_shieldDown;
    // Seen down, it's closed on as if to 2, as closing on 4 itself slowed to
    // the freighter's speed short of it: Cuckoo's Egg's, its facing down
    // 1,150 frames, was still at 5.2.
    const float station = unshielding ? _unshieldFrom : _shieldDown ? kBoardInside : kBoardReach;
    steer(frame, player, *prize, prize->speed + kCatchUp * (range - station), out);
    if (_boardClicks > 0) {
        if (frame >= _nextBoardClick) {
            out.push_back(_boardClicks == 1 ? click(kCaptureX, kCaptureY) : click(kAllMarinesX, kAllMarinesY));
            _boardClicks = _boardClicks == 1 ? 2 : 0;
            _nextBoardClick = frame + kBoardSettle;
        }
    } else if (unshielding) {
        // Not from closer, nor while marines sent are at work: they take
        // only a ship that lives.
        if (std::fabs(range - station) <= kStandOff && frame >= _beamAgain)
            fire(frame, player, *prize, out);
    } else if (range <= kBoardReach && frame >= _beamAgain) {
        _beamAgain = frame + kBoardRetry;
        _shieldDown = false;
        out.push_back(click(kSecurityX, kSecurityY));
        _boardClicks = 1;
        _nextBoardClick = frame + kBoardSettle;
    }
    char line[200];
    std::snprintf(line, sizeof line,
                  "pilot: health %.2f, boarding %d \"%s\" (relation %d, health %.2f, shield toward it %d) at range "
                  "%.1f, speed %.1f, marines sent %s",
                  double(player.health), prize->id, prize->name.c_str(), prize->relation, double(prize->health),
                  prize->shield[facing] / 128, double(range), double(player.speed), _beamAgain ? "yes" : "no");
    if (_lastNote != line)
        _note = _lastNote = line;
    return out;
}

std::vector<Pilot::Action> Pilot::bombarding(uint64_t frame, const Battle::Object &player,
                                             const Battle::Object &target) {
    std::vector<Action> out;
    if (aim(frame, player, target, out))
        return out;
    const float range = Battle::range(player, target);
    steer(frame, player, target, target.speed + kCatchUp * (range - _bombardFrom), out);
    if (std::fabs(range - _bombardFrom) <= kStandOff)
        fire(frame, player, target, out);
    char line[200];
    std::snprintf(line, sizeof line, "pilot: health %.2f, bombarding %d \"%s\" (health %.2f) at range %.1f",
                  double(player.health), target.id, target.name.c_str(), double(target.health), double(range));
    if (_lastNote != line)
        _note = _lastNote = line;
    return out;
}

std::optional<std::pair<float, float>> Pilot::nearestSide(const Battle::Object &prize,
                                                          const std::vector<Battle::Object> &edges) {
    if (edges.size() < 2)
        return std::nullopt;
    float west = edges[0].x;
    float east = edges[0].x;
    float south = edges[0].y;
    float north = edges[0].y;
    for (const Battle::Object &e : edges) {
        west = std::min(west, e.x);
        east = std::max(east, e.x);
        south = std::min(south, e.y);
        north = std::max(north, e.y);
    }
    const std::pair<float, std::pair<float, float>> sides[] = {{east - prize.x, {1.0f, 0.0f}},
                                                               {prize.x - west, {-1.0f, 0.0f}},
                                                               {north - prize.y, {0.0f, 1.0f}},
                                                               {prize.y - south, {0.0f, -1.0f}}};
    return std::min_element(std::begin(sides), std::end(sides),
                            [](const auto &a, const auto &b) { return a.first < b.first; })
        ->second;
}

void Pilot::tow(uint64_t frame, const Battle::Object &player, float dx, float dy, std::vector<Action> &out) {
    // Its bearing from the bow, positive to the right, as bearingOf has it.
    const float ahead = dx * player.headingX + dy * player.headingY;
    const float right = dx * player.headingY - dy * player.headingX;
    const float off = std::atan2(right, ahead) * 57.29578f;
    const int turning = off > kTowOnCourse ? 1 : off < -kTowOnCourse ? -1 : 0;
    if (turning == _turning || frame < _nextTurn)
        return;
    _turning = turning;
    _nextTurn = frame + kTurnSettle;
    if (_mirak)
        out.push_back(click(turning > 0   ? kMirakRotateRightX
                            : turning < 0 ? kMirakRotateLeftX
                                          : kMirakRotateStopX,
                            kMirakRotateY));
    else
        out.push_back(click(turning > 0 ? kRotateRightX : turning < 0 ? kRotateLeftX : kRotateStopX, kRotateY));
}

std::vector<Pilot::Action> Pilot::fight(uint64_t frame, const Battle::Object &player, const Battle::Object &target,
                                        size_t hostile) {
    std::vector<Action> out;
    const float range = Battle::range(player, target);
    const float bearing = bearingOf(player, target);

    // An orbit keeps the target off the bow, so only a new target presses it again.
    const bool body = target.radius > kObstacle;
    if ((target.id != _followed || (!body && std::fabs(bearing) > kOffCourse)) && frame >= _nextFollow) {
        _followed = target.id;
        _nextFollow = frame + kFollowSettle;
        out.push_back(press(body ? kOrbit : kFollow));
    }
    const bool arming = player.hellboresArmed < player.hellbores || player.disruptorsArmed < player.disruptors;
    const float fastest = arming ? std::min(kArmingSpeed * player.maxSpeed, most(frame, player)) : most(frame, player);
    const float wanted = range < kCloseIn && std::fabs(bearing) > kTurnArc ? kTurnSpeed * fastest : fastest;
    if (std::fabs(player.speed - wanted) > 0.5f && frame >= _nextSpeed) {
        _nextSpeed = frame + kSpeedSettle;
        out.push_back(press(player.speed < wanted ? kFaster : kSlower));
    }
    fire(frame, player, target, out);
    // The shields in boxes, forward first and round to the right; the
    // heading in degrees from the world's x axis.
    char line[320];
    std::snprintf(line, sizeof line,
                  "pilot: ship %d health %.2f speed %.0f heading %.0f phasers %.0f/%.0f shields %d %d %d %d %d %d, "
                  "target %d health %.2f speed %.0f at range %.0f bearing %.0f, %zu hostile",
                  player.id, double(player.health), double(player.speed),
                  double(std::round(std::atan2(player.headingY, player.headingX) * 5.729578f) * 10.0f),
                  double(player.phaserCharge), double(player.phaserCapacity), player.shield[0] / 128,
                  player.shield[1] / 128, player.shield[2] / 128, player.shield[3] / 128, player.shield[4] / 128,
                  player.shield[5] / 128, target.id, double(target.health), double(target.speed), double(range),
                  double(std::round(bearing / 10.0f) * 10.0f), hostile);
    std::string note = line;
    // An ESG (17) charges in the same fields, and Z fires it at any range.
    for (const Battle::Object::Mount &m : player.mounts)
        if (m.weapon == kEsg) {
            char esg[64];
            std::snprintf(esg, sizeof esg, ", ESG %.1f/%.1f radius %d%s", double(m.holds), double(m.needs), m.radius,
                          m.online ? "" : " offline");
            note += esg;
        }
    if (_lastNote != note)
        _note = _lastNote = note;
    return out;
}

std::vector<Pilot::Action> Pilot::orbiting(uint64_t frame, const Battle::Object &player, const Battle::Object &body,
                                           const std::vector<Battle::Object> &ships) {
    std::vector<Action> out;
    if (_orbited != body.id) {
        if (aim(frame, player, body, out))
            return out;
        _orbited = body.id;
        _followed = body.id;
        out.push_back(press(kOrbit));
        return out;
    }
    // The orbit holds whatever is targeted after it is pressed.
    const Battle::Object *target = nullptr;
    if (_foe >= 0) {
        const auto foe =
            std::find_if(ships.begin(), ships.end(), [&](const Battle::Object &s) { return s.id == _foe; });
        if (foe == ships.end() || foe->health <= 0) {
            _foe = -1;
            _window = frame + kWindow;
        }
    }
    const bool open = frame < _window;
    if (open)
        target = &body;
    for (const std::string &name : _attack)
        if (const Battle::Object *o = named(ships, name); !target && o && standing(*o)) {
            target = o;
            break;
        }
    const std::set<int> foes = hostiles(ships, player.id);
    for (const Battle::Object &s : ships)
        if (!target && foes.count(s.id) && s.id != body.id)
            target = &s;
    if (!target)
        target = &body;
    if (target->id != body.id)
        _foe = target->id;
    if (aim(frame, player, *target, out))
        return out;
    fire(frame, player, *target, out, open);
    char line[200];
    std::snprintf(line, sizeof line, "pilot: orbiting %d, health %.2f, firing on %d health %.2f at range %.0f", body.id,
                  double(player.health), target->id, double(target->health), double(Battle::range(player, *target)));
    if (_lastNote != line)
        _note = _lastNote = line;
    return out;
}

std::vector<Pilot::Action> Pilot::decide(uint64_t frame) {
    std::vector<Action> out;
    _note.clear();
    if (!_battle.running() || !_queue.empty())
        return out;
    const int playerId = _battle.playerId();
    std::vector<Battle::Object> ships;
    std::vector<Battle::Object> asteroids;
    std::vector<Battle::Object> edges;
    std::vector<Battle::Object> seekers;
    // Planets are the game's ships (Organia is), and lie in the way as asteroids do.
    for (const Battle::Object &o : _battle.objects())
        if (o.ship) {
            ships.push_back(o);
            if (o.radius > kObstacle)
                asteroids.push_back(o);
        } else if (o.asteroid)
            asteroids.push_back(o);
        else if (o.edge)
            edges.push_back(o);
        else if (o.seeker && o.hostile())
            seekers.push_back(o);
    const Battle::Object *player = nullptr;
    for (const Battle::Object &s : ships)
        if (s.id == playerId)
            player = &s;
    if (!player)
        return out;
    if (playerId != _playerId) {
        // A new ship to fly: the player's was lost and the game moved them.
        _playerId = playerId;
        _started = false;
        _shield = -1;
        _followed = -1;
        _orbited = -1;
        _esgFrom = 0;
        _grouped = false;
    }
    if (!_started) {
        _started = true;
        _nextSelect = frame + kSelectSettle;
        _alertCheck = frame + kAlertCheck;
        _alertCharge = player->phaserCharge;
        _alertFirst = true;
        // A boarding put off till the ships to attack are gone fights first,
        // and so does a hail given a frame: What's So Funny's Lyrans, left
        // unpicked for one, took the base.
        if (!_escort.empty() || !_approach.empty() || (!_board.empty() && _attack.empty()) ||
            (!_hail.empty() && _hail.front().from == 0))
            return {press(kRedAlert)};
        return {press(kRedAlert), press(kNearestEnemy)};
    }
    _alertCharge = std::min(_alertCharge, player->phaserCharge);
    if (frame >= _alertCheck) {
        const bool idle = player->phaserCharge <= _alertCharge && player->phaserCharge < player->phaserCapacity &&
                          (_alertFirst || player->phaserCharge < kLeastVolley * player->phaserCapacity);
        _alertCheck = frame + kAlertEvery;
        _alertCharge = player->phaserCharge;
        _alertFirst = false;
        if (idle)
            return {press(kRedAlert)};
    }
    if (!_escort.empty())
        return escorting(frame, *player, ships);
    if (!_bombard.empty())
        if (const Battle::Object *o = named(ships, _bombard); o && standing(*o))
            return bombarding(frame, *player, *o);
    // The ships to attack come first: J'Accuse's Organia can't be reached till its jammers are gone.
    const bool attacking = std::any_of(_attack.begin(), _attack.end(), [&](const std::string &name) {
        const Battle::Object *o = named(ships, name);
        return o && standing(*o);
    });
    if (_hail.size() > 1 && _hailed >= kHailClicks) {
        _hail.pop_front();
        _hailed = 0;
    }
    const std::set<int> foes = hostiles(ships, playerId);
    // Before the hail too: at Desecration the Lyran frigate fell to drones on its way to the last asteroid.
    if (!_esgAt.empty() && esg(frame, *player, ships, seekers, asteroids, foes, out))
        return out;
    if (!_hail.empty() && _hailed < kHailClicks && frame >= _hail.front().from)
        return hailing(frame, *player, ships, asteroids);
    // Boarded only once each is fought and gone, not before it comes:
    // Massacre's station once the transport it launches is stopped.
    bool fought = true;
    for (const std::string &name : _attack)
        if (const Battle::Object *o = named(ships, name); o && standing(*o)) {
            _attackSeen.insert(name);
            fought = false;
        } else if (!_attackSeen.count(name))
            fought = false;
    // Massacre's transport comes from its station some 7,000 frames in.
    if (!_board.empty() && !_boardSeen)
        _boardSeen = named(ships, _board.front()) != nullptr;
    if (!_board.empty() && fought && _boardSeen)
        return boarding(frame, *player, ships, asteroids);
    if (!_approach.empty() && !_arrived && !attacking)
        return approaching(frame, *player, ships, asteroids);
    if (!_capture.empty() && !attacking)
        return capturing(frame, *player, ships, edges);
    if (!_orbit.empty())
        if (const Battle::Object *body = named(ships, _orbit))
            return orbiting(frame, *player, *body, ships);

    // Each choice from what the ship sees: its target, how it bears, how
    // fast it goes, how strong its shields are and what its weapons reach.
    // The game's own "nearest enemy" picks the target: again when the one
    // held isn't hostile, or another has come much nearer.
    for (const std::string &name : _attack)
        if (const Battle::Object *o = named(ships, name); o && standing(*o)) {
            const float range = Battle::range(*player, *o);
            // Flown by the view only from beyond T's reach, or to round what's
            // in the way, as an approach is: the helm's follow would cross a
            // planet. Otherwise the follow, since at Massacre the clicks didn't
            // hold Talon's course and it circled the transport at 40 to 100.
            if (_via || range >= kPickReach || across(*player, *o, asteroids)) {
                if (passing(frame, *player, asteroids, out))
                    return out;
                const float bearing = bearingOf(*player, *o);
                const float course = travel(frame, *player, asteroids, bearing, out);
                char line[200];
                std::snprintf(line, sizeof line,
                              "pilot: health %.2f, going to attack %d at range %.1f bearing %.0f, steering %.0f, "
                              "speed %.0f, phasers %.0f/%.0f",
                              double(player->health), o->id, double(range), double(bearing), double(course),
                              double(player->speed), double(player->phaserCharge), double(player->phaserCapacity));
                if (_lastNote != line)
                    _note = _lastNote = line;
                return out;
            }
            if (aim(frame, *player, *o, out))
                return out;
            return fight(frame, *player, *o, foes.size());
        }
    if (_standFar > 0)
        if (std::optional<std::vector<Action>> held = holdingOff(frame, *player, ships, asteroids, foes))
            return *held;
    const bool held = foes.count(player->target) != 0;
    const Battle::Object *target = nullptr;
    const Battle::Object *nearest = nullptr;
    for (const Battle::Object &s : ships) {
        if (held && s.id == player->target)
            target = &s;
        if (foes.count(s.id) && (!nearest || Battle::range(*player, s) < Battle::range(*player, *nearest)))
            nearest = &s;
    }
    const bool nearer =
        target && nearest && Battle::range(*player, *nearest) < kNearer * Battle::range(*player, *target);
    if ((!held || nearer) && nearest && frame >= _nextSelect) {
        _nextSelect = frame + kSelectSettle;
        out.push_back(press(kNearestEnemy));
        return out;
    }
    if (!target)
        return out;

    return fight(frame, *player, *target, foes.size());
}

bool Pilot::esg(uint64_t frame, const Battle::Object &player, const std::vector<Battle::Object> &ships,
                const std::vector<Battle::Object> &seekers, const std::vector<Battle::Object> &asteroids,
                const std::set<int> &foes, std::vector<Action> &out) {
    if (!_esgFrom)
        _esgFrom = frame + kEsgSettle;
    if (frame < _esgFrom || frame < _nextEsg)
        return false;
    // The ESGs in mount order, each with the place its mount is clicked.
    std::vector<std::pair<const Battle::Object::Mount *, std::pair<int, int>>> esgs;
    for (const Battle::Object::Mount &m : player.mounts)
        if (m.weapon == kEsg && m.radius >= 0 && esgs.size() < _esgAt.size())
            esgs.emplace_back(&m, _esgAt[esgs.size()]);
    if (esgs.empty())
        return false;
    // Each ESG out of group 1, so the fight's Z doesn't spend it early: kept
    // online with an enemy near, it went off at range 9.9 with nothing in
    // its band.
    if (!_grouped) {
        _grouped = true;
        for (const auto &[mount, place] : esgs) {
            for (int i = 0; i < kEsgPanelWait; ++i)
                out.push_back(point(place.first, place.second));
            Action out1 = click(place.first, place.second);
            out1.shift = true;
            out.push_back(out1);
            for (int i = 0; i < kEsgPanelWait; ++i)
                out.push_back(point(place.first, place.second));
        }
        Action save = press('1');
        save.ctrl = true;
        out.push_back(save);
        return true;
    }
    const auto panel = [&](std::pair<int, int> mount, int x, int y) {
        _nextEsg = frame + kEsgClickSettle;
        out.push_back(click(mount.first, mount.second));
        for (int i = 0; i < kEsgPanelWait; ++i)
            out.push_back(point(x, y));
        out.push_back(click(x, y));
        for (int i = 0; i < kEsgPanelWait; ++i)
            out.push_back(point(x, y));
        out.push_back(press('1'));
    };
    for (const auto &[mount, place] : esgs) {
        // The enemy's drones count as its ships do: stopping them is what the sphere is for.
        const float radius = float(mount->radius);
        const auto edging = [&](const Battle::Object &o) {
            const float range = Battle::range(player, o);
            return range >= kEsgInside * radius && range <= radius + kEsgOutside;
        };
        const bool within = std::any_of(ships.begin(), ships.end(),
                                        [&](const Battle::Object &o) { return foes.count(o.id) && edging(o); }) ||
                            std::any_of(seekers.begin(), seekers.end(), edging);
        const auto near = [&](const Battle::Object &o) { return Battle::range(player, o) <= radius + kEsgWatch; };
        const bool coming = std::any_of(seekers.begin(), seekers.end(), near) ||
                            std::any_of(ships.begin(), ships.end(),
                                        [&](const Battle::Object &o) { return foes.count(o.id) && near(o); });
        const bool full = mount->needs > 0 && mount->holds >= mount->needs;
        if ((within || coming) && !mount->online) {
            panel(place, kEsgRadiusX[mount->radius], kEsgRadiusY);
            return true;
        }
        // Taken offline only once charged: whether an offline ESG charges isn't known.
        if (!within && !coming && full && mount->online) {
            panel(place, kEsgOfflineX, kEsgOfflineY);
            return true;
        }
        // Held with a rock's edge in the sphere: at Desecration the frigate
        // fired 0.4 from Asteroid 4's edge and was lost that frame. Radii are
        // the world's units, ten to the range's.
        const bool rock = std::any_of(asteroids.begin(), asteroids.end(), [&](const Battle::Object &o) {
            return Battle::range(player, o) - o.radius / 10.0f <= radius + kEsgOutside;
        });
        if (within && full && mount->online && !rock) {
            _nextEsg = frame + kEsgClickSettle;
            // The fire key fires on the target as well: a hail's asteroid otherwise.
            if (!foes.count(player.target))
                out.push_back(press(kNearestEnemy));
            out.push_back(click(place.first, place.second));
            for (int i = 0; i < kEsgPanelWait; ++i)
                out.push_back(point(place.first, place.second));
            out.push_back(press(kFire));
            for (int i = 0; i < kEsgPanelWait; ++i)
                out.push_back(point(place.first, place.second));
            out.push_back(press('1'));
            return true;
        }
    }
    return false;
}

std::optional<std::vector<Pilot::Action>> Pilot::holdingOff(uint64_t frame, const Battle::Object &player,
                                                            const std::vector<Battle::Object> &ships,
                                                            const std::vector<Battle::Object> &asteroids,
                                                            const std::set<int> &foes) {
    std::vector<Action> out;
    // Its own nearest, not the game's: that takes fighters, and from 24,877
    // Massacre's took the station's while the Lyrans fired on the ship.
    const Battle::Object *nearest = nullptr;
    bool ship = false;
    for (const Battle::Object &s : ships) {
        if (!foes.count(s.id) || s.radius > kObstacle)
            continue;
        const bool big = s.radius > kFighter;
        if (!nearest || (big && !ship) || (big == ship && Battle::range(player, s) < Battle::range(player, *nearest))) {
            nearest = &s;
            ship = big;
        }
    }
    if (!nearest)
        return std::nullopt;
    const float range = Battle::range(player, *nearest);
    // Back in once kStandMargin beyond the nearest range, not the farthest:
    // Massacre's Lyrans kept pace at 12 to 15 while it ran, and never let
    // the range open to 30.
    if (range < _standNear)
        _opening = true;
    else if (range > _standNear + kStandMargin)
        _opening = false;
    if (_opening) {
        float away = bearingOf(player, *nearest) + 180.0f;
        if (away > 180.0f)
            away -= 360.0f;
        const float course = travel(frame, player, asteroids, away, out);
        char line[200];
        std::snprintf(line, sizeof line, "pilot: ship %d health %.2f, opening from %d at range %.1f, steering %.0f",
                      player.id, double(player.health), nearest->id, double(range), double(course));
        if (_lastNote != line)
            _note = _lastNote = line;
        return out;
    }
    if (aim(frame, player, *nearest, out))
        return out;
    return fight(frame, player, *nearest, foes.size());
}

} // namespace reluva::sfc
