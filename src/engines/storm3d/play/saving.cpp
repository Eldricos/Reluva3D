// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A mission saved and loaded: Reluva's own form, not the program's (see
// docs/engines/storm3d/games/armada/systems/saved-games.md). The units
// are made again as they were, in their order, so their handles stay;
// then what they and the players are doing is put back; the scripts are
// started afresh and given their variables back through their own load
// functions, as the program does.

#include "engines/storm3d/play/mission_view.h"

#include "common/text.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <tuple>
#include <type_traits>

namespace reluva::storm3d {

namespace {

// What a save of this form says it is, and its layout's version.
constexpr uint32_t kMagic = 0x53554c52; // "RLUS"
constexpr uint32_t kVersion = 31;
// The oldest still read: 31, the first with the moves a formation's
// ships were sent on.
constexpr uint32_t kOldest = 31;

// The same code writes and reads: `reading` picks which.
class Archive {
public:
    Archive(std::vector<uint8_t> &data, bool reading) : _data(data), _reading(reading) {}
    bool reading() const { return _reading; }
    bool failed() const { return _failed; }
    void bytes(void *p, size_t n) {
        if (!_reading) {
            const auto *b = static_cast<const uint8_t *>(p);
            _data.insert(_data.end(), b, b + n);
            return;
        }
        if (_failed || _at + n > _data.size()) {
            _failed = true;
            std::memset(p, 0, n);
            return;
        }
        std::memcpy(p, _data.data() + _at, n);
        _at += n;
    }

private:
    std::vector<uint8_t> &_data;
    bool _reading;
    bool _failed = false;
    size_t _at = 0;
};

} // namespace

struct Saver {
    // Plain values, and structures of them alone, as their bytes.
    template<class T>
        requires std::is_trivially_copyable_v<T>
    static void io(Archive &a, T &value) {
        a.bytes(&value, sizeof value);
    }
    static void io(Archive &a, std::string &s) {
        uint32_t n = uint32_t(s.size());
        io(a, n);
        if (a.reading())
            s.assign(a.failed() ? 0 : n, '\0');
        if (n && !s.empty())
            a.bytes(s.data(), n);
    }
    static void io(Archive &a, std::vector<bool> &v) {
        uint32_t n = uint32_t(v.size());
        io(a, n);
        if (a.reading())
            v.assign(a.failed() ? 0 : n, false);
        for (size_t i = 0; i < v.size(); ++i) {
            bool b = v[i];
            io(a, b);
            v[i] = b;
        }
    }
    template<class T>
        requires(!std::is_trivially_copyable_v<std::vector<T>>)
    static void io(Archive &a, std::vector<T> &v) {
        uint32_t n = uint32_t(v.size());
        io(a, n);
        if (a.reading())
            v.assign(a.failed() ? 0 : n, T{});
        for (T &x : v)
            io(a, x);
    }
    template<class T>
        requires(!std::is_trivially_copyable_v<std::optional<T>>)
    static void io(Archive &a, std::optional<T> &o) {
        bool has = o.has_value();
        io(a, has);
        if (a.reading() && has)
            o.emplace();
        else if (a.reading())
            o.reset();
        if (has)
            io(a, *o);
    }
    template<class K, class V>
    static void io(Archive &a, std::map<K, V> &m) {
        uint32_t n = uint32_t(m.size());
        io(a, n);
        if (!a.reading()) {
            for (auto &[key, value] : m) {
                K k = key;
                io(a, k);
                io(a, value);
            }
            return;
        }
        m.clear();
        for (uint32_t i = 0; i < n && !a.failed(); ++i) {
            K k{};
            V v{};
            io(a, k);
            io(a, v);
            m.emplace(std::move(k), std::move(v));
        }
    }
    template<class T>
    static void io(Archive &a, std::set<T> &s) {
        uint32_t n = uint32_t(s.size());
        io(a, n);
        if (!a.reading()) {
            for (const T &x : s) {
                T copy = x;
                io(a, copy);
            }
            return;
        }
        s.clear();
        for (uint32_t i = 0; i < n && !a.failed(); ++i) {
            T x{};
            io(a, x);
            s.insert(std::move(x));
        }
    }
    template<class A, class B>
        requires(!std::is_trivially_copyable_v<std::pair<A, B>>)
    static void io(Archive &a, std::pair<A, B> &p) {
        io(a, p.first);
        io(a, p.second);
    }
    template<class... T>
        requires(!std::is_trivially_copyable_v<std::tuple<T...>>)
    static void io(Archive &a, std::tuple<T...> &t) {
        std::apply([&a](auto &...x) { (io(a, x), ...); }, t);
    }

    // The structures with words or lists in them, field by field.
    static void io(Archive &a, Movement::Ship &s) {
        io(a, s.at), io(a, s.heading), io(a, s.speed), io(a, s.goal), io(a, s.route), io(a, s.waiting);
        io(a, s.avoiding), io(a, s.most), io(a, s.facing), io(a, s.turning), io(a, s.bank), io(a, s.banking);
        io(a, s.undocking), io(a, s.sliding), io(a, s.slide);
        io(a, s.leader), io(a, s.ledTo), io(a, s.moves), io(a, s.ledAt);
    }
    static void io(Archive &a, Combat::Weapon &w) {
        io(a, w.range), io(a, w.delay), io(a, w.damage), io(a, w.variance), io(a, w.speed), io(a, w.sprite);
        io(a, w.hitChance), io(a, w.shooterModifier), io(a, w.targetModifier), io(a, w.shieldCrew);
        io(a, w.hullCrew), io(a, w.threshold), io(a, w.glow), io(a, w.ready), io(a, w.hardpoints);
    }
    static void io(Archive &a, Combat::Special &s) {
        io(a, s.weapon), io(a, s.kind), io(a, s.ordnance), io(a, s.button), io(a, s.research), io(a, s.model);
        io(a, s.sprite), io(a, s.range), io(a, s.delay), io(a, s.energy), io(a, s.damage), io(a, s.variance);
        io(a, s.speed), io(a, s.accel), io(a, s.detect), io(a, s.life), io(a, s.needTarget), io(a, s.radius);
        io(a, s.timer), io(a, s.modifier), io(a, s.maxTargets), io(a, s.crew), io(a, s.ready), io(a, s.values);
    }
    static void io(Archive &a, Combat::Shot &s) {
        io(a, s.target), io(a, s.at), io(a, s.speed), io(a, s.damage), io(a, s.sprite), io(a, s.from);
        io(a, s.slot), io(a, s.crew), io(a, s.miss), io(a, s.shooter), io(a, s.glow);
        io(a, s.point), io(a, s.blast), io(a, s.blastRadius);
    }
    static void io(Archive &a, MissionView::Order &o) {
        io(a, o.item), io(a, o.time), io(a, o.elapsed), io(a, o.dilithium), io(a, o.crew), io(a, o.officers),
            io(a, o.paid), io(a, o.unpaid);
    }
    static void io(Archive &a, MissionView::Belt &b) {
        io(a, b.object), io(a, b.name), io(a, b.path), io(a, b.offset), io(a, b.closest), io(a, b.time);
        io(a, b.speed);
    }
    static void io(Archive &a, MissionView::Site &s) {
        io(a, s.builder), io(a, s.at), io(a, s.order), io(a, s.started), io(a, s.footprint);
    }
    static void io(Archive &a, MissionView::Mine &m) {
        io(a, m.at), io(a, m.slot), io(a, m.special), io(a, m.left), io(a, m.prey), io(a, m.facing);
    }
    static void io(Archive &a, MissionView::Hold &h) {
        io(a, h.unit), io(a, h.target), io(a, h.until), io(a, h.cost), io(a, h.range), io(a, h.kind);
        io(a, h.rate), io(a, h.offset), io(a, h.pull), io(a, h.boardAt), io(a, h.boardEvery), io(a, h.boardSize);
    }
    static void io(Archive &a, MissionView::Field &f) {
        io(a, f.kind), io(a, f.at), io(a, f.slot), io(a, f.began), io(a, f.until), io(a, f.radius);
        io(a, f.grow), io(a, f.damage), io(a, f.hit), io(a, f.size), io(a, f.shape), io(a, f.variance);
        io(a, f.crew), io(a, f.next), io(a, f.every), io(a, f.most);
    }
    static void io(Archive &a, MissionView::Player &p) {
        io(a, p.slot), io(a, p.race), io(a, p.colour), io(a, p.human), io(a, p.stances), io(a, p.team);
        io(a, p.name), io(a, p.side);
    }
    static void io(Archive &a, MissionView::OverlayText &t) {
        io(a, t.area), io(a, t.text), io(a, t.colour), io(a, t.title), io(a, t.fade), io(a, t.shown);
    }
    static void io(Archive &a, MissionView::SpecialFlag &f) {
        io(a, f.name), io(a, f.holder), io(a, f.restrictions), io(a, f.names), io(a, f.handles);
    }
    static void io(Archive &a, MissionView::Wormhole &w) {
        io(a, w.unit), io(a, w.object), io(a, w.partner), io(a, w.state), io(a, w.scale), io(a, w.closedScale);
        io(a, w.openScale), io(a, w.rate), io(a, w.speedRange), io(a, w.maxSpeed), io(a, w.openSound);
        io(a, w.closeSound), io(a, w.team), io(a, w.gone);
    }
    static void io(Archive &a, MissionView::Explosion &e) {
        io(a, e.model), io(a, e.at), io(a, e.began), io(a, e.shockDelay), io(a, e.shockRate), io(a, e.shockRadius);
        io(a, e.shockFade), io(a, e.shockRays), io(a, e.shockTexture), io(a, e.shockColour), io(a, e.damage);
        io(a, e.variance), io(a, e.crew), io(a, e.by), io(a, e.unit);
    }
    static void io(Archive &a, MissionView::ScriptOrder &o) {
        io(a, o.kind), io(a, o.path), io(a, o.next), io(a, o.target), io(a, o.hostile), io(a, o.point);
        io(a, o.atPoint), io(a, o.byComputer), io(a, o.found);
    }
    static void io(Archive &a, MissionView::SpecialOrder &o) { io(a, o.weapon), io(a, o.target); }
    static void io(Archive &a, MissionView::Search &s) { io(a, s.point), io(a, s.lastAt), io(a, s.stillSince); }
    static void io(Archive &a, ComputerPlayer::Element &e) { io(a, e.type), io(a, e.count), io(a, e.base); }
    static void io(Archive &a, Strategy::Bid &b) { io(a, b.squad), io(a, b.goal), io(a, b.utility), io(a, b.ships); }
    static void io(Archive &a, Strategy::Scheduler &s) {
        io(a, s.squads), io(a, s.goals), io(a, s.bids), io(a, s.committed), io(a, s.taken), io(a, s.barred);
        io(a, s.squadIds), io(a, s.nextSquad), io(a, s.paired), io(a, s.pending);
    }
    static void io(Archive &a, MissionView::Computer &c) {
        io(a, c.slot), io(a, c.race), io(a, c.stances), io(a, c.stance), io(a, c.list), io(a, c.bank);
        io(a, c.crewCarry), io(a, c.personality), io(a, c.personalityFile), io(a, c.explored), io(a, c.scheduler),
            io(a, c.escortFrom);
        io(a, c.fighting), io(a, c.explorers), io(a, c.specialsIn);
        io(a, c.bases), io(a, c.baseMoons), io(a, c.lastBase), io(a, c.offLimits);
    }

    // The units as they were made: what, whose, where.
    struct Made {
        std::string odf;
        int slot = 0;
        std::optional<gfx::Vec3> colour;
        gfx::Vec3 at{};
        float heading = 0;
    };
    static void io(Archive &a, Made &m) { io(a, m.odf), io(a, m.slot), io(a, m.colour), io(a, m.at), io(a, m.heading); }

    // What changes in play, in one order for writing and reading. Left
    // out: what's only drawn (shots' glows, debris), and the
    // interface's state but the camera and the selection.
    static void state(Archive &a, MissionView &v) {
        io(a, v._last), io(a, v._overview), io(a, v._resources), io(a, v._crewCarry), io(a, v._selection);
        io(a, v._queues), io(a, v._footprints), io(a, v._freighters), io(a, v._sites);
        io(a, v._physics), io(a, v._ships), io(a, v._vitals), io(a, v._weapons), io(a, v._targets);
        io(a, v._specials), io(a, v._researched), io(a, v._podsAt), io(a, v._mines), io(a, v._cloaked);
        io(a, v._cloakedWith), io(a, v._selfDestructAt), io(a, v._effects);
        io(a, v._fields), io(a, v._running), io(a, v._expiresAt), io(a, v._takenOver), io(a, v._spies);
        io(a, v._transportTo), io(a, v._nextParty), io(a, v._parties), io(a, v._repairingAt);
        io(a, v._recrewing), io(a, v._poolCarry), io(a, v._holds), io(a, v._chasing), io(a, v._dead);
        io(a, v._shots), io(a, v._players), io(a, v._tallies), io(a, v._surrendered), io(a, v._settledAt);
        io(a, v._scripted), io(a, v._picked), io(a, v._gotoObjects), io(a, v._alerts), io(a, v._avoiding),
            io(a, v._markers);
        io(a, v._flags), io(a, v._nextFlag), io(a, v._relations), io(a, v._allyAttacks), io(a, v._perceived);
        io(a, v._hitAt), io(a, v._explodedAt), io(a, v._scriptOrders), io(a, v._searching), io(a, v._loopPaths),
            io(a, v._teamsOff), io(a, v._scriptPasses), io(a, v._atWillSides), io(a, v._wormholeTravel);
        io(a, v._paused), io(a, v._cannotDie), io(a, v._missionEnd), io(a, v._overlayTexts);
        io(a, v._nextOverlayText), io(a, v._objectives), io(a, v._objectivesFile), io(a, v._objectivesShown),
            io(a, v._gridShown);
        io(a, v._warpSpeeds), io(a, v._roll), io(a, v._conduits), io(a, v._jumps), io(a, v._wormholes);
        io(a, v._waitingWormhole), io(a, v._boundFor), io(a, v._onward), io(a, v._passages), io(a, v._decommissioning);
        io(a, v._billboards), io(a, v._stanceClock), io(a, v._aiTicks), io(a, v._aiCarry), io(a, v._seenSteps),
            io(a, v._enemyStations), io(a, v._computers), io(a, v._mapObjects);
        io(a, v._nextVoice), io(a, v._jukebox), io(a, v._lastTrack), io(a, v._trackRoll);
        io(a, v._moonsLeft), io(a, v._saidAt), io(a, v._launching), io(a, v._launchOut), io(a, v._specialOrders),
            io(a, v._belts);
        io(a, v._triggered);
        // The explosions for their shockwaves, which do damage.
        io(a, v._explosions);
        io(a, v._paces), io(a, v._going);
    }
};

Error MissionView::save(std::vector<uint8_t> &data) {
    if (!canSave())
        return Error::fail("a mission can be saved only in a campaign, out of a cut scene");
    data.clear();
    Archive a(data, false);
    uint32_t magic = kMagic;
    uint32_t version = kVersion;
    Saver::io(a, magic);
    Saver::io(a, version);
    Saver::io(a, _map);
    Saver::io(a, _slot);
    std::vector<Saver::Made> made;
    for (const MapScene::Unit &u : _scene.units())
        made.push_back({u.odf, u.slot, u.colour, u.at, u.heading});
    Saver::io(a, made);
    Saver::state(a, *this);
    std::vector<uint8_t> values;
    if (Error e = _missionScripts->saveValues(values))
        return e;
    Saver::io(a, values);
    float clock = _missionScripts->clock();
    Saver::io(a, clock);
    return Error::success();
}

Error MissionView::load(gfx::Renderer3D *renderer, const std::vector<uint8_t> &data, uint64_t millis) {
    std::vector<uint8_t> copy = data;
    Archive a(copy, true);
    uint32_t magic = 0;
    uint32_t version = 0;
    Saver::io(a, magic);
    Saver::io(a, version);
    if (a.failed() || magic != kMagic || version < kOldest || version > kVersion)
        return Error::fail("not a saved game of Reluva's, or one of another version");
    std::string map;
    int slot = 1;
    std::vector<Saver::Made> made;
    Saver::io(a, map);
    Saver::io(a, slot);
    Saver::io(a, made);
    if (a.failed())
        return Error::fail("the saved game is cut short");
    // The mission started afresh, its scripts with it; then the units made
    // since, in their order, so each keeps its handle.
    if (Error e = start(renderer, map, slot, -1, millis))
        return e;
    if (_scene.units().size() > made.size())
        return Error::fail("the saved game has fewer units than its map");
    for (size_t i = _scene.units().size(); i < made.size(); ++i) {
        MapScene::Unit owner;
        owner.slot = made[i].slot;
        owner.colour = made[i].colour;
        auto unit = addShip(made[i].odf, made[i].at, made[i].heading, owner);
        if (!unit || *unit != i)
            return Error::fail("the saved game's " + made[i].odf + " can't be made again");
    }
    // A weapon's blast is its definition's, read again, not the save's.
    const std::vector<std::vector<Combat::Weapon>> fresh = _weapons;
    Saver::state(a, *this);
    for (size_t i = 0; i < fresh.size() && i < _weapons.size(); ++i)
        for (size_t k = 0; k < fresh[i].size() && k < _weapons[i].size(); ++k) {
            _weapons[i][k].blast = fresh[i][k].blast;
            _weapons[i][k].blastRadius = fresh[i][k].blastRadius;
        }
    std::vector<uint8_t> values;
    float clock = 0;
    Saver::io(a, values);
    Saver::io(a, clock);
    if (a.failed())
        return Error::fail("the saved game is cut short");
    // The scene as they are: whose, where, gone, cloaked, a gate's size;
    // the map's objects where they were moved to.
    for (size_t i = 0; i < made.size(); ++i) {
        if (_scene.units()[i].slot != made[i].slot || _scene.units()[i].colour != made[i].colour)
            _scene.setOwner(i, made[i].slot, made[i].colour);
        if (_dead[i]) {
            // Saved before a dead station's cells were freed.
            freeCells(i);
            _scene.hideUnit(i);
            continue;
        }
        const gfx::Vec3 at = i < _ships.size() ? _ships[i].at : made[i].at;
        _scene.moveUnit(i, at, i < _ships.size() ? _ships[i].heading : made[i].heading);
        if (_cloaked[i])
            _scene.setCloaked(i, !revealed(i, _slot));
    }
    for (const Wormhole &w : _wormholes)
        if (w.unit && !w.gone)
            _scene.scaleUnit(*w.unit, w.scale);
    for (size_t k = 0; k < _mapObjects.size() && k < _scene.map().objects.size(); ++k)
        if (_scene.map().objects[k].position != _mapObjects[k].second)
            _scene.moveObject(k, _mapObjects[k].second);
    _mapIcons = mapIconsOf(_scene.map(), odfLoader());
    if (Error e = _missionScripts->loadValues(values, clock))
        return e;
    if (_jukebox)
        playMusic();
    // The game's clock carried on from where it was saved.
    _millisOffset = int64_t(_last) - int64_t(millis);
    return Error::success();
}

Error MissionView::loadProgram(gfx::Renderer3D *renderer, const ProgramSave &save, const std::string &map,
                               uint64_t millis) {
    if (Error e = start(renderer, map, 1, -1, millis))
        return e;
    // Each unit the map made by the handle it was saved under: a map's
    // objects keep theirs in the program's saves.
    std::map<uint32_t, size_t> byHandle;
    for (size_t i = 0; i < _scene.units().size(); ++i)
        if (const auto object = _scene.units()[i].object; object && *object < _scene.map().objects.size())
            byHandle[_scene.map().objects[*object].handle] = i;
    std::set<size_t> kept;
    std::map<uint32_t, size_t> byAddress; // a saved unit's address, what its process names it by
    // A side's colour as the campaign gave it, from its record.
    auto colourOf = [this](int slot) -> std::optional<gfx::Vec3> {
        auto c = _teamColours.find(slot);
        return c == _teamColours.end() ? std::nullopt : std::optional<gfx::Vec3>(c->second);
    };
    std::set<uint32_t> mapObjects; // the map's scenery, a wormhole among it (Vendetta's)
    for (const BznMap::Object &o : _scene.map().objects)
        mapObjects.insert(o.handle);
    for (const ProgramSave::Object &o : save.objects) {
        // A wormhole a script made (Assimilation's) is no craft, but made
        // again all the same.
        const bool wormhole = o.classLabel == "wormhole_obj" && !mapObjects.count(o.head.handle);
        // A pod made in play goes back on its station, below.
        const bool pod = o.classLabel == "pod" && !byHandle.count(o.head.handle);
        if ((!o.craft && !wormhole) || pod)
            continue;
        const gfx::Vec3 at{o.head.position[0], o.head.position[1], o.head.position[2]};
        // Its heading from its matrix's front row.
        const float heading = std::atan2(o.head.transform[6], o.head.transform[8]);
        size_t unit = 0;
        if (auto known = byHandle.find(o.head.handle); known != byHandle.end()) {
            unit = known->second;
            if (_scene.units()[unit].slot != o.head.team)
                _scene.setOwner(unit, o.head.team, colourOf(o.head.team));
        } else {
            // Made since the mission began.
            MapScene::Unit owner;
            owner.slot = o.head.team;
            owner.colour = colourOf(o.head.team);
            auto made = addShip(o.head.odf, at, heading, owner);
            if (!made)
                continue;
            unit = *made;
            byHandle[o.head.handle] = unit;
        }
        kept.insert(unit);
        if (wormhole)
            continue;
        byAddress[o.address] = unit;
        if (o.specialForces)
            _scripted.insert(unit);
        else
            _scripted.erase(unit);
        // craftSpeedState counts the other way: 0 at warp, 2 stopped.
        if (unit < _paces.size() && o.speedState >= 0 && o.speedState <= 2)
            _paces[unit] = Combat::Pace(2 - o.speedState);
        if (unit < _ships.size()) {
            _ships[unit].at = at;
            _ships[unit].heading = heading;
            _ships[unit].goal.reset();
            _ships[unit].route.clear();
            // Under way at its saved pace, along its heading: Federation
            // 2's last Son'a, from 0, fell 45 behind the original's.
            _ships[unit].speed = o.velocity[0] * std::sin(heading) + o.velocity[2] * std::cos(heading);
        }
        _scene.moveUnit(unit, at, heading);
        Combat::Vitals &v = _vitals[unit];
        v.shields = o.health;
        v.maxShields = std::max(v.maxShields, o.maxHealth);
        v.energy = o.energy;
        v.crew = o.crew;
        // The systems in the program's order, which is Reluva's.
        for (size_t s = 0; s < Combat::kSystems; ++s) {
            v.systems[s].hitPoints = std::min(v.systems[s].maxHitPoints, float(o.systems[s]));
            v.systems[s].down = v.systems[s].maxHitPoints > 0 && v.systems[s].hitPoints < v.systems[s].maxHitPoints &&
                                v.systems[s].hitPoints <= 0;
        }
    }
    // Each pod on its station's pod node, the one the station names it at.
    std::map<uint32_t, const ProgramSave::Object *> podAt;
    for (const ProgramSave::Object &o : save.objects)
        if (o.classLabel == "pod")
            podAt[o.address] = &o;
    for (const ProgramSave::Object &o : save.objects) {
        const auto station = byAddress.find(o.address);
        Odf def;
        if (o.pods.empty() || station == byAddress.end() ||
            def.load(_scene.units()[station->second].odf + ".odf", odfLoader()))
            continue;
        const std::vector<std::string> nodes = def.strings("podHardpoints");
        std::vector<std::string> &pods = _podsAt[station->second];
        for (const uint32_t address : o.pods) {
            const auto pod = podAt.find(address);
            if (address == 0 || pod == podAt.end() || pods.size() >= nodes.size() ||
                !_scene.attachTo(station->second, nodes[pods.size()], pod->second->head.odf))
                break;
            pods.push_back(pod->second->head.odf);
        }
    }
    // A pod gives its side its research: without, Assimilation's special
    // ship fired none of its weapons.
    for (const ProgramSave::Object &o : save.objects) {
        Odf def;
        if (o.classLabel == "pod" && !def.load(o.head.odf + ".odf", odfLoader()))
            _researched[o.head.team].insert(Combat::researchKeyOf(def.string("tooltip")));
    }
    // The belts' asteroid fields, along their paths as they were.
    for (const ProgramSave::Object &o : save.objects)
        for (Belt &b : _belts)
            if (!o.beltPath.empty() && b.object < _scene.map().objects.size() &&
                _scene.map().objects[b.object].handle == o.head.handle) {
                b.offset = {o.beltOffset[0], o.beltOffset[1], o.beltOffset[2]};
                b.time = o.beltTime;
            }
    // The map's craft not in the save are gone, a turret among them: of
    // the sensor's class and crewless. Without, A Line in the Sand's 14
    // turrets at 750.5 came back 39.
    for (size_t i = 0; i < _scene.units().size() && i < _dead.size(); ++i)
        if (!kept.count(i) && _scene.units()[i].object && i < _vitals.size() &&
            (_vitals[i].maxCrew > 0 || (i < _classes.size() && _classes[i] == "sensor"))) {
            _dead[i] = true;
            _scene.hideUnit(i);
            forget(i);
        }
    // The players' counters: the player's in slot 1, the computers' in theirs.
    for (size_t slot = 0; slot < save.players.size(); ++slot) {
        const ProgramSave::Player &p = save.players[slot];
        Hud::Resources *bank = bankOf(int(slot));
        if (!bank)
            continue;
        bank->dilithium = int(p.dilithium);
        bank->crew = int(p.crew);
        bank->maxOfficers = p.officers;
    }
    for (size_t slot = 0; slot < save.players.size(); ++slot)
        for (size_t other = 0; other < save.players[slot].relations.size(); ++other)
            _relations[{int(slot), int(other)}] = save.players[slot].relations[other];
    // The computer players: a personality's file laid over each, and on or
    // off as they were.
    for (const ProgramSave::Computer &saved : save.computers) {
        auto c =
            std::find_if(_computers.begin(), _computers.end(), [&](const Computer &x) { return x.slot == saved.team; });
        if (c == _computers.end())
            continue;
        if (!saved.personality.empty() && saved.personality != "NO AIP YET!") {
            c->personality = Strategy::personalityOf(saved.personality, aiLoader(), c->personality);
            c->personalityFile = saved.personality;
            // Its build list too, as AI_Team_Load_AIP takes it.
            std::vector<ComputerPlayer::Element> list = ComputerPlayer::buildListOf(saved.personality, aiLoader());
            if (!list.empty())
                c->list = std::move(list);
        }
        if (saved.enabled)
            _teamsOff.erase(c->slot);
        else
            _teamsOff.insert(c->slot);
    }
    // What each station was building: the one under way paid for, its
    // buildDoneTime the seconds still to go, the rest waiting *(inferred:
    // the list is the ones after it; no save with a queue has been read)*.
    // A Line in the Sand's yard's Scimitar had 129.85 at 695.9, 75.23 at
    // 750.5 and 20.62 at 805.1.
    std::map<uint32_t, const ProgramSave::Object *> objectAt;
    for (const ProgramSave::Object &o : save.objects)
        objectAt[o.address] = &o;
    for (const ProgramSave::Object &o : save.objects) {
        auto unit = byAddress.find(o.address);
        if (unit == byAddress.end() || o.classLabel == "constructionrig" || (o.building.empty() && o.queued.empty()))
            continue;
        std::vector<Order> &queue = _queues[unit->second];
        queue.clear();
        if (!o.building.empty()) {
            Order now = orderOf(o.building, odfLoader());
            now.paid = true;
            now.elapsed = std::clamp(now.time - double(o.buildDone), 0.0, now.time);
            queue.push_back(now);
        }
        for (const std::string &item : o.queued)
            if (queue.size() < kMostQueued)
                queue.push_back(orderOf(item, odfLoader()));
    }
    // What each unit was doing, from its AI process (0x424ea0): its alert,
    // where it was going or what it was attacking, its mining, its station
    // to build, its repair.
    for (const ProgramSave::Process &p : save.processList) {
        auto unit = byAddress.find(p.owner);
        if (unit == byAddress.end())
            continue;
        const size_t i = unit->second;
        const ProgramSave::Object *object = objectAt.count(p.owner) ? objectAt[p.owner] : nullptr;
        auto unitOf = [&](int32_t handle) -> std::optional<size_t> {
            auto known = byHandle.find(uint32_t(handle));
            return handle == 0 || known == byHandle.end() ? std::nullopt : std::optional<size_t>(known->second);
        };
        setAlert(i, p.alert == 0 ? kRedAlert : p.alert == 1 ? kYellowAlert : kGreenAlert);
        // One gone stays as the program's handle, which is no unit's here
        // but still matches another's going to it.
        if (p.gotoObject != 0) {
            auto going = byHandle.find(uint32_t(p.gotoObject));
            _gotoObjects[i] = going != byHandle.end() ? handleOfUnit(going->second) : p.gotoObject;
        }
        if (i >= _ships.size() || !_physics[i])
            continue;
        constexpr int32_t kGo = 3;
        constexpr int32_t kAttack = 5;
        constexpr int32_t kComputersAttack = 7;
        constexpr int32_t kWormholeLeg = 0x26;
        constexpr int32_t kWormholeLegToo = 0x27;
        if (p.command == kGo || p.command == kWormholeLeg || p.command == kWormholeLegToo) {
            _ships[i].goal = gfx::Vec3{p.destination[0], p.destination[1], p.destination[2]};
            _ships[i].route.clear();
        } else if (p.command == kAttack || p.command == kComputersAttack) {
            auto target = byHandle.find(uint32_t(p.target));
            if (target != byHandle.end() && i < _targets.size())
                _targets[i] = int(target->second);
            constexpr int32_t kAtPoint = 1;
            if (p.argument == kAtPoint && target == byHandle.end()) {
                // On its way to a point: Federation 2's last Son'a,
                // sent at the base.
                ScriptOrder o;
                o.kind = p.command == kComputersAttack ? ScriptOrder::Kind::kHunt : ScriptOrder::Kind::kAttack;
                o.point = gfx::Vec3{p.destination[0], p.destination[1], p.destination[2]};
                o.byComputer = p.command == kComputersAttack;
                headFor(i, *o.point);
                _ships[i].waiting = Movement::kSetOff;
                _scriptOrders[i] = o;
            } else if (p.command == kComputersAttack) {
                // The computer's attack hunts on once its target's gone, and
                // bids for its side's special weapon: Reluva's AI_Attack.
                // Its player still sends it on: A Line in the Sand's Borg
                // cruisers, hunting at the moon's turret at 522.4, were
                // sent in formation at the yard to the west two seconds on.
                ScriptOrder o;
                o.kind = ScriptOrder::Kind::kHunt;
                o.byComputer = true;
                if (target != byHandle.end()) {
                    o.target = p.target;
                    o.hostile = hostile(_scene.units()[i].slot, _scene.units()[target->second].slot);
                }
                _scriptOrders[i] = o;
            } else if (_scripted.count(i)) {
                // A script's attack runs on past its target, on what the
                // alert takes: Federation 2's last Son'a at 608.7 had none.
                ScriptOrder o;
                o.kind = ScriptOrder::Kind::kAttack;
                if (target != byHandle.end()) {
                    o.target = p.target;
                    o.hostile = hostile(_scene.units()[i].slot, _scene.units()[target->second].slot);
                }
                _scriptOrders[i] = o;
            }
        }
        constexpr int32_t kDock = 8;
        constexpr int32_t kRepair = 0x13;
        constexpr int32_t kMine = 0x18;
        constexpr int32_t kBuild = 0x1c;
        // Docked or queued at a station: its mining's, or a repair's.
        const std::optional<size_t> dock = p.command == kDock ? unitOf(p.queueDestination) : std::nullopt;
        if (_classes[i] == "freighter" && (p.command == kMine || (p.command == kDock && p.returnTo == kMine))) {
            // Its station: the one it's queued at or was sent to, or else
            // its side's nearest mining station.
            std::optional<size_t> station = dock ? dock : object ? unitOf(object->station) : std::nullopt;
            const bool named = station.has_value();
            float nearest = std::numeric_limits<float>::max();
            for (size_t k = 0; k < _scene.units().size() && !named; ++k)
                if (_classes[k] == "mining" && !_dead[k] && _scene.units()[k].slot == _scene.units()[i].slot) {
                    const float d = std::hypot(_ships[k].at[0] - _ships[i].at[0], _ships[k].at[2] - _ships[i].at[2]);
                    if (d < nearest)
                        nearest = d, station = k;
                }
            if (station) {
                Freighter f{i, *station};
                f.cargo = object ? object->cargo : 0;
                // Where it is in its round is by its load: full, or near
                // its station with some, it's going back; with some,
                // mining; empty, off to its moon.
                constexpr float kHold = 150; // freight.odf's maxScrap
                const float near =
                    std::hypot(_ships[*station].at[0] - _ships[i].at[0], _ships[*station].at[2] - _ships[i].at[2]);
                if (f.cargo >= kHold || (f.cargo > 0 && near < 100)) {
                    f.state = Freighter::State::kToStation;
                    const gfx::Vec3 approach = dockOf(*station).second;
                    _ships[i].goal = gfx::Vec3{approach[0], _ships[i].at[1], approach[2]};
                } else if (f.cargo > 0) {
                    f.state = Freighter::State::kMining;
                }
                std::erase_if(_freighters, [i](const Freighter &x) { return x.unit == i; });
                _freighters.push_back(f);
            }
        } else if (p.command == kRepair || (dock && (_classes[*dock] == "shipyard" || _classes[*dock] == "starbase"))) {
            if (auto station = dock ? dock : repairStationFor(i)) {
                _repairingAt[i] = *station;
                _ships[i].goal = _scene.units()[*station].at;
            }
        } else if (p.command == kBuild && object && (!object->building.empty() || !object->queued.empty())) {
            // A construction ship's station: at its dropMat's place.
            const std::string item = object->building.empty() ? object->queued.front() : object->building;
            const gfx::Vec3 site{object->site[0], object->site[1], object->site[2]};
            if (auto footprint = footprintOf(item, site, 0)) {
                std::erase_if(_sites, [i](const Site &x) { return x.builder == i; });
                startSite(i, site, item, *footprint);
            }
        }
    }
    // The cells the player's team has seen (its bit, 0x444120): each of
    // Reluva's by its middle, in the program's grid of ScannerResolution
    // cells across the map's longer side, row 0 along its far edge.
    if (save.shroudResolution > 0 && !save.shroud.empty() && _slot >= 0 && _slot < 32) {
        const auto &area = _scene.map().area;
        const float cell = std::max(area[1] - area[0], area[5] - area[4]) / float(save.shroudResolution);
        const int across = int((area[1] - area[0]) / cell);
        const int down = int((area[5] - area[4]) / cell);
        _scene.seeWhere([&](const gfx::Vec3 &at) {
            const int column = int((at[0] - area[0]) / cell);
            const int row = int((area[5] - at[2]) / cell);
            if (column < 0 || row < 0 || column >= across || row >= down)
                return false;
            const size_t k = size_t(row) * size_t(across) + size_t(column);
            return k < save.shroud.size() && ((save.shroud[k] >> _slot) & 1) != 0;
        });
    }
    setDifficulty(save.difficulty);
    if (std::vector<uint8_t> text; !save.objectives.empty() && !_files.read(save.objectives, text)) {
        _objectives.assign(text.begin(), text.end());
        _objectivesFile = save.objectives;
    }
    // The scripts' values as their save functions wrote them, field after
    // field; a value that's a saved unit's handle is that unit's here
    // *(inferred: the program's handles have their top bit set, and no
    // other value seen does)*.
    // The map's other objects by theirs: Reluva's handles for them are
    // 0x100000 on, by their place in the map, as the scripts' calls use.
    std::map<uint32_t, uint32_t> handles;
    for (const auto &[theirs, unit] : byHandle)
        handles[theirs] = uint32_t(handleOfUnit(unit));
    for (size_t k = 0; k < _scene.map().objects.size(); ++k)
        handles.try_emplace(_scene.map().objects[k].handle, uint32_t(kObjectHandles) + uint32_t(k));
    std::vector<uint8_t> values;
    for (const BznMap::Field &f : save.scriptValues) {
        std::vector<uint8_t> data = f.data;
        if (f.type == BznMap::kInt)
            for (size_t k = 0; k + 4 <= data.size(); k += 4) {
                uint32_t w = 0;
                std::memcpy(&w, data.data() + k, 4);
                if (auto known = handles.find(w); (w & 0x80000000u) && known != handles.end())
                    std::memcpy(data.data() + k, &known->second, 4);
            }
        values.insert(values.end(), data.begin(), data.end());
    }
    if (_missionScripts)
        if (Error e = _missionScripts->loadValues(values, save.clock))
            return e;
    return Error::success();
}

Error MissionView::saveProgram(ProgramSave &save, int campaign, int mission) {
    if (!canSave())
        return Error::fail("a mission can be saved only in a campaign, out of a cut scene");
    const BznMap &map = _scene.map();
    save = ProgramSave{};
    // Both the map's name as saved in it, as the program's saves have them.
    save.map = map.name.empty() ? _map : map.name;
    save.terrain = save.map;
    save.area = map.area;
    save.light = {map.light[0], map.light[1], map.light[2]};
    save.background = map.background;
    save.campaign = campaign;
    save.mission = mission;
    save.clock = _missionScripts->clock();
    save.techTree = map.techTree;
    save.race = map.race;
    save.description = map.description;
    save.title = map.description;

    // Handles and addresses: a map's unit keeps its object's handle, as
    // the program's saves do; one made in play gets one of its own, the
    // top bit set as the program's are, in a slot no other has: the
    // program finds an object by its handle's low 15 bits, a slot in its
    // table (0x469030). The addresses only have to differ and be the same
    // wherever they're named.
    std::vector<std::optional<size_t>> unitOfObject(map.objects.size());
    for (size_t i = 0; i < _scene.units().size(); ++i)
        if (auto object = _scene.units()[i].object; object && *object < map.objects.size())
            unitOfObject[*object] = i;
    constexpr uint32_t kSlots = 0x7fff;
    std::set<uint32_t> slotsTaken;
    for (const BznMap::Object &o : map.objects)
        slotsTaken.insert(o.handle & kSlots);
    uint32_t freeSlot = 1;
    auto newHandle = [&] {
        while (slotsTaken.count(freeSlot))
            ++freeSlot;
        return 0x80400000u | freeSlot++;
    };
    std::map<size_t, uint32_t> made;
    for (size_t i = 0; i < _scene.units().size(); ++i)
        if (const auto object = _scene.units()[i].object; !object || *object >= map.objects.size())
            made[i] = newHandle();
    auto handleOf = [&](size_t unit) -> int32_t {
        const auto object = _scene.units()[unit].object;
        return int32_t(object && *object < map.objects.size() ? map.objects[*object].handle : made[unit]);
    };
    auto alive = [&](size_t unit) { return unit < _dead.size() && !_dead[unit]; };
    // A craft, with its AI process: one with a crew, or a sensor's class,
    // which a Borg turret is with none (To the Gates of Sto'Vo'Kor's).
    auto craft = [&](size_t unit) {
        return unit < _vitals.size() &&
               (_vitals[unit].maxCrew > 0 || (unit < _classes.size() && _classes[unit] == "sensor"));
    };
    auto placeOf = [&](size_t unit) { return unit < _ships.size() ? _ships[unit].at : _scene.units()[unit].at; };
    auto headingOf = [&](size_t unit) {
        return unit < _ships.size() ? _ships[unit].heading : _scene.units()[unit].heading;
    };
    constexpr uint32_t kObjectAddresses = 0x03000000;
    constexpr uint32_t kProcessAddresses = 0x05000000;
    constexpr uint32_t kPathAddresses = 0x06000000;
    save.missionAddress = 0x02000000;

    // The map's scenery as it was put, but for what its units became.
    for (size_t k = 0; k < map.objects.size(); ++k) {
        if (unitOfObject[k])
            continue;
        ProgramSave::Object o;
        o.head = map.objects[k];
        o.address = kObjectAddresses + 0x800 * uint32_t(save.objects.size());
        const bool light = text::equalsIgnoreCase(o.head.odf, "dlight");
        // A light's colour is its fields' 7th to 9th.
        if (const size_t at = o.head.firstField + 7; light && at + 3 <= map.fields.size())
            for (size_t c = 0; c < 3; ++c)
                if (map.fields[at + c].data.size() >= 4)
                    std::memcpy(&o.lightColour[c], map.fields[at + c].data.data(), 4);
        o.visible = o.seen = light ? 0 : 1u << std::clamp(o.head.team, 0, 31);
        // A belt's asteroid field where its belt has carried it.
        for (const Belt &b : _belts)
            if (b.object == k && k < _mapObjects.size()) {
                const gfx::Vec3 &at = _mapObjects[k].second;
                o.head.position = {at[0], at[1], at[2]};
                std::copy(at.begin(), at.end(), o.head.transform.begin() + 9);
                o.place = o.head.position;
                o.beltPath = b.name;
                o.beltOffset = {b.offset[0], b.offset[1], b.offset[2]};
                o.beltClosest = b.closest;
                o.beltTime = b.time;
                o.beltSpeed = b.speed;
            }
        save.objects.push_back(std::move(o));
    }

    // The units, each with its process.
    const std::map<size_t, size_t> &repairing = _repairingAt;
    for (size_t i = 0; i < _scene.units().size(); ++i) {
        if (!alive(i))
            continue;
        const MapScene::Unit &u = _scene.units()[i];
        ProgramSave::Object o;
        if (u.object && *u.object < map.objects.size())
            o.head = map.objects[*u.object];
        else
            o.head.label = u.odf + std::to_string(i);
        o.head.odf = u.odf;
        o.head.handle = uint32_t(handleOf(i));
        o.head.team = u.slot;
        const gfx::Vec3 at = placeOf(i);
        const float heading = headingOf(i);
        o.head.position = {at[0], at[1], at[2]};
        const float s = std::sin(heading);
        const float c = std::cos(heading);
        o.head.transform = {c, 0, -s, 0, 1, 0, s, 0, c, at[0], at[1], at[2]};
        o.place = {at[0], at[1], at[2]};
        o.classLabel = i < _classes.size() ? _classes[i] : std::string();
        o.address = kObjectAddresses + 0x800 * uint32_t(save.objects.size());
        if (i < _vitals.size()) {
            const Combat::Vitals &v = _vitals[i];
            o.health = v.shields;
            o.maxHealth = v.maxShields;
            o.energy = v.energy;
            o.maxEnergy = v.maxEnergy;
            o.crew = v.crew;
            for (size_t k = 0; k < Combat::kSystems && k < o.systems.size(); ++k)
                o.systems[k] = int32_t(std::lround(v.systems[k].hitPoints));
        }
        o.craft = craft(i);
        o.specialForces = _scripted.count(i) != 0;
        if (i < _paces.size())
            o.speedState = 2 - int32_t(_paces[i]);
        const uint32_t own = 1u << std::clamp(u.slot, 0, 31);
        const uint32_t player = _slot >= 0 && _slot < 32 && seenBy(i, _slot) ? 1u << _slot : 0;
        o.visible = o.seen = own | player;
        if (i < _ships.size() && _ships[i].speed != 0)
            o.velocity = {s * _ships[i].speed, 0, c * _ships[i].speed};
        if (Odf def; o.craft && !def.load(u.odf + ".odf", odfLoader()))
            o.race = text::toLower(def.string("race"));
        // A station's queue: the one under way with the seconds it has to go.
        if (auto queue = _queues.find(i); queue != _queues.end() && !queue->second.empty()) {
            const Order &now = queue->second.front();
            o.building = now.item;
            o.buildDone = float(now.time - now.elapsed);
            for (size_t k = 1; k < queue->second.size(); ++k)
                o.queued.push_back(queue->second[k].item);
        }
        const auto site = std::find_if(_sites.begin(), _sites.end(), [i](const Site &x) { return x.builder == i; });
        if (site != _sites.end()) {
            o.building = site->order.item;
            o.site = {site->at[0], site->at[1], site->at[2]};
        }
        const auto freighter =
            std::find_if(_freighters.begin(), _freighters.end(), [i](const Freighter &x) { return x.unit == i; });
        if (freighter != _freighters.end()) {
            o.cargo = freighter->cargo;
            // Its moon: the map's object nearest the moon nearest it.
            float nearest = std::numeric_limits<float>::max();
            std::optional<gfx::Vec3> moon;
            for (const gfx::Vec3 &m : _moons)
                if (const float d = std::hypot(m[0] - at[0], m[2] - at[2]); d < nearest)
                    nearest = d, moon = m;
            nearest = std::numeric_limits<float>::max();
            for (size_t k = 0; k < map.objects.size() && moon; ++k) {
                const auto &p = map.objects[k].position;
                if (const float d = std::hypot(p[0] - (*moon)[0], p[2] - (*moon)[2]); d < nearest && !unitOfObject[k])
                    nearest = d, o.moon = int32_t(map.objects[k].handle);
            }
        }
        if (o.craft) {
            ProgramSave::Process p;
            const std::string &k = o.classLabel;
            const bool station = k == "starbase" || k == "shipyard" || k == "mining" || k == "research" ||
                                 k == "turret" || k == "sensor";
            p.kind = station ? "StarbaseProcess" : "CraftProcess";
            p.address = kProcessAddresses + 0x100 * uint32_t(save.processList.size());
            p.owner = o.address;
            p.serial = int32_t(save.processList.size());
            p.alert = alertOf(i);
            p.at = o.place;
            p.heading = heading;
            p.destination = o.place;
            constexpr int32_t kIdle = 2;
            constexpr int32_t kGo = 3;
            constexpr int32_t kAttack = 5;
            constexpr int32_t kComputersAttack = 7;
            constexpr int32_t kDock = 8;
            constexpr int32_t kRepair = 0x13;
            constexpr int32_t kMine = 0x18;
            constexpr int32_t kBuild = 0x1c;
            p.command = kIdle;
            const int target = i < _targets.size() ? _targets[i] : -1;
            const auto order = _scriptOrders.find(i);
            const bool hunting = order != _scriptOrders.end() && order->second.kind == ScriptOrder::Kind::kHunt;
            if (freighter != _freighters.end() && freighter->state != Freighter::State::kIdle) {
                // Mining, the original's order, turns docking's near its
                // station with its load and back after unloading: in its
                // Premonitions saves 97 away was docking, 298 still mining;
                // 150 between is a guess.
                constexpr float kDocking = 150;
                const gfx::Vec3 &home = placeOf(freighter->station);
                const bool docking = freighter->state == Freighter::State::kUnloading ||
                                     (freighter->state == Freighter::State::kToStation &&
                                      std::hypot(o.place[0] - home[0], o.place[2] - home[2]) < kDocking);
                p.command = docking ? kDock : kMine;
                if (docking) {
                    p.returnTo = kMine;
                    p.queueDestination = handleOf(freighter->station);
                }
            } else if (site != _sites.end()) {
                p.command = kBuild;
                p.buildingState = site->started ? 1 : 0;
                p.destination = o.site;
            } else if (auto station = repairing.find(i); station != repairing.end() && alive(station->second)) {
                p.command = kRepair;
                p.queueDestination = handleOf(station->second);
                const gfx::Vec3 there = placeOf(station->second);
                p.destination = {there[0], there[1], there[2]};
            } else if (target >= 0 && size_t(target) < _scene.units().size() && alive(size_t(target))) {
                p.command = hunting ? kComputersAttack : kAttack;
                // A hunt's own find is no commanded target (0 in the program's).
                if (!hunting || !order->second.found)
                    p.target = handleOf(size_t(target));
                const gfx::Vec3 there = placeOf(size_t(target));
                p.destination = {there[0], there[1], there[2]};
            } else if (i < _ships.size() && _ships[i].goal) {
                p.command = kGo;
                const gfx::Vec3 &goal = *_ships[i].goal;
                p.destination = {goal[0], goal[1], goal[2]};
            }
            // The computer's attack stays its order going to its point and
            // hunting on once its target's gone.
            if (hunting && (p.command == kGo || p.command == kIdle))
                p.command = kComputersAttack;
            // An attack on a point is that, its point the order's, with no
            // target: the program's last Son'a in Federation 2, sent at the
            // base, is {1, 5, 0, the base's place}.
            const bool toPoint = order != _scriptOrders.end() && order->second.point &&
                                 (order->second.kind == ScriptOrder::Kind::kAttack || hunting);
            if (toPoint && p.target == 0 && p.command != kAttack) {
                constexpr int32_t kAtPoint = 1;
                p.command = hunting ? kComputersAttack : kAttack;
                p.argument = kAtPoint;
                const gfx::Vec3 &point = *order->second.point;
                p.destination = {point[0], point[1], point[2]};
            }
            // A ship without a crew has no order in the program's saves,
            // its freighters' mining too (Dark Omens' crewless fleet).
            if (disabled(i) && !station)
                p.command = 0;
            // Its route, which every process has, even one standing (the
            // program's keeps it where its route ends, 0x428db4): an
            // unnamed path of the one point.
            p.route = kPathAddresses + 0x40 * uint32_t(map.paths.size() + save.paths.size());
            save.paths.push_back({"", {{p.destination[0], p.destination[1], p.destination[2]}}, 0});
            save.pathAddresses.push_back(p.route);
            o.process = p.address;
            save.processList.push_back(p);
        }
        // A research station's pods, each an object of its own after it,
        // standing on its pod node with an idle process, as the program's
        // are (A Line in the Sand's `bresear41`, five).
        const auto pods = _podsAt.find(i);
        Odf station;
        const bool hasPods =
            pods != _podsAt.end() && !pods->second.empty() && !station.load(u.odf + ".odf", odfLoader());
        const std::vector<std::string> nodes = hasPods ? station.strings("podHardpoints") : std::vector<std::string>{};
        const uint32_t stationAddress = o.address;
        if (hasPods)
            for (size_t k = 0; k < pods->second.size(); ++k)
                o.pods.push_back(o.address + 0x800 * uint32_t(k + 1));
        save.objects.push_back(std::move(o));
        for (size_t k = 0; hasPods && k < pods->second.size(); ++k) {
            ProgramSave::Object pod;
            pod.head.odf = pods->second[k];
            pod.head.label = pod.head.odf + std::to_string(i) + "_" + std::to_string(k);
            pod.head.handle = newHandle();
            pod.head.team = u.slot;
            const gfx::Vec3 there = k < nodes.size() ? _scene.nodeAt(i, nodes[k]).value_or(at) : at;
            pod.head.position = {there[0], there[1], there[2]};
            pod.head.transform = {1, 0, 0, 0, 1, 0, 0, 0, 1, there[0], there[1], there[2]};
            pod.place = pod.head.position;
            pod.classLabel = "pod";
            pod.address = kObjectAddresses + 0x800 * uint32_t(save.objects.size());
            pod.podStation = stationAddress;
            pod.craft = true;
            pod.visible = pod.seen = 1u << std::clamp(u.slot, 0, 31);
            if (Odf def; !def.load(pod.head.odf + ".odf", odfLoader())) {
                pod.race = text::toLower(def.string("race"));
                pod.health = pod.maxHealth = float(def.number("maxHealth"));
            }
            ProgramSave::Process p;
            p.kind = "StarbaseProcess";
            p.address = kProcessAddresses + 0x100 * uint32_t(save.processList.size());
            p.owner = pod.address;
            p.serial = int32_t(save.processList.size());
            p.at = p.destination = pod.place;
            p.command = 2; // idle
            p.route = kPathAddresses + 0x40 * uint32_t(map.paths.size() + save.paths.size());
            save.paths.push_back({"", {{there[0], there[1], there[2]}}, 0});
            save.pathAddresses.push_back(p.route);
            pod.process = p.address;
            save.processList.push_back(p);
            save.objects.push_back(std::move(pod));
        }
    }
    save.processes = int(save.processList.size());
    // The map's paths before the routes.
    std::vector<BznMap::Path> paths = map.paths;
    std::vector<uint32_t> addresses;
    for (size_t k = 0; k < map.paths.size(); ++k)
        addresses.push_back(kPathAddresses + 0x40 * uint32_t(k));
    paths.insert(paths.end(), save.paths.begin(), save.paths.end());
    addresses.insert(addresses.end(), save.pathAddresses.begin(), save.pathAddresses.end());
    save.paths = std::move(paths);
    save.pathAddresses = std::move(addresses);

    // The players: slot 0, then 1 to 8; their stances as Reluva holds
    // them, else the map's (slot 0 neutral to all, each its own ally).
    for (int slot = 0; slot < 9; ++slot) {
        ProgramSave::Player p;
        if (size_t(slot) < map.players.size()) {
            const BznMap::PlayerStart &start = map.players[size_t(slot)];
            p.dilithium = start.dilithium;
            p.maxDilithium = start.maxDilithium;
            p.officers = start.officerLimit;
            p.crew = start.crew;
            p.maxCrew = start.maxCrew;
            p.teamColour = start.teamColour;
            p.mapColour = start.mapColour;
        }
        if (const Hud::Resources *bank = bankOf(slot)) {
            p.dilithium = float(bank->dilithium);
            p.crew = float(bank->crew);
            p.officers = bank->maxOfficers;
        }
        for (int other = 0; other < 9; ++other) {
            auto stance = _relations.find({slot, other});
            p.relations[size_t(other)] = stance != _relations.end() ? stance->second
                                         : slot == other            ? 2
                                         : slot == 0 || other == 0  ? 1
                                                                    : 0;
        }
        save.players.push_back(p);
    }

    save.missionClass = "EmptyMission";
    if (map.scripts.size() >= 2)
        save.scripts = map.scripts[0], save.rules = map.scripts[1];

    // The computer players: one for each slot, the player's not the
    // computer's, each's special weapons' timer as the program's runs
    // from 5 seconds by the difficulty's multiplier, RTS_CFG.h's
    // EASY_, DEFAULT_ and HARD_SPECIAL_WEAPON_FIRE_MODIFIER *(inferred: its
    // saves at medium hold 5 less the clock)*.
    const float multiplier = _difficulty == 1 ? 2.0f : _difficulty == 3 ? 0.2f : 1.0f;
    for (int slot = 0; slot < 9; ++slot) {
        ProgramSave::Computer c;
        c.team = slot;
        c.computer = slot != _slot;
        c.enabled = c.computer && !_teamsOff.count(slot);
        for (const Computer &x : _computers)
            if (x.slot == slot)
                c.personality = x.personalityFile;
        c.weaponModifier = multiplier;
        c.specialTimer = 5 * multiplier - save.clock;
        save.computers.push_back(c);
    }

    // The shroud: the cells the player has seen, its bit in each, the
    // grid as loadProgram reads it.
    save.shroudResolution = 128;
    {
        const auto &area = map.area;
        const float cell = std::max(area[1] - area[0], area[5] - area[4]) / float(save.shroudResolution);
        const int across = cell > 0 ? int((area[1] - area[0]) / cell) : 0;
        const int down = cell > 0 ? int((area[5] - area[4]) / cell) : 0;
        save.shroud.assign(size_t(std::max(across, 0)) * size_t(std::max(down, 0)), 0);
        for (int row = 0; row < down && _slot >= 0 && _slot < 32; ++row)
            for (int column = 0; column < across; ++column) {
                const gfx::Vec3 middle{area[0] + (float(column) + 0.5f) * cell, 0,
                                       area[5] - (float(row) + 0.5f) * cell};
                if (_scene.explored(middle))
                    save.shroud[size_t(row) * size_t(across) + size_t(column)] |= 1u << _slot;
            }
    }

    // The scripts' values, each of Reluva's handles the program's.
    if (Error e = _missionScripts->saveValues(save.scriptValues))
        return e;
    std::map<uint32_t, uint32_t> handles;
    for (size_t i = 0; i < _scene.units().size(); ++i)
        handles[uint32_t(handleOfUnit(i))] = uint32_t(handleOf(i));
    for (size_t k = 0; k < map.objects.size(); ++k)
        handles[uint32_t(kObjectHandles) + uint32_t(k)] = map.objects[k].handle;
    for (BznMap::Field &f : save.scriptValues)
        if (f.type == BznMap::kInt)
            for (size_t k = 0; k + 4 <= f.data.size(); k += 4) {
                uint32_t w = 0;
                std::memcpy(&w, f.data.data() + k, 4);
                if (auto known = handles.find(w); known != handles.end())
                    std::memcpy(f.data.data() + k, &known->second, 4);
            }
    save.difficulty = _difficulty;
    save.objectives = _objectivesFile;
    return Error::success();
}

} // namespace reluva::storm3d
