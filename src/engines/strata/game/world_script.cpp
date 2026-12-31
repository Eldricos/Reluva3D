// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The map's script: its events, and its runs taken on a tick at a time
// (docs/engines/strata/formats/script.md).

#include "engines/strata/game/world.h"
#include "engines/strata/game/world_rules.h"

#include <algorithm>

namespace reluva::strata {

int World::scriptVariable(std::string_view name) const {
    for (size_t i = 0; i < _script.variables.size() && i < _variables.size(); ++i)
        if (_script.variables[i] == name)
            return _variables[i];
    return 0;
}

bool World::fireScript(ScriptEvent event, int arg) {
    bool any = false;
    for (size_t h = 0; h < _script.handlers.size(); ++h) {
        const ScriptHandler &handler = _script.handlers[h];
        if (handler.event != event || handler.arg != arg)
            continue;
        any = true;
        // One still going isn't begun again: a door's script walked over twice opens it once.
        const bool running =
            std::any_of(_runs.begin(), _runs.end(), [&](const ScriptRun &r) { return r.handler == int(h); });
        if (!running)
            _runs.push_back({int(h), 0, 0});
    }
    return any;
}

void World::tickScripts() {
    if (_script.empty())
        return;
    for (size_t h = 0; h < _script.handlers.size(); ++h) {
        const ScriptHandler &handler = _script.handlers[h];
        if (handler.event == ScriptEvent::kEvery && _time % uint32_t(handler.arg) == 0)
            fireScript(ScriptEvent::kEvery, handler.arg);
    }
    // A run begun by another this tick, by its special setting a trigger off, goes on in the same tick.
    for (size_t i = 0; i < _runs.size();) {
        if (stepScript(i))
            ++i;
        else
            _runs.erase(_runs.begin() + std::ptrdiff_t(i));
    }
}

bool World::stepScript(size_t run) {
    if (_runs[run].wait > 0) {
        --_runs[run].wait;
        if (_runs[run].wait > 0)
            return true;
    }
    // A handler's steps only go forward, so a run ends within its steps' count: no script can stop the world.
    for (;;) {
        ScriptRun &r = _runs[run];
        const std::vector<ScriptStep> &steps = _script.handlers[size_t(r.handler)].steps;
        if (r.step >= int(steps.size()))
            return false;
        const ScriptStep &s = steps[size_t(r.step)];
        ++r.step;
        const auto valueOf = [this](const ScriptValue &v) {
            return v.variable ? _variables[size_t(v.number)] : v.number;
        };
        switch (s.op) {
        case ScriptOp::kMessage:
            message(s.text);
            break;
        case ScriptOp::kSpecial:
            workSectors(s.special, s.tag, kNone, kNone, false);
            break;
        case ScriptOp::kSet:
        case ScriptOp::kAdd: {
            int &var = _variables[size_t(s.var)];
            const int64_t v = s.op == ScriptOp::kSet ? int64_t(valueOf(s.value)) : int64_t(var) + valueOf(s.value);
            var = int(std::clamp<int64_t>(v, -rules::kScriptMost, rules::kScriptMost));
            break;
        }
        case ScriptOp::kIf: {
            const int var = _variables[size_t(s.var)];
            const int v = valueOf(s.value);
            bool yes = false;
            switch (s.compare) {
            case ScriptCompare::kNonZero:
                yes = var != 0;
                break;
            case ScriptCompare::kZero:
                yes = var == 0;
                break;
            case ScriptCompare::kEqual:
                yes = var == v;
                break;
            case ScriptCompare::kNotEqual:
                yes = var != v;
                break;
            case ScriptCompare::kLess:
                yes = var < v;
                break;
            case ScriptCompare::kGreater:
                yes = var > v;
                break;
            case ScriptCompare::kLessEqual:
                yes = var <= v;
                break;
            case ScriptCompare::kGreaterEqual:
                yes = var >= v;
                break;
            }
            if (!yes)
                r.step = s.target;
            break;
        }
        case ScriptOp::kJump:
            r.step = s.target;
            break;
        case ScriptOp::kWait:
            if (s.value.number > 0) {
                r.wait = s.value.number;
                return true;
            }
            break;
        case ScriptOp::kSound:
            for (int p = 0; p < players(); ++p)
                sound(s.sound, p);
            break;
        case ScriptOp::kSpawn:
            for (const Thing &t : _level.things) {
                if (t.type != "teleport_dest" || t.tag != s.tag || _level.sectorAt(t.pos) == kNone)
                    continue;
                const int i = spawn(s.def, t.pos, rules::kOnFloor, radians(t.angle));
                // Not the map's to count: the tally's kills are of the monsters it starts with.
                _actors[size_t(i)].flags |= actorflag::kCountedKill;
                spawn(_defFog, t.pos, rules::kOnFloor, 0);
                soundAt(Sound::kTeleport, t.pos);
            }
            break;
        case ScriptOp::kGive:
            for (int p = 0; p < players(); ++p) {
                if (_actors[size_t(p)].health <= 0)
                    continue;
                Actor item;
                item.def = s.def;
                if (_catalog[s.def].carried ? stash(p, s.def) : givePickup(p, item))
                    sound(Sound::kItem, p);
            }
            break;
        case ScriptOp::kLight:
            eachTagged(s.tag, [&](int sec) {
                _baseLight[size_t(sec)] = s.value.number;
                _level.sectors[size_t(sec)].light = s.value.number;
            });
            break;
        case ScriptOp::kExit:
            _exit = Exit::kNormal;
            break;
        case ScriptOp::kSecretExit:
            _exit = Exit::kSecret;
            break;
        case ScriptOp::kStop:
            return false;
        }
    }
}

} // namespace reluva::strata
