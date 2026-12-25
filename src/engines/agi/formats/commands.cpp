// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The commands Mixed-Up Mother Goose's scripts use, by number
// (docs/engines/agi/games/mumg/formats/commands.md). The numbers and the
// arguments are the interpreter's own tables' (agidata.ovl, 0x61d and
// 0x8f5); the names are AGI Studio's.

#include "engines/agi/formats/commands.h"

#include <algorithm>
#include <array>
#include <span>

namespace reluva::agi {

namespace {

constexpr auto kActions = std::to_array<Command>({
    {0, "return", ""},
    {1, "increment", "v"},
    {2, "decrement", "v"},
    {3, "assignn", "vn"},
    {4, "assignv", "vv"},
    {5, "addn", "vn"},
    {6, "addv", "vv"},
    {7, "subn", "vn"},
    {8, "subv", "vv"},
    {9, "lindirectv", "vv"},
    {10, "rindirect", "vv"},
    {11, "lindirectn", "vn"},
    {12, "set", "f"},
    {13, "reset", "f"},
    {14, "toggle", "f"},
    {16, "reset.v", "v"},
    {18, "new.room", "n"},
    {20, "load.logics", "n"},
    {22, "call", "n"},
    {23, "call.v", "v"},
    {24, "load.pic", "v"},
    {25, "draw.pic", "v"},
    {26, "show.pic", ""},
    {27, "discard.pic", "v"},
    {30, "load.view", "n"},
    {31, "load.view.v", "v"},
    {32, "discard.view", "n"},
    {33, "animate.obj", "o"},
    {34, "unanimate.all", ""},
    {35, "draw", "o"},
    {36, "erase", "o"},
    {37, "position", "onn"},
    {38, "position.v", "ovv"},
    {39, "get.posn", "ovv"},
    {41, "set.view", "on"},
    {42, "set.view.v", "ov"},
    {43, "set.loop", "on"},
    {45, "fix.loop", "o"},
    {46, "release.loop", "o"},
    {47, "set.cel", "on"},
    {48, "set.cel.v", "ov"},
    {50, "current.cel", "ov"},
    {51, "current.loop", "ov"},
    {54, "set.priority", "on"},
    {55, "set.priority.v", "ov"},
    {56, "release.priority", "o"},
    {57, "get.priority", "ov"},
    {58, "stop.update", "o"},
    {59, "start.update", "o"},
    {60, "force.update", "o"},
    {61, "ignore.horizon", "o"},
    {62, "observe.horizon", "o"},
    {63, "set.horizon", "n"},
    {67, "ignore.objs", "o"},
    {68, "observe.objs", "o"},
    {69, "distance", "oov"},
    {70, "stop.cycling", "o"},
    {71, "start.cycling", "o"},
    {73, "end.of.loop", "of"},
    {75, "reverse.loop", "of"},
    {76, "cycle.time", "ov"},
    {77, "stop.motion", "o"},
    {78, "start.motion", "o"},
    {80, "step.time", "ov"},
    {81, "move.obj", "onnnf"},
    {82, "move.obj.v", "ovvvf"},
    {83, "follow.ego", "onf"},
    {84, "wander", "o"},
    {85, "normal.motion", "o"},
    {87, "get.dir", "ov"},
    {88, "ignore.blocks", "o"},
    {89, "observe.blocks", "o"},
    {90, "block", "nnnn"},
    {91, "unblock", ""},
    {98, "load.sound", "n"},
    {99, "sound", "nf"},
    {100, "stop.sound", ""},
    {101, "print", "m"},
    {103, "display", "nnm"},
    {104, "display.v", "vvv"},
    {105, "clear.lines", "nnn"},
    {106, "text.screen", ""},
    {107, "graphics", ""},
    {108, "set.cursor.char", "m"},
    {109, "set.text.attribute", "nn"},
    {111, "configure.screen", "nnn"},
    {112, "status.line.on", ""},
    {113, "status.line.off", ""},
    {114, "set.string", "sm"},
    {115, "get.string", "smnnn"},
    {117, "parse", "s"},
    {119, "prevent.input", ""},
    {121, "set.key", "nnc"},
    {122, "add.to.pic", "nnnnnnn"},
    {125, "save.game", ""},
    {126, "restore.game", ""},
    {130, "random", "nnv"},
    {131, "program.control", ""},
    {132, "player.control", ""},
    {134, "quit", "n"},
    {139, "init.joy", ""},
    {140, "toggle.monitor", ""},
    {142, "script.size", "n"},
    {143, "set.game.id", "m"},
    {147, "reposition.to", "onn"},
    {148, "reposition.to.v", "ovv"},
    {151, "print.at", "mnnn"},
    {154, "clear.text.rect", "nnnnn"},
    {156, "set.menu", "m"},
    {157, "set.menu.item", "mc"},
    {158, "submit.menu", ""},
    {159, "enable.item", "c"},
    {160, "disable.item", "c"},
    {161, "menu.input", ""},
    {169, "close.window", ""},
    {170, "set.simple", "s"},
    {173, "hold.key", ""},
});

constexpr auto kTests = std::to_array<Command>({
    {1, "equaln", "vn"},
    {2, "equalv", "vv"},
    {3, "lessn", "vn"},
    {4, "lessv", "vv"},
    {5, "greatern", "vn"},
    {6, "greaterv", "vv"},
    {7, "isset", "f"},
    {11, "posn", "onnnn"},
    {12, "controller", "c"},
    {13, "have.key", ""},
    {14, "said", ""},
});

// find() looks them up by halves.
static_assert(std::ranges::is_sorted(kActions, {}, &Command::number));
static_assert(std::ranges::is_sorted(kTests, {}, &Command::number));

const Command *find(std::span<const Command> commands, uint8_t number) {
    const auto found = std::ranges::lower_bound(commands, number, {}, &Command::number);
    return found != commands.end() && found->number == number ? &*found : nullptr;
}

} // namespace

const Command *findAction(uint8_t number) {
    return find(kActions, number);
}

const Command *findTest(uint8_t number) {
    return find(kTests, number);
}

} // namespace reluva::agi
