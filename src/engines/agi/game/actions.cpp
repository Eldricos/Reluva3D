// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What each action and test of the scripts does
// (docs/engines/agi/games/mumg/formats/commands.md lists them, with what
// their arguments are). What the original does was read at the address its
// own tables give for the number.

#include "engines/agi/game/interpreter.h"

#include <algorithm>
#include <array>
#include <span>

namespace reluva::agi {

namespace {

using Arguments = std::span<const uint8_t>;

std::string numbered(const char *kind, uint8_t number) {
    return std::string(kind) + " " + std::to_string(number);
}

} // namespace

struct Interpreter::Actions {
    using Do = void (*)(Interpreter &, Arguments);
    struct Entry {
        std::string_view name;
        Do run;
    };

    /** What an action does, by its number; null for one that isn't here. */
    static Do find(uint8_t number) {
        static const std::array<Do, 256> kByNumber = byNumber();
        return kByNumber[number];
    }

private:
    static uint8_t &variable(Interpreter &in, uint8_t number) { return in._state.variables[number]; }
    static Figure &figure(Interpreter &in, uint8_t number) { return in._stage.figure(number); }

    static void setView(Interpreter &in, uint8_t number, uint8_t view) {
        if (!in._library.loaded(ResourceType::kView, view))
            return in._state.fail(numbered("View", view) + " is used, but isn't loaded.");
        in._stage.setView(figure(in, number), view, in._library.view(view));
    }

    static void unload(Interpreter &in, ResourceType type, uint8_t number) {
        if (!in._library.loaded(type, number))
            return in._state.fail(std::string(resourceTypeName(type)) + " " + std::to_string(number) +
                                  " is discarded, but isn't loaded.");
        in._library.unload(type, number);
        in._stage.redraw();
    }

    static void drawPicture(Interpreter &in, uint8_t number) {
        if (!in._library.loaded(ResourceType::kPicture, number))
            return in._state.fail(numbered("Picture", number) + " is drawn, but isn't loaded.");
        in._stage.drawPicture(*in._library.picture(number));
    }

    static void addToPicture(Interpreter &in, Arguments a) {
        const uint8_t loop = a[1];
        const uint8_t cel = a[2];
        const std::shared_ptr<const View> view = in._library.view(a[0]);
        if (!view || !in._library.loaded(ResourceType::kView, a[0]) || loop >= view->loops.size() ||
            cel >= view->loops[loop].cels.size())
            return in._state.fail(numbered("View", a[0]) + " has nothing to add to the picture.");
        in._stage.addToPicture(view->loops[loop].cels[cel], a[3], a[4], a[5], a[6]);
    }

    static void quit(Interpreter &in, uint8_t withoutAsking) {
        in.stopSound();
        if (withoutAsking != 1) {
            in.closeWindow();
            in._screen.openWindow("Press ENTER to quit.\nPress ESC to keep playing.", {}, in);
            const bool sure = in.waitAtWindow();
            in.closeWindow();
            if (!sure)
                return;
        }
        in._ending = true;
    }

    static std::array<Do, 256> byNumber();

    static const std::array<Entry, 116> kEntries;
};

using In = Interpreter;

const std::array<Interpreter::Actions::Entry, 116> Interpreter::Actions::kEntries = {{
    // Variables. A sum over 255 or under 0 goes round, but for these two.
    {"increment", [](In &in, Arguments a) { variable(in, a[0]) += variable(in, a[0]) < 255 ? 1 : 0; }},
    {"decrement", [](In &in, Arguments a) { variable(in, a[0]) -= variable(in, a[0]) > 0 ? 1 : 0; }},
    {"assignn", [](In &in, Arguments a) { variable(in, a[0]) = a[1]; }},
    {"assignv", [](In &in, Arguments a) { variable(in, a[0]) = variable(in, a[1]); }},
    {"addn", [](In &in, Arguments a) { variable(in, a[0]) += a[1]; }},
    {"addv", [](In &in, Arguments a) { variable(in, a[0]) += variable(in, a[1]); }},
    {"subn", [](In &in, Arguments a) { variable(in, a[0]) -= a[1]; }},
    {"subv", [](In &in, Arguments a) { variable(in, a[0]) -= variable(in, a[1]); }},
    {"lindirectv", [](In &in, Arguments a) { variable(in, variable(in, a[0])) = variable(in, a[1]); }},
    {"rindirect", [](In &in, Arguments a) { variable(in, a[0]) = variable(in, variable(in, a[1])); }},
    {"lindirectn", [](In &in, Arguments a) { variable(in, variable(in, a[0])) = a[1]; }},
    {"random",
     [](In &in, Arguments a) { variable(in, a[2]) = uint8_t(a[0] + in._dice.below(std::max(a[1] - a[0] + 1, 1))); }},

    // Flags.
    {"set", [](In &in, Arguments a) { in._state.flags[a[0]] = true; }},
    {"reset", [](In &in, Arguments a) { in._state.flags[a[0]] = false; }},
    {"toggle", [](In &in, Arguments a) { in._state.flags[a[0]] = !in._state.flags[a[0]]; }},
    {"reset.v", [](In &in, Arguments a) { in._state.flags[variable(in, a[0])] = false; }},

    // Rooms, and other scripts.
    {"new.room", [](In &in, Arguments a) { in.changeRoom(a[0]); }},
    {"load.logics", [](In &in, Arguments a) { in.load(ResourceType::kLogic, a[0]); }},
    {"call", [](In &in, Arguments a) { in.runScript(a[0]); }},
    {"call.v", [](In &in, Arguments a) { in.runScript(variable(in, a[0])); }},

    // Pictures and views.
    {"load.pic", [](In &in, Arguments a) { in.load(ResourceType::kPicture, variable(in, a[0])); }},
    {"draw.pic", [](In &in, Arguments a) { drawPicture(in, variable(in, a[0])); }},
    {"show.pic",
     [](In &in, Arguments) {
         in._state.flags[flag::kWindowStays] = false;
         in.closeWindow();
         in._stage.showPicture();
     }},
    {"discard.pic", [](In &in, Arguments a) { unload(in, ResourceType::kPicture, variable(in, a[0])); }},
    {"load.view", [](In &in, Arguments a) { in.load(ResourceType::kView, a[0]); }},
    {"load.view.v", [](In &in, Arguments a) { in.load(ResourceType::kView, variable(in, a[0])); }},
    {"discard.view", [](In &in, Arguments a) { unload(in, ResourceType::kView, a[0]); }},
    {"add.to.pic", [](In &in, Arguments a) { addToPicture(in, a); }},

    // Figures: how they look.
    {"animate.obj", [](In &in, Arguments a) { in._stage.animate(figure(in, a[0])); }},
    {"unanimate.all", [](In &in, Arguments) { in._stage.unanimateAll(); }},
    {"draw", [](In &in, Arguments a) { in._stage.draw(figure(in, a[0])); }},
    {"erase", [](In &in, Arguments a) { in._stage.erase(figure(in, a[0])); }},
    {"set.view", [](In &in, Arguments a) { setView(in, a[0], a[1]); }},
    {"set.view.v", [](In &in, Arguments a) { setView(in, a[0], variable(in, a[1])); }},
    {"set.loop", [](In &in, Arguments a) { in._stage.setLoop(figure(in, a[0]), a[1]); }},
    {"fix.loop", [](In &in, Arguments a) { figure(in, a[0]).flags |= kFixedLoop; }},
    {"release.loop", [](In &in, Arguments a) { figure(in, a[0]).flags &= uint16_t(~kFixedLoop); }},
    {"set.cel",
     [](In &in, Arguments a) {
         in._stage.setCel(figure(in, a[0]), a[1]);
         figure(in, a[0]).flags &= uint16_t(~kKeepsCel);
     }},
    {"set.cel.v",
     [](In &in, Arguments a) {
         in._stage.setCel(figure(in, a[0]), variable(in, a[1]));
         figure(in, a[0]).flags &= uint16_t(~kKeepsCel);
     }},
    {"current.cel", [](In &in, Arguments a) { variable(in, a[1]) = figure(in, a[0]).cel; }},
    {"current.loop", [](In &in, Arguments a) { variable(in, a[1]) = figure(in, a[0]).loop; }},
    {"set.priority",
     [](In &in, Arguments a) {
         figure(in, a[0]).flags |= kFixedPriority;
         figure(in, a[0]).priority = a[1];
     }},
    {"set.priority.v",
     [](In &in, Arguments a) {
         figure(in, a[0]).flags |= kFixedPriority;
         figure(in, a[0]).priority = variable(in, a[1]);
     }},
    {"release.priority", [](In &in, Arguments a) { figure(in, a[0]).flags &= uint16_t(~kFixedPriority); }},
    {"get.priority", [](In &in, Arguments a) { variable(in, a[1]) = figure(in, a[0]).priority; }},
    {"stop.update", [](In &in, Arguments a) { in._stage.setUpdated(figure(in, a[0]), false); }},
    {"start.update", [](In &in, Arguments a) { in._stage.setUpdated(figure(in, a[0]), true); }},
    {"force.update", [](In &in, Arguments) { in._stage.forceUpdate(); }},
    {"stop.cycling", [](In &in, Arguments a) { figure(in, a[0]).flags &= uint16_t(~kCycling); }},
    {"start.cycling", [](In &in, Arguments a) { figure(in, a[0]).flags |= kCycling; }},
    {"end.of.loop", [](In &in, Arguments a) { in._stage.playLoop(figure(in, a[0]), Cycling::kToLast, a[1]); }},
    {"reverse.loop", [](In &in, Arguments a) { in._stage.playLoop(figure(in, a[0]), Cycling::kToFirst, a[1]); }},
    {"cycle.time",
     [](In &in, Arguments a) {
         figure(in, a[0]).celTime = variable(in, a[1]);
         figure(in, a[0]).celsLeft = variable(in, a[1]);
     }},

    // Figures: where they are, and how they move.
    {"position", [](In &in, Arguments a) { in._stage.position(figure(in, a[0]), a[1], a[2]); }},
    {"position.v",
     [](In &in, Arguments a) {
         in._stage.position(figure(in, a[0]), variable(in, a[1]), variable(in, a[2]));
     }},
    {"get.posn",
     [](In &in, Arguments a) {
         variable(in, a[1]) = uint8_t(figure(in, a[0]).x);
         variable(in, a[2]) = uint8_t(figure(in, a[0]).y);
     }},
    {"reposition.to", [](In &in, Arguments a) { in._stage.reposition(figure(in, a[0]), a[1], a[2]); }},
    {"reposition.to.v",
     [](In &in, Arguments a) {
         in._stage.reposition(figure(in, a[0]), variable(in, a[1]), variable(in, a[2]));
     }},
    {"ignore.horizon", [](In &in, Arguments a) { figure(in, a[0]).flags |= kIgnoresHorizon; }},
    {"observe.horizon", [](In &in, Arguments a) { figure(in, a[0]).flags &= uint16_t(~kIgnoresHorizon); }},
    {"set.horizon", [](In &in, Arguments a) { in._stage.setHorizon(a[0]); }},
    {"ignore.objs", [](In &in, Arguments a) { figure(in, a[0]).flags |= kIgnoresObjects; }},
    {"observe.objs", [](In &in, Arguments a) { figure(in, a[0]).flags &= uint16_t(~kIgnoresObjects); }},
    {"ignore.blocks", [](In &in, Arguments a) { figure(in, a[0]).flags |= kIgnoresBlocks; }},
    {"observe.blocks", [](In &in, Arguments a) { figure(in, a[0]).flags &= uint16_t(~kIgnoresBlocks); }},
    {"block", [](In &in, Arguments a) { in._stage.setBlock({a[0], a[1], a[2], a[3]}); }},
    {"unblock", [](In &in, Arguments) { in._stage.setBlock({}); }},
    {"distance",
     [](In &in, Arguments a) {
         variable(in, a[2]) = in._stage.distance(figure(in, a[0]), figure(in, a[1]));
     }},
    {"step.time",
     [](In &in, Arguments a) {
         figure(in, a[0]).stepTime = variable(in, a[1]);
         figure(in, a[0]).stepsLeft = variable(in, a[1]);
     }},
    {"get.dir", [](In &in, Arguments a) { variable(in, a[1]) = figure(in, a[0]).direction; }},
    {"stop.motion", [](In &in, Arguments a) { in._stage.stopMoving(figure(in, a[0])); }},
    {"start.motion", [](In &in, Arguments a) { in._stage.startMoving(figure(in, a[0])); }},
    {"normal.motion", [](In &in, Arguments a) { figure(in, a[0]).motion = Motion::kNormal; }},
    {"wander", [](In &in, Arguments a) { in._stage.wander(figure(in, a[0])); }},
    {"follow.ego", [](In &in, Arguments a) { in._stage.follow(figure(in, a[0]), a[1], a[2]); }},
    {"move.obj", [](In &in, Arguments a) { in._stage.moveTo(figure(in, a[0]), a[1], a[2], a[3], a[4]); }},
    {"move.obj.v",
     [](In &in, Arguments a) {
         in._stage.moveTo(figure(in, a[0]), variable(in, a[1]), variable(in, a[2]), variable(in, a[3]), a[4]);
     }},
    {"program.control", [](In &in, Arguments) { in._state.playerControl = false; }},
    {"player.control",
     [](In &in, Arguments) {
         in._state.playerControl = true;
         figure(in, 0).motion = Motion::kNormal;
     }},

    // Sounds.
    {"load.sound", [](In &in, Arguments a) { in.load(ResourceType::kSound, a[0]); }},
    {"sound", [](In &in, Arguments a) { in.playSound(a[0], a[1]); }},
    {"stop.sound", [](In &in, Arguments) { in.stopSound(); }},

    // Text.
    {"print", [](In &in, Arguments a) { in.print(in.messageText(a[0]), {}); }},
    {"print.at", [](In &in, Arguments a) { in.print(in.messageText(a[0]), {a[1], a[2], a[3]}); }},
    {"close.window", [](In &in, Arguments) { in.closeWindow(); }},
    {"display", [](In &in, Arguments a) { in.display(a[0], a[1], in.messageText(a[2])); }},
    {"display.v",
     [](In &in, Arguments a) {
         in.display(variable(in, a[0]), variable(in, a[1]), in.messageText(variable(in, a[2])));
     }},
    {"clear.lines",
     [](In &in, Arguments a) { in._screen.clearCells(a[0], 0, a[1], kTextColumns - 1, a[2]); }},
    {"clear.text.rect", [](In &in, Arguments a) { in._screen.clearCells(a[0], a[1], a[2], a[3], a[4]); }},
    {"set.text.attribute", [](In &in, Arguments a) { in._screen.setTextColours(a[0], a[1]); }},
    {"text.screen", [](In &in, Arguments) { in._screen.openTextScreen(); }},
    {"graphics",
     [](In &in, Arguments) {
         in._screen.closeTextScreen(in._stage.canvas());
         in.showStatus();
     }},
    {"configure.screen",
     [](In &in, Arguments a) {
         // The second is the row the player types in, which this game never lets them do.
         in._screen.setPictureRow(a[0]);
         in._statusRow = a[2];
     }},
    {"status.line.on",
     [](In &in, Arguments) {
         in._statusShown = true;
         in.showStatus();
     }},
    {"status.line.off",
     [](In &in, Arguments) {
         in._statusShown = false;
         in._screen.clearCells(in._statusRow, 0, in._statusRow, kTextColumns - 1, 0);
     }},
    {"set.cursor.char",
     [](In &in, Arguments a) {
         const std::string text = in.messageText(a[0]);
         in._cursor = text.empty() ? '\0' : text[0];
     }},
    {"set.string",
     [](In &in, Arguments a) {
         constexpr size_t kLongest = 39;
         if (a[0] < in._state.strings.size())
             in._state.strings[a[0]] = in.messageText(a[1]).substr(0, kLongest);
     }},
    {"get.string",
     [](In &in, Arguments a) {
         if (a[0] >= in._state.strings.size())
             return;
         in._state.strings[a[0]].clear();
         in._state.strings[a[0]] = in.ask(a[2], a[3], in.messageText(a[1]), a[4]);
     }},
    {"parse", [](In &in, Arguments a) { in.understand(in.string(a[0])); }},
    // Typing between cycles: no script here lets the player.
    {"prevent.input", [](In &, Arguments) {}},

    // Keys and menus.
    {"set.key", [](In &in, Arguments a) { in._keys.add(uint16_t(a[0] | a[1] << 8), a[2]); }},
    {"hold.key", [](In &in, Arguments) { in._input.holdKeys(); }},
    // Reluva's controllers need no setting up; the original then forgets what was pressed.
    {"init.joy", [](In &in, Arguments) { in._input.clear(); }},
    {"set.menu", [](In &in, Arguments a) { in._menus.addMenu(in.messageText(a[0])); }},
    {"set.menu.item", [](In &in, Arguments a) { in._menus.addItem(in.messageText(a[0]), a[1]); }},
    {"submit.menu", [](In &in, Arguments) { in._menus.close(); }},
    {"enable.item", [](In &in, Arguments a) { in._menus.enable(a[0], true); }},
    {"disable.item", [](In &in, Arguments a) { in._menus.enable(a[0], false); }},
    {"menu.input", [](In &in, Arguments) { in._menusAsked = in._menusAsked || in._state.flags[flag::kMenus]; }},

    // The game itself.
    {"quit", [](In &in, Arguments a) { quit(in, a[0]); }},
    // Saving and loading aren't here yet. Without a saved game there's
    // nothing to load, and the player goes on to a new one.
    {"save.game", [](In &, Arguments) {}},
    {"restore.game", [](In &, Arguments) {}},
    {"set.simple", [](In &, Arguments) {}},
    // These mean nothing here: how much memory to keep for what is loaded,
    // which game this is, and which of a CGA's two monitors is used.
    {"script.size", [](In &, Arguments) {}},
    {"set.game.id", [](In &, Arguments) {}},
    {"toggle.monitor", [](In &, Arguments) {}},
}};

struct Interpreter::Tests {
    using Ask = bool (*)(Interpreter &, const Test &);
    struct Entry {
        std::string_view name;
        Ask run;
    };

    /** What a test asks, by its number; null for one that isn't here. */
    static Ask find(uint8_t number) {
        static const std::array<Ask, 256> kByNumber = byNumber();
        return kByNumber[number];
    }

private:
    /** A test's argument, and the variable it names. */
    ///@{
    static uint8_t argument(const Test &test, size_t which) { return test.arguments[which]; }
    static uint8_t variable(const Interpreter &in, const Test &test, size_t which) {
        return in._state.variables[argument(test, which)];
    }
    ///@}

    /** Whether a figure's left foot is in a part of the picture, its edges included. */
    static bool isInPart(Interpreter &in, const Test &test) {
        const std::vector<uint8_t> &a = test.arguments;
        const Figure &figure = in._stage.figure(a[0]);
        return figure.x >= a[1] && figure.y >= a[2] && figure.x <= a[3] && figure.y <= a[4];
    }

    static bool wasSaid(Interpreter &in, const Test &test) {
        std::array<bool, 256> &flags = in._state.flags;
        if (!flags[flag::kTyped] || flags[flag::kUnderstood] || !said(in._typed, test.words))
            return false;
        flags[flag::kUnderstood] = true;
        return true;
    }

    static std::array<Ask, 256> byNumber();

    static const std::array<Entry, 11> kEntries;
};

const std::array<Interpreter::Tests::Entry, 11> Interpreter::Tests::kEntries = {{
    {"equaln", [](In &in, const Test &t) { return variable(in, t, 0) == argument(t, 1); }},
    {"equalv", [](In &in, const Test &t) { return variable(in, t, 0) == variable(in, t, 1); }},
    {"lessn", [](In &in, const Test &t) { return variable(in, t, 0) < argument(t, 1); }},
    {"lessv", [](In &in, const Test &t) { return variable(in, t, 0) < variable(in, t, 1); }},
    {"greatern", [](In &in, const Test &t) { return variable(in, t, 0) > argument(t, 1); }},
    {"greaterv", [](In &in, const Test &t) { return variable(in, t, 0) > variable(in, t, 1); }},
    {"isset", [](In &in, const Test &t) { return in._state.flags[argument(t, 0)]; }},
    {"posn", isInPart},
    {"controller", [](In &in, const Test &t) { return bool(in._controllers[argument(t, 0)]); }},
    {"have.key", [](In &in, const Test &) { return in.haveKey(); }},
    {"said", wasSaid},
}};

namespace {

/** A table of commands found by their numbers, from entries that have their names. */
template<typename Function, typename Entries>
std::array<Function, 256> numberedTable(const Entries &entries, const Command *(*find)(uint8_t)) {
    std::array<Function, 256> found{};
    for (size_t number = 0; number < found.size(); ++number) {
        const Command *const command = find(uint8_t(number));
        for (const auto &entry : entries)
            if (command && entry.name == command->name)
                found[number] = entry.run;
    }
    return found;
}

} // namespace

std::array<Interpreter::Actions::Do, 256> Interpreter::Actions::byNumber() {
    return numberedTable<Do>(kEntries, findAction);
}

std::array<Interpreter::Tests::Ask, 256> Interpreter::Tests::byNumber() {
    return numberedTable<Ask>(kEntries, findTest);
}

bool Interpreter::can(const Command &command) {
    if (findTest(command.number) == &command)
        return Tests::find(command.number) != nullptr;
    return command.number == kReturnAction || Actions::find(command.number) != nullptr;
}

void Interpreter::act(const Instruction &instruction) {
    const Actions::Do action = Actions::find(instruction.action->number);
    if (!action)
        return _state.fail("The scripts use action " + std::to_string(instruction.action->number) + ", " +
                           std::string(instruction.action->name) + ", which can't be done yet.");
    action(*this, instruction.arguments);
}

bool Interpreter::isTrue(const Instruction &instruction) {
    const auto holds = [this](const Test &test) {
        const Tests::Ask ask = Tests::find(test.command->number);
        return (ask && ask(*this, test)) != test.negated;
    };
    return std::ranges::all_of(instruction.tests,
                               [&](const std::vector<Test> &group) { return std::ranges::any_of(group, holds); });
}

} // namespace reluva::agi
