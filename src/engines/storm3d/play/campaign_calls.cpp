// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the campaign's other missions ask of the game beyond Federation 1's
// calls (script_calls.cpp): players and their computer players, units'
// state, finding and counting, the people aboard ships, and the world
// (docs/engines/storm3d/games/armada/systems/mission-scripts.md).

#include "engines/storm3d/play/mission_view.h"

#include "common/text.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>

namespace reluva::storm3d {

namespace {

uint32_t bitsOf(float f) {
    return std::bit_cast<uint32_t>(f);
}

// What the program gives for a shield's share it can't read (0x5bdb4c).
constexpr float kNoShields = -33.0f;

} // namespace

int MissionView::stanceOf(int slot, int other) const {
    // Unset, as every save of the original's has them: allied to itself,
    // neutral to and from player 0, the others enemies.
    if (auto it = _relations.find({slot, other}); it != _relations.end())
        return it->second;
    return slot == other ? 2 : slot == 0 || other == 0 ? 1 : 0;
}

bool MissionView::hostile(int slot, int other) const {
    // One side's stance alone (0x46a2d0, 0x446ae0).
    return slot != other && stanceOf(slot, other) == 0;
}

int MissionView::looksLike(size_t unit) const {
    auto it = _perceived.find(unit);
    return it != _perceived.end() ? it->second : unit < _scene.units().size() ? _scene.units()[unit].slot : -1;
}

bool MissionView::hostileTo(size_t unit, size_t other) const {
    // Against the player the other seems to be of (0x46a34a, its +0x19c):
    // Cloak and Dagger's getaway, ours made to look Klingon, flies past the
    // prison's guns.
    const std::vector<MapScene::Unit> &units = _scene.units();
    if (unit >= units.size() || other >= units.size() || unit == other)
        return false;
    // A hologram on it (its +0x484) makes its maker's side its own and its
    // own side its enemy, to it alone: its side still takes it for theirs
    // (0x46a250).
    if (unit < _effects.size() && active(_effects[unit].confused)) {
        if (units[other].slot == _effects[unit].turnedTo)
            return false;
        if (units[other].slot == units[unit].slot)
            return true;
    }
    if (units[unit].slot == units[other].slot)
        return false;
    return hostile(units[unit].slot, looksLike(other));
}

void MissionView::noteAttack(size_t attacker, size_t target) {
    // An attack order on one of a player's units by a player it doesn't
    // take for an enemy, at most once a second on ships and each 0.05 on
    // stations (0x426092).
    const std::vector<MapScene::Unit> &units = _scene.units();
    const int victim = units[target].slot;
    const int by = units[attacker].slot;
    if (victim == by || stanceOf(victim, by) == 0)
        return;
    const bool station = !_moves[target];
    AllyAttacks &a = _allyAttacks[{victim, by, station}];
    const double now = double(_last) / 1000;
    if (now - a.last < (station ? 0.05 : 1.0))
        return;
    a.last = now;
    ++a.count;
}

bool MissionView::exploding(size_t unit) const {
    constexpr double kExploding = 2;
    auto it = _explodedAt.find(unit);
    return it != _explodedAt.end() && double(_last) / 1000 - it->second < kExploding;
}

void MissionView::drawCredits(uint64_t millis) {
    if (_credits)
        _credits->drawPage(millis);
}

bool MissionView::allied(int slot, int other) const {
    // Both sides' stances (0x446b00).
    return slot != other && stanceOf(slot, other) == 2 && stanceOf(other, slot) == 2;
}

void MissionView::scriptOrder(size_t unit) {
    _scriptOrders.erase(unit);
    _specialOrders.erase(unit);
    _searching.erase(unit);
    _boundFor.erase(unit);
    _onward.erase(unit);
    _ships[unit].goal.reset();
    _ships[unit].route.clear();
    _targets[unit] = -1;
    // No longer chasing: else the chase, its target gone, would take away
    // the goal the new order sets (Vendetta's Klingons sent into the
    // wormhole after Worf).
    if (unit < _chasing.size())
        _chasing[unit] = false;
}

void MissionView::runScriptOrders() {
    const std::vector<MapScene::Unit> &units = _scene.units();
    auto across = [](const gfx::Vec3 &a, const gfx::Vec3 &b) { return std::hypot(a[0] - b[0], a[2] - b[2]); };
    auto reachOf = [this](size_t unit) {
        float reach = 0;
        for (const Combat::Weapon &w : _weapons[unit])
            reach = std::max(reach, w.range);
        return reach;
    };
    for (auto it = _scriptOrders.begin(); it != _scriptOrders.end();) {
        const size_t unit = it->first;
        ScriptOrder &o = it->second;
        if (unit >= _dead.size() || _dead[unit]) {
            it = _scriptOrders.erase(it);
            continue;
        }
        Movement::Ship &ship = _ships[unit];
        const float turnFrom = _physics[unit] ? _physics[unit]->turnFrom : 40;
        bool done = false;
        switch (o.kind) {
        case ScriptOrder::Kind::kPath: {
            // On to the next point within pathLeadDistance (150) of this
            // one; round again from the first on a looping path; else
            // stopped near the last, slowed below half its top speed
            // (0x426bc0).
            constexpr float kLead = 150;
            auto path = _paths.find(o.path);
            if (path == _paths.end() || path->second.empty()) {
                done = true;
                break;
            }
            const std::vector<gfx::Vec3> &points = path->second;
            const bool loops = _loopPaths.count(o.path) > 0;
            o.next = std::min(o.next, points.size() - 1);
            const bool near = across(ship.at, points[o.next]) <= kLead;
            if (near && o.next + 1 < points.size()) {
                ++o.next;
                headFor(unit, points[o.next]);
            } else if (near && loops) {
                o.next = 0;
                headFor(unit, points[0]);
            } else if (!ship.goal) {
                headFor(unit, points[o.next]);
            }
            const float top = _physics[unit] ? _physics[unit]->topSpeed : 50;
            if (!loops && across(ship.at, points.back()) <= turnFrom && std::abs(ship.speed) < top / 2) {
                ship.goal.reset();
                done = true;
            }
            break;
        }
        case ScriptOrder::Kind::kFollow: {
            // A ship followed for good; anything else gone to; stopped if
            // it's gone (0x426bc0).
            if (o.target >= kObjectHandles) {
                done = !ship.goal;
                break;
            }
            auto target = unitOfHandle(o.target);
            if (!target) {
                ship.goal.reset();
                done = true;
            } else if (_moves[*target]) {
                ship.goal = _ships[*target].at;
            } else {
                done = !ship.goal;
            }
            break;
        }
        case ScriptOrder::Kind::kAttack:
        case ScriptOrder::Kind::kHunt: {
            // Its target kept while it's a living unit as hostile as it was
            // (0x42e160), chased; a point gone to, within its reach less
            // 50 of it. Then the attack fights where it is; the
            // computer's hunts on (0x4278c0, 0x427f10).
            // One it looked for itself is no commanded target (the
            // program's saves have its CommandedTarget 0), looked for
            // afresh each update (0x42810e); its guns meanwhile on what
            // its alert holds in reach (0x42e160, 0x42e540), as
            // Sto'Vo'Kor's Borg cruisers shot the cannons firing at them.
            if (o.kind == ScriptOrder::Kind::kHunt && o.found)
                if (const int now = huntTarget(unit); now >= 0)
                    o.target = handleOfUnit(size_t(now)), o.hostile = true;
            if (o.target > 0) {
                auto target = unitOfHandle(o.target);
                if (target && hostile(units[unit].slot, units[*target].slot) == o.hostile)
                    _targets[unit] = int(*target);
                else
                    o.target = 0, _targets[unit] = -1;
            }
            // The point's 3D distance less the ship's own radius is what's
            // within reach less 50 (0x427fca, 0x428073): Sto'Vo'Kor's Borg
            // cruisers, of radius 31.4 and reach 300, stopped 274 from the
            // mining station, out of its cannons' reach.
            if (o.point && !o.atPoint &&
                std::hypot(ship.at[0] - (*o.point)[0], ship.at[1] - (*o.point)[1], ship.at[2] - (*o.point)[2]) -
                        units[unit].radius() <=
                    std::max(0.0f, reachOf(unit) - 50)) {
                ship.goal.reset();
                o.atPoint = true;
            }
            if (o.target > 0 || (o.point && !o.atPoint))
                break;
            // Its target gone, or its point reached, it fights what its
            // alert takes, from where it is, and stops once that's nothing
            // (0x427a2c, 0x42e29a): Federation 2's last Son'a fought on at
            // the base until its sensors failed, then went roaming.
            if (o.kind == ScriptOrder::Kind::kAttack) {
                done = nearestInReach(unit, [this](int slot, size_t j) { return seenBy(j, slot); }) < 0;
                break;
            }
            const int found = huntTarget(unit);
            if (found < 0) {
                // With nothing found it stops where it is (0x428337): an
                // order taken up with no point or target sets the flag
                // that has 0x42e160 give the ship's own place, not its
                // way's end (0x42600f). Call to Power's battleship, given
                // the walk's hunt 461 from an explore goal's middle,
                // stopped there 7 ms on.
                ship.goal.reset();
                done = true;
            } else {
                o.target = handleOfUnit(size_t(found));
                o.hostile = true;
                o.found = true;
                _targets[unit] = found;
            }
            break;
        }
        }
        it = done ? _scriptOrders.erase(it) : std::next(it);
    }
}

int32_t MissionView::goingTo(size_t unit) const {
    auto it = _gotoObjects.find(unit);
    return it != _gotoObjects.end() ? it->second : 0;
}

void MissionView::gridOrder(std::vector<size_t> &list) const {
    // Cells 200 across, a unit's by its place over 200 rounded to nearest,
    // rows of z then x, each cell's units last made first, as each is put
    // at the head of its cell's list (0x465424, 0x46547a).
    const std::vector<MapScene::Unit> &units = _scene.units();
    constexpr float kCell = 200;
    auto cellOf = [&](size_t j) {
        return std::pair{std::nearbyint(units[j].at[2] / kCell), std::nearbyint(units[j].at[0] / kCell)};
    };
    std::stable_sort(list.begin(), list.end(), [&](size_t a, size_t b) {
        const auto ca = cellOf(a);
        const auto cb = cellOf(b);
        return ca != cb ? ca < cb : a > b;
    });
}

int MissionView::huntTarget(size_t unit) const {
    // The enemies its player sees in the square of its rangeScan, surveyed
    // in the map's grid's order (0x424020, 0x40e850). The one with the most attackPower
    // to its shields, the first of those tied, is gone for while it's
    // within its longest weapon's range less 50, middle to middle
    // (0x4281a9); else the first surveyed (0x428244): the "nearest" the
    // survey keeps only ever holds the first, its best distance being set
    // to 1 (0x4243f3). Unholy Alliances' Klingon cruisers went for the
    // player's cruiser of the westward cell, not the other nor Sela.
    const std::vector<MapScene::Unit> &units = _scene.units();
    const float scan = unit < _scans.size() ? _scans[unit] : 500;
    const gfx::Vec3 me = units[unit].middle();
    std::vector<size_t> foes;
    for (size_t j = 0; j < units.size() && j < _dead.size(); ++j)
        if (!_dead[j] && _classes[j] != "wormhole_obj" && hostileTo(unit, j) && seenBy(j, units[unit].slot) &&
            std::abs(units[j].at[0] - me[0]) <= scan && std::abs(units[j].at[2] - me[2]) <= scan)
            foes.push_back(j);
    gridOrder(foes);
    if (foes.empty())
        return -1;
    auto danger = [&](size_t j) {
        const float power = j < _attackPowers.size() ? _attackPowers[j] : 0.5f;
        return power / std::max(1.0f, _vitals[j].shields);
    };
    size_t worst = foes.front();
    for (size_t j : foes)
        if (danger(j) > danger(worst))
            worst = j;
    float range = 0;
    for (const Combat::Weapon &w : _weapons[unit])
        range = std::max(range, w.range);
    const gfx::Vec3 it = units[worst].middle();
    if (std::hypot(it[0] - me[0], it[1] - me[1], it[2] - me[2]) < range - 50)
        return int(worst);
    return int(foes.front());
}

void MissionView::searchAndDestroy(size_t unit) {
    // At red alert, its point where it is, so the first pass picks one
    // (0x42679c).
    scriptOrder(unit);
    setAlert(unit, kRedAlert);
    Search &s = _searching[unit];
    s.point = _ships[unit].at;
    s.lastAt = _ships[unit].at;
    s.stillSince = double(_last) / 1000;
}

void MissionView::runSearches() {
    // Each pass (0x42a550): a target, chosen as at red alert, fought; with
    // none, on to a point anywhere on the map, 100 in from its edges at
    // the ships' plane, a new one once within tooCloseToTurn of it, or
    // after 6 seconds of moving less than 1. A point is tried 100 times
    // for one the planner can enter (0x409c70) *(inferred: its quadtree
    // isn't read to its end)*.
    constexpr float kInset = 100;
    constexpr double kStuck = 6;
    constexpr int kTries = 100;
    const BznMap &map = _scene.map();
    const double now = double(_last) / 1000;
    auto random = [this](float most) {
        _roll = _roll * 1664525u + 1013904223u;
        return float(_roll >> 8) / float(1u << 24) * most;
    };
    for (auto it = _searching.begin(); it != _searching.end();) {
        const size_t unit = it->first;
        Search &s = it->second;
        if (unit >= _dead.size() || _dead[unit] || !_moves[unit]) {
            it = _searching.erase(it);
            continue;
        }
        ++it;
        Movement::Ship &ship = _ships[unit];
        // What it finds, or none, goes as what it went to (0x42a19b).
        if (_targets[unit] >= 0) {
            _gotoObjects[unit] = handleOfUnit(size_t(_targets[unit]));
            continue;
        }
        _gotoObjects.erase(unit);
        if (std::hypot(ship.at[0] - s.lastAt[0], ship.at[1] - s.lastAt[1], ship.at[2] - s.lastAt[2]) >= 1) {
            s.lastAt = ship.at;
            s.stillSince = now;
        }
        const float turnFrom = _physics[unit] ? _physics[unit]->turnFrom : 40;
        const bool there = s.point && std::hypot(ship.at[0] - (*s.point)[0], ship.at[2] - (*s.point)[2]) <= turnFrom;
        if (s.point && !there && now - s.stillSince <= kStuck) {
            if (!ship.goal)
                ship.goal = s.point;
            continue;
        }
        for (int k = 0; k < kTries; ++k) {
            const gfx::Vec3 p{map.area[0] + kInset + random(map.area[1] - map.area[0] - 2 * kInset), Movement::kPlane,
                              map.area[4] + kInset + random(map.area[5] - map.area[4] - 2 * kInset)};
            const int cost = terrain().at(p[0], p[2]);
            if (cost == Movement::Terrain::kImpassable || cost >= Movement::Terrain::kCannotEnter)
                continue;
            s.point = p;
            s.stillSince = now;
            moveGroup({int(unit)}, p, false);
            break;
        }
    }
}

std::optional<uint32_t> MissionView::moreScriptCalls(const std::string &name, const MissionScripts::Arguments &args) {
    const std::vector<MapScene::Unit> &units = _scene.units();
    const double now = double(_last) / 1000;
    auto pathPoint = [this](const std::string &path, int32_t point) -> std::optional<gfx::Vec3> {
        auto it = _paths.find(path);
        if (it == _paths.end() || point < 0 || size_t(point) >= it->second.size())
            return std::nullopt;
        return it->second[size_t(point)];
    };
    auto ordered = [this, &args](int n) -> std::optional<size_t> {
        auto unit = unitOfHandle(args.integer(n));
        if (!unit || !_scripted.count(*unit))
            return std::nullopt;
        return unit;
    };
    auto perceived = [this](size_t unit) { return looksLike(unit); };
    // A player's sight: the human's is the scene's; the computers' aren't
    // kept, so they see everything *(Reluva's own)*.
    auto seenBy = [this](size_t unit, int slot) { return slot < 0 || MissionView::seenBy(unit, slot); };
    // CountUnits' tests (0x435f60): living, not derelict, of the player
    // (-1 any) and the definition (none any).
    auto counted = [this, &units](size_t i, int32_t player, const std::string &odf) {
        return !_dead[i] && !_vitals[i].derelict() && (player < 0 || units[i].slot == player) &&
               (odf.empty() || text::equalsIgnoreCase(units[i].odf, odf));
    };
    auto across = [](const gfx::Vec3 &a, const gfx::Vec3 &b) { return std::hypot(a[0] - b[0], a[2] - b[2]); };
    // A unit a script takes away gives its officers back as a destroyed
    // one does: the original's Sto'Vo'Kor read 64 used where Reluva, not
    // giving them back for its opening's nine, read 83.
    auto remove = [this](size_t unit) {
        releaseOfficers(unit);
        _dead[unit] = true;
        _scene.hideUnit(unit);
        forget(unit);
    };
    auto computerOf = [this](int slot) -> Computer * {
        for (Computer &c : _computers)
            if (c.slot == slot)
                return &c;
        return nullptr;
    };

    // The players' counters (0x437ab0 on): set or added to, the officers
    // to their limit; the new value given back.
    if (name == "SetTeamCrew" || name == "AddCrew") {
        Hud::Resources *bank = bankOf(args.integer(0));
        if (!bank)
            return bitsOf(0);
        bank->crew = int(name == "AddCrew" ? float(bank->crew) + args.real(1) : args.real(1));
        return bitsOf(float(bank->crew));
    }
    if (name == "SetOfficers" || name == "AddOfficers") {
        Hud::Resources *bank = bankOf(args.integer(0));
        if (!bank)
            return bitsOf(0);
        // The program's counter is of those still free, the limit less those
        // in use, and it's that the scripts set and add to, up to the limit
        // (0x437b70; the player's record read back so, 0x446640). Finale
        // 6's 500 frees its player's every officer.
        const int n = int(args.real(1));
        const int free =
            std::clamp(name == "AddOfficers" ? bank->maxOfficers - bank->officers + n : n, 0, bank->maxOfficers);
        bank->officers = bank->maxOfficers - free;
        return bitsOf(float(free));
    }
    if (name == "AddDilithium") {
        Hud::Resources *bank = bankOf(args.integer(0));
        if (!bank)
            return 0u;
        bank->dilithium += args.integer(1);
        return uint32_t(bank->dilithium);
    }

    // The computer players: on or off, and their personality (0x418980,
    // 0x434b70 on).
    if (name == "AI_Team_Load_AIP") {
        if (args.kinds.size() == 2 && args.kinds[0] == 'i') {
            // A player's number, or its character (the borrowed AI script's).
            const int slot = _missionScripts->teamOf(args.word(0)).value_or(args.integer(0));
            _teamsOff.erase(slot);
            if (Computer *c = computerOf(slot)) {
                // What the file has over what the player had, its build list
                // if it has one (0x41c580, 0x41a770).
                const std::string file = text::toLower(args.text(1));
                c->personality = Strategy::personalityOf(file, aiLoader(), c->personality);
                c->personalityFile = file;
                std::vector<ComputerPlayer::Element> list = ComputerPlayer::buildListOf(file, aiLoader());
                if (!list.empty())
                    c->list = std::move(list);
            }
        }
        return 0u;
    }
    if (name == "EnableTeam" || name == "DisableTeam") {
        if (name == "EnableTeam")
            _teamsOff.erase(args.integer(0));
        else
            _teamsOff.insert(args.integer(0));
        return 0u;
    }
    if (name == "SetIsAITeam") {
        // Both by reference.
        const int slot = int32_t(args.cpu.read32(args.word(0)));
        const bool on = (args.cpu.read8(args.word(1)) & 0xff) != 0;
        if (on && !computerOf(slot)) {
            Computer c;
            c.slot = slot;
            for (const MapScene::Unit &u : units)
                if (u.slot == slot) {
                    Odf def;
                    if (!def.load(u.odf + ".odf", odfLoader()))
                        c.race = Combat::raceFileOf(def.string("race"));
                    break;
                }
            takeStance(c, ComputerPlayer::Stance::kNormal);
            _computers.push_back(c);
        } else if (!on) {
            std::erase_if(_computers, [slot](const Computer &c) { return c.slot == slot; });
        }
        return 0u;
    }
    if (name == "AllowMultipleSpecialWeaponFire") {
        // The player's flag (0x435580), its ships' specials then unpaced.
        if (args.integer(1) & 0xff)
            _atWillSides.insert(args.integer(0));
        else
            _atWillSides.erase(args.integer(0));
        return 0u;
    }
    if (name == "SetSpecialWeaponAttackInterval")
        return 0u; // kept by the program for its computer players' choices, which Reluva's don't make yet
    if (name == "EnableWormholeTravel") {
        // The player's flag (0x434c30), which lets its ships' ways through
        // wormholes (0x42c645); every player starts without (0x430e6f).
        if (args.integer(1) & 0xff)
            _wormholeTravel.insert(args.integer(0));
        else
            _wormholeTravel.erase(args.integer(0));
        return 0u;
    }
    if (name == "SetRelation") {
        // One player's stance alone; the two together decide (0x438ca0).
        _relations[{args.integer(0), args.integer(1)}] = args.integer(2);
        return 0u;
    }
    if (name == "GetAllyShipAttacks" || name == "GetAllyStationAttacks") {
        auto it = _allyAttacks.find({args.integer(0), args.integer(1), name == "GetAllyStationAttacks"});
        return it == _allyAttacks.end() ? 0u : uint32_t(it->second.count);
    }

    // Owners.
    if (name == "GetRealTeam") {
        auto unit = unitOfHandle(args.integer(0));
        return unit ? uint32_t(units[*unit].slot) : 0u;
    }
    if (name == "SetRealTeam") {
        auto unit = unitOfHandle(args.integer(0));
        const int slot = args.integer(1);
        if (unit) {
            // The new owner's colour: its record's, or one of its units'.
            std::optional<gfx::Vec3> colour = units[*unit].colour;
            if (auto it = _teamColours.find(slot); it != _teamColours.end())
                colour = it->second;
            else
                for (const MapScene::Unit &u : units)
                    if (u.slot == slot) {
                        colour = u.colour;
                        break;
                    }
            _scene.setOwner(*unit, slot, colour);
            _targets[*unit] = -1;
        }
        return 0u;
    }
    if (name == "SetPerceivedTeam") {
        if (auto unit = unitOfHandle(args.integer(0)))
            _perceived[*unit] = args.integer(1);
        return 0u;
    }
    if (name == "SetRedAlert" || name == "SetYellowAlert" || name == "SetGreenAlert") {
        if (auto unit = unitOfHandle(args.integer(0)))
            setAlert(*unit, name == "SetRedAlert" ? kRedAlert : name == "SetYellowAlert" ? kYellowAlert : kGreenAlert);
        return 0u;
    }
    if (name == "SetRace" || name == "EnableLight")
        return 0u; // kept by the program; what they change in play isn't known

    // A unit's state.
    // A unit exploding still exists, but isn't alive (0x436d50, 0x436ce0,
    // 0x436d80); a map object always is.
    auto exploded = [this](int32_t h) {
        return h >= kUnitHandles && h < kObjectHandles && exploding(size_t(h - kUnitHandles));
    };
    if (name == "IsAlive") {
        const int32_t h = args.integer(0);
        return unitOfHandle(h) || (h >= kObjectHandles && placeOfHandle(h)) ? 1u : 0u;
    }
    if (name == "Exists" || name == "DoesNotExist") {
        const int32_t h = args.integer(0);
        const bool there = unitOfHandle(h) || exploded(h) || (h >= kObjectHandles && placeOfHandle(h));
        return there == (name == "Exists") ? 1u : 0u;
    }
    if (name == "IsExploding")
        return exploded(args.integer(0)) ? 1u : 0u;
    if (name == "IsDerelict") {
        auto unit = unitOfHandle(args.integer(0));
        return !unit || _vitals[*unit].derelict() ? 1u : 0u; // a bad handle reads derelict (0x436db0)
    }
    if (name == "GetShieldPercent" || name == "GetRealShieldPercent") {
        // A share, 0 to 1; or, under a disruptor, what it holds back.
        auto unit = unitOfHandle(args.integer(0));
        if (!unit)
            return bitsOf(kNoShields);
        const Combat::Vitals &v = _vitals[*unit];
        const float share = v.maxShields > 0 ? v.shields / v.maxShields : 0;
        if (name == "GetRealShieldPercent" && share < 0.01f && v.heldShields > 0)
            return bitsOf(v.heldShields);
        return bitsOf(share);
    }
    if (name == "SetMaxShields") {
        if (auto unit = unitOfHandle(args.integer(0)); unit && args.real(1) >= 0)
            _vitals[*unit].maxShields = _vitals[*unit].shields = args.real(1);
        return 0u;
    }
    if (name == "SetSpecialEnergy") {
        if (auto unit = unitOfHandle(args.integer(0)))
            _vitals[*unit].energy = args.real(1);
        return 0u;
    }
    if (name == "GetCrew") {
        auto unit = unitOfHandle(args.integer(0));
        return bitsOf(unit ? _vitals[*unit].crew : -1.0f);
    }
    if (name == "SetCrew") {
        // Within its most; with none it's derelict, unless it can't die,
        // which keeps 10 (0x463bc0, 0x463410).
        if (auto unit = unitOfHandle(args.integer(0))) {
            Combat::Vitals &v = _vitals[*unit];
            v.crew = std::clamp(args.real(1), 0.0f, v.maxCrew);
            if (v.crew < 1 && v.maxCrew > 0)
                v.crew = _cannotDie.count(*unit) ? 10 : 0;
        }
        return 0u;
    }
    if (name == "DestroyShieldGenerator" || name == "DestroyEngines" || name == "DestroySensors") {
        const Combat::System system = name == "DestroyEngines"   ? Combat::kEngines
                                      : name == "DestroySensors" ? Combat::kSensors
                                                                 : Combat::kShieldGenerator;
        if (auto unit = unitOfHandle(args.integer(0)))
            _vitals[*unit].systems[system].hitPoints = 0;
        return 0u;
    }
    if (name == "SetImpulseSpeed") {
        if (auto unit = unitOfHandle(args.integer(0)); unit && _physics[*unit])
            _physics[*unit]->cornerSpeed = args.real(1);
        return 0u;
    }
    if (name == "ResetWarpSpeed") {
        if (auto unit = unitOfHandle(args.integer(0))) {
            auto it = _warpSpeeds.find(*unit);
            if (it != _warpSpeeds.end() && _physics[*unit]) {
                _physics[*unit]->topSpeed = it->second;
                _warpSpeeds.erase(it);
            }
        }
        return 0u;
    }
    if (name == "UnderAttack") {
        // Hit by another player's within the seconds (0x434ed0).
        auto unit = unitOfHandle(args.integer(0));
        auto it = unit ? _hitAt.find(*unit) : _hitAt.end();
        return it != _hitAt.end() && now - it->second < double(args.real(1)) ? 1u : 0u;
    }
    if (name == "InStopMode") {
        // Its order is 2, stop (0x434fb0): not while a script's order runs,
        // an attack's on what its alert takes; and going nowhere and
        // fighting nothing *(inferred: an idle ship takes up a target of
        // itself, as the program's queues itself one, 0x428cdc)*.
        auto unit = unitOfHandle(args.integer(0));
        return unit && !_scriptOrders.count(*unit) && !_ships[*unit].goal && _targets[*unit] < 0 ? 1u : 0u;
    }
    if (name == "OutOfSpecialAttackMode") {
        // The program's: its order isn't 6, a special attack (0x434f60).
        // Closing on its target it's in it; else a ship with an order is
        // out of it, an idle one not, but one whose beam holds is, having
        // fired *(inferred)*; a station fires on the order or not at all,
        // so it's always out: Finale 6's built gate opens its conduit so.
        auto unit = unitOfHandle(args.integer(0));
        if (!unit || _specialOrders.count(*unit))
            return 0u;
        const bool holding = std::any_of(_holds.begin(), _holds.end(), [&](const Hold &h) { return h.unit == *unit; });
        return !_moves[*unit] || _ships[*unit].goal || _targets[*unit] >= 0 || holding ? 1u : 0u;
    }
    if (name == "GetDilithiumOnFreighter") {
        auto unit = unitOfHandle(args.integer(0));
        if (unit)
            for (const Freighter &f : _freighters)
                if (f.unit == *unit)
                    return bitsOf(f.cargo);
        return bitsOf(-1.0f);
    }
    if (name == "IsThereARomulanSpyOnShip") {
        auto unit = unitOfHandle(args.integer(0));
        return unit && std::any_of(_spies.begin(), _spies.end(), [&](const Spy &s) { return s.target == *unit; }) ? 1u
                                                                                                                  : 0u;
    }
    if (name == "GetAttackLocation") {
        // Returned in the place the script gives first: the attacker's rim
        // towards the target (0x435800).
        const uint32_t out = args.word(0);
        auto a = unitOfHandle(args.integer(1));
        gfx::Vec3 at{};
        if (a) {
            at = _ships[*a].at;
            const float r = ringHalfOf(units[*a]);
            if (auto t = placeOfHandle(args.integer(2))) {
                const float dx = (*t)[0] - at[0];
                const float dy = (*t)[1] - at[1];
                const float dz = (*t)[2] - at[2];
                const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
                if (d > 0)
                    at = {at[0] + dx / d * r, at[1] + dy / d * r, at[2] + dz / d * r};
            } else {
                at[0] += r;
            }
        }
        for (uint32_t k = 0; k < 3; ++k)
            args.cpu.write32(out + 4 * k, bitsOf(at[k]));
        return out;
    }

    // Orders, to a unit the scripts have taken.
    if (name == "RecruitSpecialForces") {
        // The first of the player's of that definition, idle and not taken
        // yet, taken (0x434ca0).
        const std::string odf = args.text(0);
        args.cpu.write32(args.word(2), 0);
        for (size_t i = 0; i < units.size(); ++i)
            if (!_dead[i] && units[i].slot == args.integer(1) && text::equalsIgnoreCase(units[i].odf, odf) &&
                !_scripted.count(i) && !_ships[i].goal) {
                _scripted.insert(i);
                args.cpu.write32(args.word(2), uint32_t(handleOfUnit(i)));
                return 1u;
            }
        return 0u;
    }
    if (name == "StopAllShips") {
        // Of the player (-1 any), the definition (none any), only those
        // taken if it says, stations left out if it says (0x4350d0).
        const std::string odf = args.text(1);
        for (size_t i = 0; i < units.size(); ++i) {
            if (_dead[i] || _vitals[i].derelict() || (args.integer(0) >= 0 && units[i].slot != args.integer(0)) ||
                (!odf.empty() && !text::equalsIgnoreCase(units[i].odf, odf)) || (args.flag(2) && !_scripted.count(i)) ||
                (args.flag(3) && !_moves[i]))
                continue;
            scriptOrder(i);
        }
        return 0u;
    }
    if (name == "Patrol") {
        // The path's type made 2, a unit or none, so it's flown round and
        // round, by this unit and any sent along it after; then along it
        // (0x435c20).
        _loopPaths.insert(args.text(1));
        auto unit = ordered(0);
        auto path = _paths.find(args.text(1));
        if (!unit || path == _paths.end() || path->second.empty())
            return 0u;
        scriptOrder(*unit);
        ScriptOrder o;
        o.kind = ScriptOrder::Kind::kPath;
        o.path = args.text(1);
        _scriptOrders[*unit] = o;
        headFor(*unit, path->second.front());
        _ships[*unit].waiting = Movement::kSetOff;
        return 0u;
    }
    if (name == "Build") {
        // Built where it stands, as a station's queue does *(inferred)*.
        if (auto unit = ordered(0)) {
            const std::string item = text::toLower(args.text(1));
            Odf def;
            if (!def.load(item + ".odf", odfLoader()))
                _queues[*unit].push_back(orderOf(item, odfLoader()));
        }
        return 0u;
    }
    if (name == "Special_Attack") {
        // Its last special weapon of that definition (8 letters, as the
        // program compares them), fired at the target, or none (0x435250).
        auto unit = ordered(0);
        if (!unit)
            return 0u;
        const std::string weapon = args.text(args.kinds.size() - 1).substr(0, 8);
        Combat::Special *chosen = nullptr;
        for (Combat::Special &sp : _specials[*unit])
            if (sp.weapon.substr(0, 8) == weapon)
                chosen = &sp;
        if (!chosen)
            return 0u;
        // At a point: a transwarp's jump there (0x435460).
        if (args.kinds.size() == 3 && args.kinds[1] == 'v') {
            if (wantsPoint(*chosen))
                transwarp(*unit, *chosen, args.point(1));
            return 0u;
        }
        int target = -1;
        if (args.kinds.size() == 3 && args.kinds[1] == 'i')
            if (auto t = unitOfHandle(args.integer(1)))
                target = int(*t);
        if (!chosen->wantsTarget() || target >= 0)
            fireSpecial(*unit, *chosen, target);
        return 0u;
    }
    if (name == "Cloak" || name == "ImmediateCloak" || name == "Decloak") {
        // As the player's cloak button (0x435a40): on if it's off, off if on.
        auto unit = ordered(0);
        if (!unit || (name == "Decloak") != bool(_cloaked[*unit]))
            return 0u;
        for (Combat::Special &sp : _specials[*unit])
            if (sp.kind == "cloakingdevice" || sp.kind == "phasecloakdevice") {
                fireSpecial(*unit, sp, -1);
                break;
            }
        return 0u;
    }
    if (name == "SearchAndDestroy") {
        // Order 0x19, with no target (0x434e50), as the player's button gives.
        if (auto unit = ordered(0))
            searchAndDestroy(*unit);
        return 0u;
    }
    if (name == "AttackMainEnemyBase") {
        // To the nearest starbase of a player it's at war with *(guessed:
        // the program's is where its computer player thinks the base is)*.
        auto unit = ordered(0);
        if (!unit)
            return 0u;
        int best = -1;
        float bestDistance = std::numeric_limits<float>::max();
        for (size_t i = 0; i < units.size(); ++i)
            if (!_dead[i] && _classes[i] == "starbase" && hostile(units[*unit].slot, units[i].slot)) {
                const float d = across(_ships[i].at, _ships[*unit].at);
                if (d < bestDistance)
                    best = int(i), bestDistance = d;
            }
        _targets[*unit] = best;
        return 0u;
    }
    if (name == "Mine") {
        // A freighter: to work for its player's nearest mining station
        // *(inferred: the target moon isn't kept apart)*.
        auto unit = ordered(0);
        if (!unit || _classes[*unit] != "freighter")
            return 0u;
        for (Freighter &f : _freighters)
            if (f.unit == *unit) {
                if (f.state == Freighter::State::kIdle)
                    f.state = Freighter::State::kToMoon;
                return 0u;
            }
        int best = -1;
        float bestDistance = std::numeric_limits<float>::max();
        for (size_t i = 0; i < units.size(); ++i)
            if (!_dead[i] && _classes[i] == "mining" && units[i].slot == units[*unit].slot) {
                const float d = across(_ships[i].at, _ships[*unit].at);
                if (d < bestDistance)
                    best = int(i), bestDistance = d;
            }
        if (best >= 0) {
            Freighter f;
            f.unit = *unit;
            f.station = size_t(best);
            _freighters.push_back(f);
        }
        return 0u;
    }
    if (name == "RemoveAllCraft") {
        // The player's units (-1 all), stations only if it says (0x437960).
        for (size_t i = 0; i < units.size(); ++i)
            if (!_dead[i] && (args.integer(1) < 0 || units[i].slot == args.integer(1)) && (args.flag(0) || _moves[i]) &&
                _classes[i] != "wormhole_obj")
                remove(i);
        return 0u;
    }
    if (name == "RemoveAllObjects") {
        // Every unit (0x437910); the map's own objects stay drawn here.
        for (size_t i = 0; i < units.size(); ++i)
            if (!_dead[i] && !text::equalsIgnoreCase(units[i].odf, "dlight"))
                remove(i);
        return 0u;
    }
    if (name == "ReplaceObject") {
        // Another definition in its place, for its player, nothing else
        // kept (0x4375d0).
        auto unit = unitOfHandle(args.integer(0));
        if (!unit)
            return 0u;
        const MapScene::Unit was = units[*unit];
        const gfx::Vec3 at = _ships[*unit].at;
        const float heading = _ships[*unit].heading;
        remove(*unit);
        auto made = addShip(text::toLower(args.text(1)), at, heading, was);
        return made ? uint32_t(handleOfUnit(*made)) : 0u;
    }

    // Finding and counting.
    if (name == "CountUnitsNearPoint") {
        auto at = pathPoint(args.text(0), args.integer(4));
        if (!at)
            return 0u;
        uint32_t n = 0;
        for (size_t i = 0; i < units.size(); ++i)
            n += counted(i, args.integer(2), args.text(3)) && across(_ships[i].at, *at) <= args.real(1);
        return n;
    }
    if (name == "CountVisibleUnits") {
        // The one seeing first (0x4360b0).
        uint32_t n = 0;
        for (size_t i = 0; i < units.size(); ++i)
            n += counted(i, -1, args.text(3)) &&
                 (args.integer(1) < 0 || (args.flag(2) ? perceived(i) : units[i].slot) == args.integer(1)) &&
                 seenBy(i, args.integer(0));
        return n;
    }
    if (name == "CountVisibleUnitsNearObject") {
        // Seen by the unit's own player (0x4361d0).
        auto unit = unitOfHandle(args.integer(0));
        if (!unit)
            return 0u;
        uint32_t n = 0;
        for (size_t i = 0; i < units.size(); ++i)
            n += counted(i, -1, args.text(4)) &&
                 (args.integer(2) < 0 || (args.flag(3) ? perceived(i) : units[i].slot) == args.integer(2)) &&
                 seenBy(i, units[*unit].slot) && across(_ships[i].at, _ships[*unit].at) <= args.real(1);
        return n;
    }
    if (name == "IsVisibleToTeam") {
        auto unit = unitOfHandle(args.integer(0));
        return unit && seenBy(*unit, args.integer(1)) ? 1u : 0u;
    }
    if (name == "GetNearestObjectNearPosition" || name == "GetNearestObjectNearMe") {
        // The nearest across the plane, units and the map's objects, by
        // the tests asked; a radius under 0 is no limit; ties to the later
        // (0x435d50, 0x435ee0).
        const bool me = name == "GetNearestObjectNearMe";
        gfx::Vec3 from{};
        int32_t exclude = 0;
        if (me) {
            auto at = placeOfHandle(args.integer(0));
            if (!at)
                return 0u;
            from = *at;
            exclude = args.integer(0);
        } else {
            for (uint32_t k = 0; k < 3; ++k)
                from[k] = std::bit_cast<float>(args.cpu.read32(args.word(0) + 4 * k));
            exclude = args.integer(6);
        }
        const float radius = args.real(1);
        const int32_t player = args.integer(2);
        const std::string odf = args.text(3);
        const int32_t seer = args.integer(4);
        const bool looks = args.flag(5);
        int32_t best = 0;
        float bestDistance = std::numeric_limits<float>::max();
        auto consider = [&](int32_t handle, const gfx::Vec3 &at) {
            const float d = across(at, from);
            if ((radius < 0 || d <= radius) && d <= bestDistance)
                best = handle, bestDistance = d;
        };
        for (size_t i = 0; i < units.size(); ++i) {
            if (_dead[i] || handleOfUnit(i) == exclude || _vitals[i].derelict() ||
                (player >= 0 && (units[i].slot != player || (looks && perceived(i) != player))) ||
                (!odf.empty() && !text::equalsIgnoreCase(units[i].odf, odf)) || (seer >= 0 && !seenBy(i, seer)))
                continue;
            consider(handleOfUnit(i), _ships[i].at);
        }
        if (player < 0)
            for (size_t k = 0; k < _mapObjects.size() && k < _mapObjectOdfs.size(); ++k)
                if (odf.empty() || text::equalsIgnoreCase(_mapObjectOdfs[k], odf))
                    if (kObjectHandles + int32_t(k) != exclude &&
                        std::none_of(units.begin(), units.end(),
                                     [k](const MapScene::Unit &u) { return u.object == k; }))
                        consider(kObjectHandles + int32_t(k), _mapObjects[k].second);
        return uint32_t(best);
    }
    if (name == "GetTranswarpExitWormhole") {
        // The conduit's far end, at the point it was opened to; none shut (0x4663c0).
        auto gate = unitOfHandle(args.integer(0));
        auto it = gate ? _conduits.find(*gate) : _conduits.end();
        return it == _conduits.end() ? 0u : uint32_t(handleOfUnit(it->second.far));
    }
    if (name == "GetNearestTranswarpGate") {
        // The nearest transwarp gate across the plane, anyone's (0x436600).
        auto unit = unitOfHandle(args.integer(0));
        if (!unit)
            return 0u;
        int32_t best = 0;
        float bestDistance = std::numeric_limits<float>::max();
        for (size_t i = 0; i < units.size(); ++i) {
            if (i == *unit || _dead[i])
                continue;
            Odf def;
            if (def.load(units[i].odf + ".odf", odfLoader()) || def.number("isTranswarpGate") == 0)
                continue;
            const float d = across(_ships[i].at, _ships[*unit].at);
            if (d < bestDistance)
                best = handleOfUnit(i), bestDistance = d;
        }
        return uint32_t(best);
    }

    // The people aboard ships (0x438e00 on).
    if (name == "CreateSpecialFlag") {
        auto unit = unitOfHandle(args.integer(0));
        if (!unit)
            return 0u;
        SpecialFlag flag;
        flag.name = args.text(1);
        flag.holder = int(*unit);
        _flags[_nextFlag] = flag;
        return uint32_t(_nextFlag++);
    }
    if (name == "TransferFlag") {
        // Only one carried already moves; the restrictions aren't asked (0x439060).
        auto it = _flags.find(args.integer(0));
        auto to = unitOfHandle(args.integer(1));
        if (it != _flags.end() && it->second.holder >= 0 && to)
            it->second.holder = int(*to);
        return 0u;
    }
    if (name == "RestrictSpecialFlag") {
        auto it = _flags.find(args.integer(0));
        if (it == _flags.end())
            return 0u;
        it->second.restrictions |= args.word(1);
        if (args.kinds.size() == 3 && args.kinds[2] == 's')
            it->second.names.push_back(args.text(2));
        else if (args.kinds.size() == 3)
            it->second.handles.push_back(args.integer(2));
        return 0u;
    }
    if (name == "ClearRestrictions") {
        auto it = _flags.find(args.integer(0));
        if (it != _flags.end()) {
            it->second.restrictions = 0;
            it->second.names.clear();
            it->second.handles.clear();
        }
        return 0u;
    }
    if (name == "GetLocationOfFlag" || name == "GetRealTeamOfFlag" || name == "GetPercievedTeamOfFlag") {
        // Lost with its carrier once that's gone, not while it explodes
        // (0x5597d0).
        auto it = _flags.find(args.integer(0));
        const int holder = it == _flags.end() ? -1 : it->second.holder;
        if (holder >= 0 && _dead[size_t(holder)] && !exploding(size_t(holder))) {
            _flags.erase(it);
            return name == "GetLocationOfFlag" ? 0u : uint32_t(-1);
        }
        const bool held = holder >= 0;
        if (name == "GetLocationOfFlag")
            return held ? uint32_t(handleOfUnit(size_t(holder))) : 0u;
        if (!held)
            return uint32_t(-1);
        return uint32_t(name == "GetRealTeamOfFlag" ? units[size_t(holder)].slot : perceived(size_t(holder)));
    }

    // The world.
    if (name == "PauseSimulation" || name == "UnpauseSimulation") {
        _paused = name == "PauseSimulation";
        return 0u;
    }
    if (name == "CenterCamera") {
        // On the path's point, or the map's middle without one (0x4372f0).
        const BznMap &map = _scene.map();
        gfx::Vec3 at{(map.area[0] + map.area[1]) / 2, 0, (map.area[4] + map.area[5]) / 2};
        auto it = _paths.find(args.text(0));
        if (it != _paths.end() && args.integer(1) >= 0 && size_t(args.integer(1)) < it->second.size())
            at = it->second[size_t(args.integer(1))];
        _overview.target[0] = at[0];
        _overview.target[2] = at[2];
        return 0u;
    }
    if (name == "SetWormholeTeam") {
        if (auto hole = wormholeOfHandle(args.integer(0)))
            _wormholes[*hole].team = args.integer(1);
        return 0u;
    }
    if (name == "Starfield_Load_Background_Geometry") {
        // The sky's model swapped for the one named (0x5a9700).
        _scene.setBackground(args.text(0));
        return 0u;
    }
    if (name == "AddTransporterEffect" || name == "RemoveBillboardEffect") {
        // The transporter's glow over it till taken off (0x4380f0, 0x438130).
        if (auto unit = unitOfHandle(args.integer(0))) {
            if (name == "AddTransporterEffect")
                _billboards.insert(*unit);
            else
                _billboards.erase(*unit);
        }
        return 0u;
    }
    if (name == "StartCredits") {
        // Credits2.txt's pages over play, round and round (0x4391e0).
        _credits = std::make_unique<CreditsScreen>(_files);
        if (_credits->start(_renderer, _last, true))
            _credits.reset();
        return 0u;
    }
    if (name == "EndCredits") {
        _credits.reset();
        return 0u;
    }
    return std::nullopt;
}

} // namespace reluva::storm3d
