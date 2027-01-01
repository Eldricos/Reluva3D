// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/commands/units.h"

#include "engines/gamepp/commands/values.h"
#include "engines/gamepp/formats/script_libraries.h"
#include "engines/gamepp/script/easing.h"

#include <algorithm>
#include <bit>
#include <utility>

namespace reluva::gamepp {

namespace {

constexpr uint32_t kRegister = 0x3b1;
constexpr uint32_t kMotion = 0x3c8;

// A list's words.
enum : size_t { kNumber = 0, kCount = 3 };

using Search = UnitRegister::Search;
using Unit = UnitRegister::Unit;
using Whose = UnitRegister::Whose;

Whose whoseOf(uint32_t which) {
    return Whose(std::min(which, uint32_t(Whose::kNotAlliesSensed)));
}

} // namespace

UnitCommands::UnitCommands(ScriptMachine &machine, Landscapes &landscapes)
    : _machine(machine), _landscapes(landscapes), _motion(_units) {
    addFlags();
    addLists();
    addRegister();
    addSides();
    addSearches();
    addMoving();
    addWeights();
    addTurrets();
}

uint64_t UnitCommands::frame() const {
    return _machine.steps() / uint64_t(ScriptMachine::kStepsAFrame);
}

std::string UnitCommands::pathOf(uint32_t resource) const {
    const ScriptResource *r = _machine.templates().resource(resource);
    return r ? r->path() : std::string();
}

void UnitCommands::clean() {
    std::erase_if(_lists, [this](const auto &l) { return !_machine.object(l.second.owner); });
    _motion.forget([this](uint32_t id) { return _machine.object(id) != nullptr; });
}

void UnitCommands::keep(Snapshot &s) {
    s(_lists, _nextList, _units, _motion, _mapPath);
    if (s.isLoading() && _units.started())
        _units.setMap(_landscapes.views(_mapPath));
}

bool UnitCommands::isMarked(uint32_t id, const uint32_t *flags) {
    const ScriptObject *o = _machine.object(id);
    return o && gamepp::isMarked(*o, flags);
}

UnitCommands::Matches UnitCommands::marked(const uint32_t *flags) {
    return [this, flags](uint32_t id) { return isMarked(id, flags); };
}

void UnitCommands::addFlags() {
    enum : uint32_t { kSet = 0x5, kAdd = 0xa, kSetOfTemplate = 0x28, kAddOfTemplate = 0x2d };
    // An option of an object's, or of what a variable's objects are.
    for (const uint32_t which : {kSet, kAdd, kSetOfTemplate, kAddOfTemplate})
        _machine.setCommand(kTemplateFlags, which, [this, which](ScriptCall &c) {
            const bool ofObject = which == kSet || which == kAdd;
            const ScriptObject *o = ofObject ? _machine.object(c.bits(kPart)) : nullptr;
            const ScriptTemplate *is = o ? o->is : _machine.templateOf(c.frame, c.words.subspan(kPart));
            uint32_t *flags = c.at(0);
            if (which == kSet || which == kSetOfTemplate)
                std::fill_n(flags, wordsOf(kTemplateFlags), 0u);
            if (is)
                addFlag(flags, c.flag(2 * kPart, *is));
            else
                _machine.addUnsupported("a mark of " + c.frame.object->is->name() + "'s, of no template");
        });
    _machine.setCommand(kTemplateFlags, 0x50,
                        [this](ScriptCall &c) { *c.at(2 * kPart) = isMarked(c.bits(kPart), c.at(0)); });
    _machine.setCommand(kTemplateFlags, 0x55, [this](ScriptCall &c) {
        const uint32_t id = c.bits(2 * kPart);
        *c.at(3 * kPart) = isMarked(id, c.at(0)) || isMarked(id, c.at(kPart));
    });
}

UnitCommands::List &UnitCommands::listAt(const ScriptCall &call, uint32_t *words) {
    if (!_lists.contains(words[kNumber]))
        words[kNumber] = _nextList++;
    List &list = _lists[words[kNumber]];
    list.owner = call.frame.object->id;
    return list;
}

void UnitCommands::addLists() {
    for (const auto &[type, clear] : {std::pair(kObjectList, 0xau), std::pair(kUnitList, 0xau)})
        _machine.setCommand(type, clear, [this](ScriptCall &c) {
            listAt(c, c.at(0)).units.clear();
            c.at(0)[kCount] = 0;
        });
    _machine.setCommand(kObjectList, 0x28,
                        [this](ScriptCall &c) { *c.at(kPart) = uint32_t(listAt(c, c.at(0)).units.size()); });
    // The first of those marked so, and the next after one; where it is goes up from 1.
    for (const uint32_t which : {0x64u, 0x69u})
        _machine.setCommand(kObjectList, which, [this, which](ScriptCall &c) {
            const List &list = listAt(c, c.at(0));
            const uint32_t *flags = c.at(2 * kPart);
            uint32_t *at = c.at(3 * kPart);
            size_t i = which == 0x64 ? 0 : *at;
            while (i < list.units.size() && !isMarked(list.units[i].id, flags))
                ++i;
            const bool found = i < list.units.size();
            *c.at(kPart) = found ? list.units[i].id : 0;
            *at = found ? uint32_t(i + 1) : UINT32_MAX;
        });
    _machine.setCommand(kUnitList, 0x14, [this](ScriptCall &c) {
        List &list = listAt(c, c.at(0));
        list.units.push_back({vectorOf(c.at(2 * kPart)), c.bits(kPart), c.integer(4 * kPart), c.number(3 * kPart)});
        c.at(0)[kCount] = uint32_t(list.units.size());
    });
    for (const uint32_t which : {0x64u, 0x6eu})
        _machine.setCommand(kUnitList, which, [this, which](ScriptCall &c) {
            const List &list = listAt(c, c.at(0));
            const Model::Vec3 place = vectorOf(c.at(2 * kPart));
            const float radius = c.number(3 * kPart);
            uint32_t *at = c.at(4 * kPart);
            const auto touches = [&](const Listed &l) {
                float far = 0;
                for (size_t i = 0; i < place.size(); ++i)
                    far += (place[i] - l.place[i]) * (place[i] - l.place[i]);
                return (l.radius + radius) * (l.radius + radius) >= far;
            };
            size_t i = which == 0x64 ? 0 : size_t(*at) + 1;
            while (i < list.units.size() && !touches(list.units[i]))
                ++i;
            const bool found = i < list.units.size();
            *c.at(kPart) = found ? list.units[i].id : 0;
            *at = found ? uint32_t(i) : UINT32_MAX;
        });
}

void UnitCommands::addRegister() {
    _machine.setCommand(kRegister, 0xa, [this](ScriptCall &c) {
        _mapPath = pathOf(c.bits(0));
        const VisibleMap *map = _landscapes.views(_mapPath);
        const auto given = [&c](size_t i) { return c.number(i * kPart); };
        _units.start({given(1), given(2)}, {given(3), given(4)}, c.integer(5 * kPart), c.integer(6 * kPart),
                     c.integer(7 * kPart), c.integer(8 * kPart), map);
    });
    _machine.setCommand(kRegister, 0xf, [this](ScriptCall &c) {
        Unit u;
        u.place = vectorOf(c.at(0));
        u.id = c.bits(kPart);
        u.team = c.integer(2 * kPart);
        u.girth = c.number(3 * kPart);
        u.radius = c.number(4 * kPart);
        u.speed = c.number(5 * kPart);
        u.yaw = c.integer(6 * kPart);
        u.wantedYaw = c.integer(7 * kPart);
        *c.at(8 * kPart) = uint32_t(_units.add(frame(), u));
    });
    _machine.setCommand(kRegister, 0x10, [this](ScriptCall &c) {
        if (Unit *u = _units.unit(c.integer(0))) {
            u->priority = c.integer(kPart);
            u->kind = c.integer(2 * kPart);
            u->blocked = c.bits(4 * kPart) != 0;
            u->status = c.integer(5 * kPart);
        }
    });
    _machine.setCommand(kRegister, 0x11, [this](ScriptCall &c) {
        UnitRegister::Watcher w;
        w.place = vectorOf(c.at(0));
        w.team = c.integer(kPart);
        w.scan = c.number(2 * kPart);
        w.looks = c.number(3 * kPart) > 0;
        w.jams = c.bits(4 * kPart) != 0;
        w.last = c.bits(5 * kPart) != 0;
        _units.add(frame(), w);
    });
    _machine.setCommand(kRegister, 0xb9,
                        [this](ScriptCall &c) { _units.raise(frame(), vectorOf(c.at(0)), c.integer(kPart)); });
    _machine.setCommand(kRegister, 0xba,
                        [this](ScriptCall &c) { *c.at(kPart) = uint32_t(_units.raised(vectorOf(c.at(0)))); });
}

void UnitCommands::addSides() {
    _machine.setCommand(kRegister, 0x55, [this](ScriptCall &c) {
        _units.setAlly(c.integer(0), c.integer(kPart), c.bits(2 * kPart) != 0);
    });
    _machine.setCommand(kRegister, 0x61, [this](ScriptCall &c) { _units.setShared(c.integer(0), c.bits(kPart) != 0); });
    _machine.setCommand(kRegister, 0x64, [this](ScriptCall &c) {
        _units.setNeutral(c.integer(0), c.integer(kPart), c.bits(2 * kPart) != 0);
    });
    _machine.setCommand(kRegister, 0x5a,
                        [this](ScriptCall &c) { *c.at(2 * kPart) = _units.isAlly(c.integer(0), c.integer(kPart)); });
    _machine.setCommand(kRegister, 0x5f,
                        [this](ScriptCall &c) { *c.at(kPart) = _units.isAlly(c.integer(0), _units.player()); });
    _machine.setCommand(kRegister, 0x69,
                        [this](ScriptCall &c) { *c.at(2 * kPart) = _units.isNeutral(c.integer(0), c.integer(kPart)); });
    _machine.setCommand(kRegister, 0x6e,
                        [this](ScriptCall &c) { *c.at(kPart) = _units.isNeutral(c.integer(0), _units.player()); });

    _machine.setCommand(kRegister, 0x28, [this](ScriptCall &c) {
        *c.at(2 * kPart) = _units.isOpen(vectorOf(c.at(0)), c.number(kPart));
    });
    _machine.setCommand(kRegister, 0x2d, [this](ScriptCall &c) {
        *c.at(2 * kPart) = _units.isSensed(vectorOf(c.at(0)), c.integer(kPart));
    });
    // Whether a team, or the player's, sees or senses what's another's.
    for (const bool sensed : {false, true}) {
        const auto sees = [this, sensed](ScriptCall &c, int32_t by) {
            const Model::Vec3 place = vectorOf(c.at(0));
            return sensed ? _units.isSensed(place, c.integer(kPart), by) : _units.isSeen(place, c.integer(kPart), by);
        };
        _machine.setCommand(kRegister, sensed ? 0x4d : 0x46,
                            [sees](ScriptCall &c) { *c.at(3 * kPart) = sees(c, c.integer(2 * kPart)); });
        _machine.setCommand(kRegister, sensed ? 0x4e : 0x4b,
                            [this, sees](ScriptCall &c) { *c.at(2 * kPart) = sees(c, _units.player()); });
    }
}

void UnitCommands::addSearches() {
    // How each is asked for. The values come in this order, those that it has.
    struct Form {
        uint32_t command;
        bool list;  ///< All of them, for a list; otherwise the nearest.
        bool least; ///< No nearer than so much.
        int flags;  ///< As how many TemplateFlags say; any of them will do.
        bool whose; ///< A team, and whose units for it.
    };
    static constexpr Form kForms[] = {
        {0x32, false, false, 0, false}, {0x37, false, false, 1, false}, {0x3c, false, false, 2, false},
        {0x41, true, false, 0, false},  {0x42, true, false, 1, false},  {0x43, true, false, 2, false},
        {0x78, false, false, 0, true},  {0x7d, false, false, 1, true},  {0x82, false, false, 2, true},
        {0x87, true, false, 0, true},   {0x88, true, false, 1, true},   {0x89, true, false, 2, true},
        {0x8b, false, true, 1, true},   {0x8c, true, true, 1, true},
    };
    for (const Form &form : kForms)
        _machine.setCommand(kRegister, form.command, [this, form](ScriptCall &c) {
            size_t at = 0;
            const auto next = [&at] { return std::exchange(at, at + kPart); };
            uint32_t *out = form.list ? c.at(next()) : nullptr;
            Search s;
            s.place = vectorOf(c.at(next()));
            if (form.least)
                s.least = c.number(next());
            s.range = c.number(next());
            if (!form.list)
                out = c.at(next());
            if (form.flags) {
                s.matches = marked(c.at(next()));
                if (form.flags > 1)
                    s.matches = [one = s.matches, other = marked(c.at(next()))](uint32_t id) {
                        return one(id) || other(id);
                    };
            }
            if (form.whose) {
                s.anyTeam = false;
                s.team = c.integer(next());
                s.whose = at < c.words.size() ? whoseOf(c.words[at]) : Whose::kOwn; // a choice, not a value
            }
            if (!form.list) {
                *out = _units.nearest(s);
                return;
            }
            List &list = listAt(c, out);
            list.units.clear();
            for (const Unit &u : _units.all(s))
                list.units.push_back({u.place, u.id, u.team, 0});
            out[kCount] = uint32_t(list.units.size());
        });
}

UnitMotion::Ground UnitCommands::groundOf(const uint32_t *move) {
    return {move[unit::kWays] ? _landscapes.ways(pathOf(move[unit::kWays])) : nullptr,
            move[unit::kHeights] ? _landscapes.heights(pathOf(move[unit::kHeights])) : nullptr};
}

void UnitCommands::addMoving() {
    _machine.setCommand(kMotion, 0x28,
                        [this](ScriptCall &c) { _motion.step(c.at(0), c.at(kPart), groundOf(c.at(kPart))); });
    _machine.setCommand(kMotion, 0x2d,
                        [this](ScriptCall &c) { _motion.frame(c.at(0), c.at(kPart), groundOf(c.at(kPart))); });
    _machine.setCommand(kMovement, 0xa, [this](ScriptCall &c) {
        const PassabilityMap *ways = _landscapes.ways(pathOf(c.bits(kPart)));
        uint32_t *move = c.at(2 * kPart);
        std::copy_n(c.at(4 * kPart), 3, move + unit::kGoal);
        if (ways)
            _motion.find(vectorOf(c.at(3 * kPart)), move, *ways);
    });
    // The one kind of formation the program has places for (0x849ce0).
    _machine.setCommand(kMovement, 0xf, [this](ScriptCall &c) {
        const PassabilityMap *ways = _landscapes.ways(pathOf(c.bits(kPart)));
        uint32_t *to = c.at(4 * kPart);
        if (ways)
            putVector(to, _motion.inFormation(c.at(2 * kPart), vectorOf(c.at(3 * kPart)), vectorOf(to),
                                              c.bits(6 * kPart), c.number(7 * kPart), *ways));
    });
    _machine.setCommand(kUnitMove, 0x4, [](ScriptCall &) {}); // its routes, kept by the unit here
    for (const auto &[command, word] :
         {std::pair(0x5u, unit::kWays), std::pair(0x6u, unit::kHeights), std::pair(0x7u, unit::kGrades)})
        _machine.setCommand(kUnitMove, command, [word](ScriptCall &c) { c.at(0)[word] = c.bits(kPart); });
    _machine.setOperator(kUnitMove, 0x10a, [](ScriptCall &c) -> const uint32_t * { return c.at(0); });
    _machine.setOperator(kUnitMove, 0x114, [](ScriptCall &c) -> const uint32_t * { return c.at(0); });
    _machine.setOperator(kMovement, 0x10a, [](ScriptCall &c) -> const uint32_t * { return c.at(0); });
}

void UnitCommands::addWeights() {
    constexpr uint32_t kKinds = 10;
    for (const auto &[command, word] : {std::pair(0xau, unit::kWeights), std::pair(0xdu, unit::kGroupWeights)})
        _machine.setCommand(kUnitMove, command, [word](ScriptCall &c) {
            if (const uint32_t kind = c.bits(2 * kPart); kind < kKinds)
                c.at(0)[word + kind] = c.bits(kPart);
        });
    for (const auto &[command, word] : {std::pair(0xfu, unit::kWeights), std::pair(0x11u, unit::kGroupWeights)})
        _machine.setCommand(kUnitMove, command, [word](ScriptCall &c) {
            if (const uint32_t kind = c.bits(2 * kPart); kind < kKinds)
                *c.at(kPart) = c.at(0)[word + kind];
        });
    _machine.setCommand(kUnitMove, 0x14, [](ScriptCall &c) { std::copy_n(c.at(0) + unit::kTarget, 3, c.at(kPart)); });
    _machine.setCommand(kUnitMove, 0x1e, [](ScriptCall &c) {
        uint32_t *move = c.at(0);
        move[unit::kHasGroup] = move[unit::kUsesGroup] = 0;
        std::copy_n(move + unit::kWeights, kKinds, move + unit::kGroupWeights);
    });
    // To another's: its own, or the lower of the two.
    for (const bool lower : {false, true})
        _machine.setCommand(kUnitMove, lower ? 0x28 : 0x23, [lower](ScriptCall &c) {
            const uint32_t *from = c.at(0) + unit::kGroupWeights;
            uint32_t *move = c.at(kPart);
            for (size_t i = 0; i < kKinds; ++i) {
                uint32_t &to = move[unit::kGroupWeights + i];
                if (!lower || std::bit_cast<float>(to) > std::bit_cast<float>(from[i]))
                    to = from[i];
            }
            move[unit::kHasGroup] = move[unit::kUsesGroup] = 1;
        });
}

void UnitCommands::addTurrets() {
    constexpr int32_t kTurn = 0x10000;
    constexpr int32_t kHalf = kTurn / 2;
    // A turret's yaw and pitch now and a frame ago, never more than half a turn apart (0x5751f0).
    _machine.setCommand(kMotion, 0xa, [](ScriptCall &c) {
        for (const size_t at : {size_t(0), 3 * kPart}) {
            int32_t now = c.integer(at);
            int32_t before = c.integer(at + kPart);
            if (now - before >= kHalf)
                before += kTurn;
            else if (now - before <= -kHalf)
                now += kTurn;
            *c.at(at + kPart) = uint32_t(now);
            *c.at(at + 2 * kPart) = uint32_t(before);
        }
    });
    // Turns it towards where it aims, kept between two angles from the hull's (0x575460).
    _machine.setCommand(kMotion, 0xf, [](ScriptCall &c) {
        const int32_t aim = int16_t(c.integer(kPart));
        const int32_t hull = c.integer(3 * kPart);
        const int32_t least = int16_t(hull + c.integer(4 * kPart));
        const int32_t most = int16_t(hull + c.integer(5 * kPart));
        int32_t now = turnSteadily(c.integer(0), aim, c.integer(2 * kPart));
        const bool fits = most > least   ? now >= least && now <= most
                          : most < least ? now >= least || now <= most
                                         : now == least;
        if (!fits) {
            const int32_t under = least - now + (now > most && most > least ? kTurn : 0);
            const int32_t over = now - most + (now < least && most > least ? kTurn : 0);
            now = under <= over ? least : most;
        }
        *c.at(0) = uint32_t(now);
        *c.at(kPart) = uint32_t(aim);
        *c.at(6 * kPart) = !fits;
    });
}

} // namespace reluva::gamepp
