// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/commands/trees.h"

#include "engines/gamepp/commands/values.h"
#include "engines/gamepp/formats/script_libraries.h"
#include "engines/gamepp/script/angles.h"

#include <algorithm>

namespace reluva::gamepp {

namespace {

constexpr size_t kMostTrees = 256;  // 0x57b2e0
constexpr float kFadeStep = 0.1f;   // a frame (0x57ae70)
constexpr float kSeenBefore = 0.5f; // how much one shows that isn't seen now

} // namespace

TreeCommands::TreeCommands(ScriptMachine &machine, Scene &scene, UnitRegister &units)
    : _machine(machine), _scene(scene), _units(units) {
    _machine.setCommand(kTreeList, 0x5, [this](ScriptCall &c) { listOf(c).stage = c.integer(kPart); });
    _machine.setCommand(kTreeList, 0x7, [this](ScriptCall &c) { listOf(c).kinds.clear(); });
    _machine.setCommand(kTreeList, 0xa, [this](ScriptCall &c) {
        const ScriptResource *r = _machine.templates().resource(c.bits(kPart));
        listOf(c).kinds.push_back({r ? _scene.modelOf(r->path()) : 0, c.number(2 * kPart), c.number(3 * kPart)});
    });
    _machine.setCommand(kTreeList, 0x14, [this](ScriptCall &c) {
        List &list = listOf(c);
        if (list.trees.size() >= kMostTrees)
            return;
        Tree t;
        t.place = vectorOf(c.at(kPart));
        t.scale = c.number(2 * kPart);
        t.yaw = c.integer(3 * kPart);
        // The next number is kept by the program and not used.
        t.kind = c.integer(5 * kPart);
        add(list, t);
    });
    const auto work = [this](uint32_t which, auto does) {
        _machine.setOperator(kTreeList, which, [this, does](ScriptCall &c) -> const uint32_t * {
            does(listOf(c));
            return c.at(0);
        });
    };
    work(0x10a, [](List &l) { l = {.owner = l.owner, .stage = 0, .kinds = {}, .trees = {}}; });
    work(0x10c, [](List &) {}); // the models read again, which here stay
    work(0x10f, [this](List &l) { standInWay(l); });
    work(0x110, [this](List &l) { show(l); });
    work(0x114, [](List &) {}); // does nothing in the program either (0x58c5e0)
}

TreeCommands::List &TreeCommands::listOf(ScriptCall &call) {
    uint32_t &number = *call.at(0);
    if (!_lists.contains(number))
        number = _next++;
    List &list = _lists[number];
    list.owner = call.frame.object->id;
    return list;
}

const TreeCommands::Kind *TreeCommands::kindOf(const List &list, const Tree &tree) const {
    return tree.kind >= 0 && size_t(tree.kind) < list.kinds.size() ? &list.kinds[size_t(tree.kind)] : nullptr;
}

// By 0x57b4b0.
void TreeCommands::add(List &list, Tree tree) {
    if (const Kind *kind = kindOf(list, tree)) {
        Scene::Instance i;
        i.stage = list.stage;
        i.model = kind->model;
        i.placed.place = tree.place;
        const std::array<float, 9> turn = turned(0, 0, tree.yaw);
        for (size_t k = 0; k < turn.size(); ++k)
            i.placed.rows[k / 3][k % 3] = turn[k] * tree.scale;
        tree.instance = _scene.addInstance(std::move(i));
    }
    list.trees.push_back(tree);
}

// They come and go with what the player's side knows of where they are (0x57ae70).
void TreeCommands::show(List &list) {
    for (Tree &t : list.trees) {
        Scene::Instance *i = _scene.instance(t.instance);
        if (!kindOf(list, t) || !i)
            continue;
        const uint32_t known = _units.known(t.place);
        const float to = known == 0 ? 0 : known == 1 ? kSeenBefore : 1;
        t.fade = t.fade < to ? std::min(t.fade + kFadeStep, to) : std::max(t.fade - kFadeStep, to);
        i->fade = t.fade;
        i->shown = t.fade > 0;
    }
}

// 0x57ad20
void TreeCommands::standInWay(const List &list) {
    for (const Tree &t : list.trees) {
        const Kind *kind = kindOf(list, t);
        if (!kind || kind->radius <= 0)
            continue;
        UnitRegister::Unit u;
        u.place = t.place;
        u.girth = kind->girth * t.scale;
        u.radius = kind->radius * t.scale;
        u.yaw = u.wantedYaw = t.yaw;
        _units.add(_machine.steps() / uint64_t(ScriptMachine::kStepsAFrame), u);
    }
}

std::set<uint32_t> TreeCommands::instances() const {
    std::set<uint32_t> out;
    for (const auto &[number, list] : _lists)
        for (const Tree &t : list.trees)
            out.insert(t.instance);
    return out;
}

void TreeCommands::clean() {
    std::erase_if(_lists, [this](const auto &l) { return !_machine.object(l.second.owner); });
}

} // namespace reluva::gamepp
