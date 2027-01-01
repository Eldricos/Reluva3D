// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Trees and houses: how they stand, how they come and go with what the
// player's side sees, and how they're in the way.
//
//   reluva-tests gamepp.unit.trees

#include "engines/gamepp/commands/trees.h"
#include "engines/gamepp/game_files.h"

#include "tests/engines/gamepp/scripts.h"
#include "tests/support/test.h"

#include <cmath>

using namespace reluva;
using namespace reluva::gamepp;
using namespace reluva::test;

namespace {

void testTrees(const std::filesystem::path &dir) {
    const auto command = [](uint32_t which, std::initializer_list<Words> words) {
        return MadeUpLine{kTreeList, join({operation(0, which), structure(0), join(words)})};
    };
    const auto work = [](uint32_t which) {
        return MadeUpLine{kSet, join({structure(0), operation(kTreeList, which)})};
    };
    MadeUpScript s;
    s.names = {{"Trees", kStructure, kTreeList}, {"Place", kStructure, kVector}};
    s.structures = {{"Trees", kTreeList}, {"Place", kVector}};
    s.messages = {
        {{},
         {"Begin",
          {{kSet, join({structure(1), operation(kVector, 0x10b), number(50.0f), number(0.0f), number(50.0f)})},
           work(0x10a),
           command(0x5, {number(3)}),
           command(0xa, {number(0), number(6.0f), number(4.0f)}),
           command(0xa, {number(0), number(0.0f), number(0.0f)}),
           command(0x14, {structure(1), number(2.0f), number(0x4000), number(0), number(0)}),
           command(0x14, {structure(1), number(1.0f), number(0), number(0), number(1)}),
           // None of its kind.
           command(0x14, {structure(1), number(1.0f), number(0), number(0), number(7)})}}},
        {{}, {"Update", {work(0x10f), work(0x110), work(0x114)}}}};
    const GameFiles files;
    Scene scene(files);
    UnitRegister units;
    units.start({0, 0}, {100, 100}, 10, 10, 2, 0, nullptr);
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), s}});
    TreeCommands trees(*w.machine, scene, units);
    ScriptObject &o = w.machine->boot(*w.templates.find("One"));
    CHECK(w.machine->call(o, "Begin") && w.machine->unsupported().empty());
    std::set<uint32_t> shown = trees.instances();
    shown.erase(0);
    CHECK(shown.size() == 2);
    const Scene::Instance &first = *scene.instance(*shown.begin());
    // A quarter turn to the right, and twice as large.
    CHECK(first.stage == 3 && std::fabs(first.placed.at({0, 0, 1})[0] - 52) < 0.01f);

    // Nobody has been there.
    const auto frame = [&] {
        for (int32_t i = 0; i < ScriptMachine::kStepsAFrame; ++i)
            w.machine->step();
        CHECK(w.machine->call(o, "Update"));
    };
    frame();
    CHECK(!first.shown && first.fade == 0);
    // Only the kind with a height stands in the way, by its size.
    CHECK(units.units().size() == 1 && units.units()[0].girth == 12 && units.units()[0].radius == 8);
    const auto look = [&] {
        UnitRegister::Watcher eye;
        eye.place = {50, 0, 50};
        eye.scan = 2;
        units.add(w.machine->steps() / uint64_t(ScriptMachine::kStepsAFrame), eye);
    };
    for (int32_t i = 0; i < 14; ++i) {
        look();
        frame();
    }
    CHECK(first.shown && first.fade == 1);
    // Once nobody looks it's half there.
    for (int32_t i = 0; i < 14; ++i) {
        units.add(w.machine->steps() / uint64_t(ScriptMachine::kStepsAFrame),
                  UnitRegister::Watcher{.place = {5, 0, 5}});
        frame();
    }
    CHECK(first.shown && first.fade == 0.5f);

    w.machine->stop(o);
    w.machine->step();
    trees.clean();
    CHECK(trees.instances().empty());
}

} // namespace

static const reluva::test::Suite kSuite("gamepp.unit.trees", {{"trees", testTrees}});
