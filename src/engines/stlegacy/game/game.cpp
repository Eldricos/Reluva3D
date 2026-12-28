// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/game/game.h"

#include "common/xml.h"
#include "emulation/x86/cpu.h"
#include "engines/stlegacy/missions/interface_trace.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace reluva::stlegacy {

std::optional<std::string> firstCampaignMission(const GameFiles &files) {
    const std::optional<std::string> path = files.find("campaign/Legacy/Legacy.xml");
    std::vector<uint8_t> bytes;
    if (!path || files.read(*path, bytes))
        return std::nullopt;
    xml::Document doc;
    xml::ReadOptions options;
    options.defaultEncoding = "windows-1252";
    if (xml::read(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()), doc, options))
        return std::nullopt;
    for (const xml::Element &e : doc.root.children)
        if (const std::string *file = e.attribute("file"))
            return *file;
    return std::nullopt;
}

Game::Game() = default;

Game::~Game() = default;

void Game::setLog(std::function<void(const std::string &)> log) {
    _log = std::move(log);
    if (_mission)
        _mission->log = _log;
}

void Game::setTrace(std::function<void(const std::string &)> trace) {
    _trace = std::move(trace);
    if (_mission)
        _mission->trace = _trace;
}

Error Game::open(const GameFiles &files, const std::string &mission) {
    std::optional<std::string> path = files.find("sol/" + mission);
    if (!path)
        path = files.findByName(mission);
    if (!path)
        return Error::fail("No map " + mission + " in " + files.install().string());
    if (Error e = files.read(*path, _mapBytes))
        return e;
    if (Error e = readSol(_mapBytes, _map))
        return Error::fail(mission + ": " + e.message);
    _world.spawn(files, _map);
    _positions.clear();
    _cycles = 0;
    _time = 0;
    _mission.reset();
    if (!_map.missionClass || _map.missionScript.empty() || _map.missionRules.empty())
        return Error::success();
    _mission = std::make_unique<MissionHost>(*this);
    _mission->log = _log;
    _mission->trace = _trace;
    if (Error e = _mission->load(files, _map.missionScript, _map.missionRules))
        return e;
    // The game's variables of the teams are 0 by the first pass, not the
    // -1 a hot_int starts at: the moons' and strengths' set by 0x4031c0
    // (0x40349d to 0x403576), the rest by the hosted program's trace.
    for (const GameObjectGetter &g : gameObjectGetters())
        if (g.name.rfind("moons_team_", 0) == 0 || g.name.rfind("strength_team_", 0) == 0 ||
            g.name.rfind("tried_warp_team_", 0) == 0 || g.name == "band_selected")
            _mission->set(_mission->variable(g.name), 0);
    return _mission->start();
}

void Game::cycle() {
    cycle(float(kCycleMs) * kGameSpeed * 0.001f);
}

void Game::cycle(float dt) {
    // A trace begins its first pass with the objects as they are then.
    if (_trace && _cycles == 0) {
        std::map<int32_t, TracedObject> objects;
        for (const GameObject &o : _world.objects()) {
            if (!o.id)
                continue;
            TracedObject t;
            t.id = o.id;
            t.team = o.team;
            t.craft = o.craft();
            t.dead = o.dead;
            t.removed = o.removed;
            const std::array<float, 3> p = o.position();
            std::copy(p.begin(), p.end(), t.at);
            objects[o.id] = t;
        }
        for (const auto &[id, t] : objects)
            _trace(traceObjectLine(t));
    }
    // The mission's pass comes before the world's (0x474af5, 0x474b47); the game time after both (0x474b7f).
    if (_mission) {
        _mission->pass(dt);
        // The cineractive director runs after the pass (0x474b69) and sets
        // whether its shot is done and whether it was skipped (0x620720).
        // There is none yet, so neither: the hosted program's has both 0
        // by the second pass.
        _mission->set(_mission->variable("isCineractiveCancel"), 0);
        _mission->set(_mission->variable("isCineractiveDone"), 0);
    }
    ++_cycles;
    _time += dt;
}

const GameObject *Game::player() const {
    for (const GameObject &o : _world.objects())
        if (o.type == ObjectClass::kCraft && o.team == 1)
            return &o;
    return nullptr;
}

namespace {

float asFloat(uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

uint32_t floatBits(float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}

// What the program gives for the distance to an object that isn't there
// (0x40b905: 1e30, at 0x6ab0dc).
constexpr float kNoDistance = 1e30f;

} // namespace

uint32_t Game::positionOf(MissionHost &host, const GameObject *o) {
    // The program gives the object's own vector (+0xe8), or one of zeros
    // (0x7629b4); here each object has its room in the process, written
    // as it is asked for.
    const int32_t key = o ? o->id : 0;
    auto it = _positions.find(key);
    if (it == _positions.end())
        it = _positions.emplace(key, host.allocate(12)).first;
    const std::array<float, 3> p = o ? o->position() : std::array<float, 3>{0, 0, 0};
    for (uint32_t i = 0; i < 3; ++i)
        host.cpu().write32(it->second + 4 * i, floatBits(p[i]));
    return it->second;
}

bool Game::answer(MissionHost &host, MissionCall &call) {
    const auto id = [&call](size_t i) { return int32_t(call.args[i]); };
    // An id the mission keeps in a variable of its own, passed by its address (+0x138).
    const auto idAt = [&host](uint32_t address) {
        return host.cpu().valid(address, 4) ? int32_t(host.cpu().read32(address)) : 0;
    };
    switch (call.offset) {
    case 0x094:
        // The game's clock (0x62fcc0 reads [0x7d2830]), which the world's
        // part of each cycle moves on (0x62fc70), after the missions' pass.
        call.real = _time;
        return true;
    case 0x0b8:
        // (id, flag): an object's +0x2a (0x40bdf0), which keeps its shadow off.
        if (GameObject *o = _world.find(id(0)); o && !o->dead)
            o->noShadow = uint8_t(call.args[1]) != 0;
        return true;
    case 0x0c8: {
        // An object's team (0x40c810, 0x487740: +0x128, as no object has an owner yet, +0x134); 0 for none.
        const GameObject *o = _world.live(id(0));
        call.result = o ? uint32_t(o->team) : 0;
        return true;
    }
    case 0x0f0: {
        // (team, definition): how many objects of the team (0x40d960 through 0x40d990).
        ObjectCount what;
        what.team = id(0);
        what.odf = host.text(call.args[1]);
        call.result = uint32_t(_world.count(what));
        return true;
    }
    case 0x108: {
        // (id, radius, team, definition): how many of the team are within
        // the radius of the object (0x40dc00); 0 when it isn't there.
        const GameObject *o = _world.live(id(0));
        if (!o) {
            call.result = 0;
            return true;
        }
        ObjectCount what;
        what.at = o->position();
        what.radius = asFloat(call.args[1]);
        what.team = id(2);
        what.odf = host.text(call.args[3]);
        call.result = uint32_t(_world.count(what));
        return true;
    }
    case 0x138: {
        // (&id, &id): the distance between two objects (0x40b860), at the
        // x87's double precision; 1e30 when either isn't there.
        const GameObject *a = _world.find(idAt(call.args[0]));
        const GameObject *b = _world.find(idAt(call.args[1]));
        if (!a || a->dead || !b || b->dead) {
            call.real = kNoDistance;
            return true;
        }
        const std::array<float, 3> p = a->position();
        const std::array<float, 3> q = b->position();
        const double dx = double(p[0]) - double(q[0]);
        const double dy = double(p[1]) - double(q[1]);
        const double dz = double(p[2]) - double(q[2]);
        call.real = std::sqrt(dz * dz + dy * dy + dx * dx);
        return true;
    }
    case 0x144:
        // Whether an object is there, made and not dead (0x40bbc0).
        call.result = _world.live(id(0)) ? 1 : 0;
        return true;
    case 0x14c: {
        // Whether a craft is left out of counts (+0x340, 0x408a70); 1 for one that isn't a live craft.
        const GameObject *o = _world.liveCraft(id(0));
        call.result = !o || o->uncounted ? 1 : 0;
        return true;
    }
    case 0x150: {
        // (id, team): 0 for a live craft of the team that counts, else 1
        // (0x408a90, through +0x144, +0x14c and +0x0c8).
        const GameObject *o = _world.liveCraft(id(0));
        call.result = o && !o->uncounted && o->team == id(1) ? 0 : 1;
        return true;
    }
    case 0x1d8: {
        // (team, n): the team's nth craft (0x40ccb0), if it's still found; else 0.
        const std::vector<int32_t> &crafts = _world.teamCrafts(id(0));
        const int32_t n = id(1);
        const GameObject *o = n >= 0 && size_t(n) < crafts.size() ? _world.find(crafts[size_t(n)]) : nullptr;
        call.result = o && o->craft() ? uint32_t(o->id) : 0;
        return true;
    }
    case 0x21c: {
        // (id, flag): a craft put under the mission's orders or freed of
        // them (+0x33c, 0x407bf0); its id, or 0 when it isn't a live craft.
        GameObject *o = _world.find(id(0));
        if (!o || o->dead || !o->craft()) {
            call.result = 0;
            return true;
        }
        o->scripted = uint8_t(call.args[1]) != 0;
        call.result = call.args[0];
        return true;
    }
    case 0x344: {
        // An object by its label (0x48bb10): its id, or 0.
        const GameObject *o = _world.findLabel(host.text(call.args[0]));
        call.result = o ? uint32_t(o->id) : 0;
        return true;
    }
    case 0x350:
        // An object's position (0x40b790), or zeros when it isn't live.
        call.result = positionOf(host, _world.live(id(0)));
        return true;
    case 0x370:
        // An object removed (0x4090e0, its class's +0x10), dead or not.
        _world.remove(id(0));
        return true;
    case 0x3f4:
        // (id, flag): a live craft's +0x1b6 (0x409c80).
        if (GameObject *o = _world.find(id(0)); o && !o->dead && o->craft())
            o->flag1b6 = uint8_t(call.args[1]) != 0;
        return true;
    case 0x490:
        // (id, flag): an object's +0x28 (0x409d70), dead or not.
        if (GameObject *o = _world.find(id(0)))
            o->shown = uint8_t(call.args[1]) != 0;
        return true;
    case 0x4bc:
        // Ends the mission's start (0x409ea0): the cinematic and camera
        // state it clears isn't made yet, so there's nothing to clear.
        call.result = 0;
        return true;
    case 0x604:
        // (id, n): a live object's nth record's flag (0x40d130, +0x1e8 in
        // steps of 20): each starts clear (0x48cca0), and nothing sets one
        // yet (0x48a270 does in the program).
        call.result = 0;
        return true;
    case 0x660:
        // The options' Tutorial (0x40b440 reads [0x7a3c00]+0x4c, which
        // 0x60aac2 sets): there are no options yet, and a fresh copy's is on.
        call.result = tutorial ? 1 : 0;
        return true;
    default:
        return false;
    }
}

} // namespace reluva::stlegacy
