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
constexpr uint32_t kVersion = 10;
// The oldest still read: 10, the first with the scripts' unit handles
// from kUnitHandles (before, a unit's place + 1, which the scripts' saved
// values hold).
constexpr uint32_t kOldest = 10;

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
        io(a, s.avoiding), io(a, s.most), io(a, s.facing), io(a, s.turning), io(a, s.undocking);
    }
    static void io(Archive &a, Combat::Weapon &w) {
        io(a, w.range), io(a, w.delay), io(a, w.damage), io(a, w.variance), io(a, w.speed), io(a, w.sprite);
        io(a, w.hitChance), io(a, w.shooterModifier), io(a, w.targetModifier), io(a, w.shieldCrew);
        io(a, w.hullCrew), io(a, w.threshold), io(a, w.glow), io(a, w.ready);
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
        io(a, o.atPoint), io(a, o.byComputer);
    }
    static void io(Archive &a, MissionView::SpecialOrder &o) { io(a, o.weapon), io(a, o.target); }
    static void io(Archive &a, MissionView::Search &s) { io(a, s.point), io(a, s.lastAt), io(a, s.stillSince); }
    static void io(Archive &a, ComputerPlayer::Element &e) { io(a, e.type), io(a, e.count), io(a, e.base); }
    static void io(Archive &a, Strategy::Bid &b) { io(a, b.squad), io(a, b.goal), io(a, b.utility), io(a, b.ships); }
    static void io(Archive &a, Strategy::Scheduler &s) {
        io(a, s.squads), io(a, s.goals), io(a, s.bids), io(a, s.committed), io(a, s.barred);
        io(a, s.squadIds), io(a, s.nextSquad), io(a, s.paired);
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
        io(a, v._scripted), io(a, v._picked), io(a, v._alerts), io(a, v._avoiding), io(a, v._markers);
        io(a, v._flags), io(a, v._nextFlag), io(a, v._relations), io(a, v._allyAttacks), io(a, v._perceived);
        io(a, v._hitAt), io(a, v._explodedAt), io(a, v._scriptOrders), io(a, v._searching), io(a, v._loopPaths),
            io(a, v._teamsOff), io(a, v._scriptPasses), io(a, v._atWillSides);
        io(a, v._paused), io(a, v._cannotDie), io(a, v._missionEnd), io(a, v._overlayTexts);
        io(a, v._nextOverlayText), io(a, v._objectives), io(a, v._objectivesFile), io(a, v._objectivesShown),
            io(a, v._gridShown);
        io(a, v._warpSpeeds), io(a, v._roll), io(a, v._conduits), io(a, v._jumps), io(a, v._wormholes);
        io(a, v._waitingWormhole), io(a, v._boundFor), io(a, v._passages), io(a, v._decommissioning);
        io(a, v._billboards), io(a, v._stanceClock), io(a, v._aiTicks), io(a, v._aiCarry), io(a, v._computers),
            io(a, v._mapObjects);
        io(a, v._nextVoice), io(a, v._jukebox), io(a, v._lastTrack), io(a, v._trackRoll);
        io(a, v._moonsLeft), io(a, v._saidAt), io(a, v._launching), io(a, v._specialOrders);
        // The explosions for their shockwaves, which do damage.
        io(a, v._explosions);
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
    for (const ProgramSave::Object &o : save.objects) {
        if (!o.craft)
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
        byAddress[o.address] = unit;
        if (o.specialForces)
            _scripted.insert(unit);
        else
            _scripted.erase(unit);
        if (unit < _ships.size()) {
            _ships[unit].at = at;
            _ships[unit].heading = heading;
            _ships[unit].goal.reset();
            _ships[unit].route.clear();
            _ships[unit].speed = 0;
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
    // The map's craft not in the save are gone.
    for (size_t i = 0; i < _scene.units().size() && i < _dead.size(); ++i)
        if (!kept.count(i) && _scene.units()[i].object && i < _vitals.size() && _vitals[i].maxCrew > 0) {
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
        }
        if (saved.enabled)
            _teamsOff.erase(c->slot);
        else
            _teamsOff.insert(c->slot);
    }
    // What each station was building: the one under way paid for and as
    // far on as its buildDoneTime says, the rest waiting *(inferred: the
    // list is the ones after it; no save with a queue has been read)*.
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
            now.elapsed = std::clamp(now.time - (double(o.buildDone) - double(save.clock)), 0.0, now.time);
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
            if (auto target = byHandle.find(uint32_t(p.target)); target != byHandle.end() && i < _targets.size())
                _targets[i] = int(target->second);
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
                if (f.cargo > 0 || dock) {
                    f.state = Freighter::State::kToStation;
                    _ships[i].goal = gfx::Vec3{_ships[*station].at[0], _ships[i].at[1], _ships[*station].at[2]};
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

} // namespace reluva::storm3d
