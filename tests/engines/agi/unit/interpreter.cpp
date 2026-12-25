// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AGI's unit tests: the interpreter, on games made up of a few scripts.

#include "engines/agi/game/interpreter.h"

#include "tests/engines/agi/install.h"
#include "tests/engines/agi/script.h"
#include "tests/support/test.h"

#include <functional>
#include <map>
#include <string_view>

using namespace reluva;
using namespace reluva::agi;
using namespace reluva::test;

namespace {

/** A game played by a function called at each tick; it ends when that says so, or after a while. */
class Played : public Host {
public:
    using AtTick = std::function<bool(Interpreter &, int tick)>;

    /** Plays scripts, with their messages, by number. */
    Played(const std::filesystem::path &dir,
           const std::map<size_t, std::pair<Bytes, std::vector<std::string>>> &scripts, AtTick atTick = {},
           SoundDevice device = SoundDevice::kTandy)
        : _atTick(std::move(atTick)), game(*this, 1, device) {
        AgiGame files;
        for (const auto &[number, script] : scripts) {
            Bytes code = script.first;
            code.push_back(kReturnAction);
            files.add(ResourceType::kLogic, number, 0, makeLogic(code, script.second));
        }
        files.add(ResourceType::kPicture, 1, 0, {0xf0, 2, 0xf8, 50, 70, 0xff}); // all green
        files.add(ResourceType::kView, 1, 0, makeTwoWayView());
        files.add(ResourceType::kSound, 1, 0, makeSound());
        files.write(dir);
        const Error opened = game.open(dir);
        error = opened ? opened : game.run();
    }

    bool nextTick(const Surface &screen) override {
        constexpr int kLongest = 1000;
        ++ticks;
        shown = screen.pixels;
        return ticks < kLongest && (!_atTick || _atTick(game, ticks));
    }

    void playSound(const std::shared_ptr<const Sound> &sound) override {
        sounds += "play " + std::to_string(sound->duration()) + " at " + std::to_string(ticks) + ". ";
    }
    void stopSound() override { sounds += "stop at " + std::to_string(ticks) + ". "; }
    void setQuieter(uint8_t steps) override { sounds += "quieter by " + std::to_string(steps) + ". "; }

    uint8_t variable(uint8_t number) const { return game.state().variables[number]; }
    bool flag(uint8_t number) const { return game.state().flags[number]; }

private:
    AtTick _atTick;

public:
    Interpreter game;
    int ticks = 0;
    std::string sounds; // what's to be heard
    std::vector<uint8_t> shown;
    Error error = Error::success();
};

// Every action and test the scripts' language has here can be done.
void testAll() {
    for (int number = 0; number < 256; ++number) {
        for (const Command *command : {findAction(uint8_t(number)), findTest(uint8_t(number))})
            if (command && !Interpreter::can(*command))
                fail(std::string(command->name) + " can't be done");
    }
}

void testVariables(const std::filesystem::path &tmp) {
    const Played played(tmp, {{0,
                               {all({
                                    action("assignn", {100, 254}),
                                    action("increment", {100}),
                                    action("increment", {100}), // stays
                                    action("decrement", {101}), // stays
                                    action("addn", {102, 200}),
                                    action("addn", {102, 100}), // goes round
                                    action("subn", {103, 1}),
                                    action("assignv", {104, 102}),
                                    action("addv", {104, 102}),
                                    action("subv", {104, 100}),
                                    // Through a variable with a variable's number.
                                    action("assignn", {110, 120}),
                                    action("lindirectn", {110, 7}),
                                    action("rindirect", {111, 110}),
                                    action("assignn", {110, 121}),
                                    action("lindirectv", {110, 100}),
                                    action("random", {5, 9, 112}),
                                    action("set", {60}),
                                    action("toggle", {61}),
                                    action("toggle", {60}),
                                    action("set", {120}),
                                    action("assignn", {113, 120}),
                                    action("reset.v", {113}),
                                    action("quit", {1}),
                                }),
                                {}}}});
    CHECK(!played.error && played.ticks == 1);
    CHECK(played.variable(100) == 255 && played.variable(101) == 0 && played.variable(102) == 44);
    CHECK(played.variable(103) == 255 && played.variable(104) == uint8_t(88 - 255));
    CHECK(played.variable(120) == 7 && played.variable(111) == 7 && played.variable(121) == 255);
    CHECK(played.variable(112) >= 5 && played.variable(112) <= 9);
    CHECK(!played.flag(60) && played.flag(61) && !played.flag(120));
    // What it's told of the computer, and the flag of a first cycle.
    CHECK(played.variable(variable::kDisplay) == 3);
    CHECK(played.flag(flag::kNewRoom) && played.flag(flag::kSound));
}

void testRooms(const std::filesystem::path &tmp) {
    // Logic 0 counts its cycles, and goes to room 2 at once; what follows new.room isn't done.
    const Bytes main =
        all({action("increment", {100}), when(isUnset(50), all({action("set", {50}), action("call", {5})})),
             action("call.v", {variable::kRoom})});
    const Bytes caller = all({action("new.room", {2}), action("set", {51})});
    const Bytes room = when(isSet(flag::kNewRoom), action("increment", {101}));
    const Played played(tmp, {{0, {main, {}}}, {2, {room, {}}}, {5, {caller, {}}}},
                        [](Interpreter &game, int) { return game.cycles() < 5; });
    CHECK(!played.error && played.variable(variable::kRoom) == 2 && played.variable(variable::kLastRoom) == 0);
    CHECK(!played.flag(51) && played.variable(101) == 1);
    CHECK(played.variable(100) == 6); // twice in the first cycle, and once in the next four
}

void testKeys(const std::filesystem::path &tmp) {
    // A menu's item and a key work controllers; another key is put in its variable.
    const Bytes setUp = all({action("set.menu", {1}), action("set.menu.item", {2, 9}), action("submit.menu"),
                             action("set.key", {'q', 0, 8}), action("set", {flag::kMenus}), action("set", {50})});
    const Bytes main = all({when(isUnset(50), setUp), when(worked(8), action("menu.input")),
                            when(worked(9), action("increment", {101})),
                            when({5, variable::kKey, 0}, action("assignv", {102, variable::kKey}))});
    const Played played(tmp, {{0, {main, {" Menu ", "Item"}}}}, [](Interpreter &game, int tick) {
        if (tick == 3) {
            game.input().addKey('x');
            game.input().addKey('q');
        }
        if (tick == 8)
            game.input().addKey(pckey::kEnter);
        return tick < 20;
    });
    CHECK(!played.error && played.variable(101) == 1 && played.variable(102) == 'x');
}

void testWaitingForKey(const std::filesystem::path &tmp) {
    // if not have.key goto itself
    const Bytes wait = {0xff, 0xfd, 13, 0xff, 3, 0, 0xfe, 0xf7, 0xff};
    const Bytes main = all({wait, action("assignv", {100, variable::kKey}), action("quit", {1})});
    const Played played(tmp, {{0, {main, {}}}}, [](Interpreter &game, int tick) {
        if (tick == 30)
            game.input().addKey('k');
        return true;
    });
    CHECK(!played.error && played.ticks == 30 && played.variable(100) == 'k');
}

void testWindows(const std::filesystem::path &tmp) {
    const Bytes main =
        all({action("print", {1}),                               // until Enter
             action("assignn", {variable::kWindowTime, 3}),      // a second and a half
             action("print", {1}), action("assignv", {100, 11}), // the seconds then
             action("set", {flag::kWindowStays}), action("print.at", {1, 5, 5, 20}), action("quit", {1})});
    const Played played(tmp, {{0, {main, {"Hello"}}}}, [](Interpreter &game, int tick) {
        if (tick == 10)
            game.input().addKey('x');
        if (tick == 15)
            game.input().addKey(pckey::kEnter);
        return true;
    });
    CHECK(!played.error && played.ticks == 45 && played.variable(100) == 2);
    CHECK(played.variable(variable::kWindowTime) == 0 && !played.flag(flag::kWindowStays));
}

void testTyping(const std::filesystem::path &tmp) {
    const Bytes main = all({action("set.cursor.char", {2}), action("get.string", {3, 1, 5, 2, 4}),
                            action("get.string", {4, 1, 6, 2, 4}), action("set.string", {5, 3}), action("quit", {1})});
    const Played played(tmp, {{0, {main, {"Name: ", "_", "%s3 is as it is"}}}}, [](Interpreter &game, int tick) {
        CHECK(game.typing() == (tick > 1));
        if (tick == 3)
            for (const char character : std::string_view("Annabel\b\bn\r"))
                game.input().addKey(uint8_t(character));
        if (tick == 5)
            for (const char character : std::string_view("no\x1b"))
                game.input().addKey(uint8_t(character));
        return true;
    });
    const auto &strings = played.game.state().strings;
    CHECK(!played.error && strings[3] == "Ann" && strings[4].empty() && strings[5] == "%s3 is as it is");
}

void testSound(const std::filesystem::path &tmp) {
    // The sound's first part is 310 sixtieths long, and ends one after: 104 ticks.
    const Bytes play = all({action("set", {50}), action("load.sound", {1}), action("sound", {1, 60})});
    const Bytes main = all({when(isUnset(50), play), when(isSet(60), action("quit", {1}))});
    for (const SoundDevice device : {SoundDevice::kTandy, SoundDevice::kSpeaker}) {
        const Played played(tmp, {{0, {main, {}}}}, {}, device);
        CHECK(!played.error && played.ticks == 105);
        CHECK(played.sounds == "play 310 at 1. ");
        const bool tandy = device == SoundDevice::kTandy;
        CHECK(played.variable(variable::kComputer) == (tandy ? 2 : 0));
        CHECK(played.variable(variable::kVoices) == (tandy ? 3 : 1) && played.flag(flag::kThreeVoices) == tandy);
    }
    // With the sound off it's over at once, unheard.
    const Bytes off = all({action("reset", {flag::kSound}), main});
    const Played quiet(tmp, {{0, {off, {}}}});
    CHECK(!quiet.error && quiet.ticks == 2 && quiet.sounds.find("play") == std::string::npos);
    // One takes the place of another, whose flag is set; and the volume is told of.
    const Bytes twice = all({play, action("assignn", {variable::kQuieter, 4}), action("sound", {1, 61})});
    const Bytes other = all({when(isUnset(50), twice), when(isSet(61), action("quit", {1}))});
    const Played changed(tmp, {{0, {other, {}}}});
    CHECK(!changed.error && changed.flag(60));
    CHECK(changed.sounds == "play 310 at 1. stop at 1. play 310 at 1. quieter by 4. ");
}

void testFigure(const std::filesystem::path &tmp) {
    // The player, drawn on a green picture, walks as told, and stops when the direction is let go.
    const Bytes setUp =
        all({action("set", {50}), action("hold.key"), action("assignn", {90, 1}), action("load.pic", {90}),
             action("draw.pic", {90}), action("load.view", {1}), action("animate.obj", {0}),
             action("position", {0, 50, 100}), action("set.view", {0, 1}), action("draw", {0}), action("show.pic")});
    const Bytes main = all({when(isUnset(50), setUp), action("get.posn", {0, 100, 101})});
    const Played played(tmp, {{0, {main, {}}}}, [](Interpreter &game, int tick) {
        if (tick == 3)
            game.input().addDirection(3);
        if (tick == 13)
            game.input().addDirection(0);
        return tick < 30;
    });
    CHECK(!played.error && played.variable(100) == 60 && played.variable(101) == 100);
    constexpr uint8_t kGreen = 2;
    const auto pixel = [&](int x, int y) { return played.shown[size_t(y) * kScreenWidth + size_t(x)]; };
    CHECK(pixel(80, 100) == kGreen && pixel(120, 99) != kGreen);
}

/** Why a game with this first script stops. */
std::string faultOf(const std::filesystem::path &tmp, const Bytes &code) {
    return Played(tmp, {{0, {code, {}}}}).error.message;
}

void testFaults(const std::filesystem::path &tmp) {
    CHECK(faultOf(tmp, action("sound", {1, 60})) == "Sound 1 is played, but isn't loaded.");
    CHECK(faultOf(tmp, action("draw", {0})) == "Figure 0 is drawn, but has no view.");
    CHECK(faultOf(tmp, action("set.view", {0, 1})) == "View 1 is used, but isn't loaded.");
    CHECK(!faultOf(tmp, action("new.room", {9})).empty());
    CHECK(!faultOf(tmp, {250}).empty()); // no such action
    // A script that never ends still lets the player leave.
    const Played endless(tmp, {{0, {{0xfe, 0xfd, 0xff}, {}}}}, [](Interpreter &, int tick) { return tick < 5; });
    CHECK(!endless.error && endless.ticks == 5);
}

} // namespace

static const reluva::test::Suite kSuite("agi.unit.interpreter",
                                        {
                                            {"every command", [](const std::filesystem::path &) { testAll(); }},
                                            {"variables", testVariables},
                                            {"rooms", testRooms},
                                            {"keys", testKeys},
                                            {"waiting for a key", testWaitingForKey},
                                            {"windows", testWindows},
                                            {"typing", testTyping},
                                            {"sound", testSound},
                                            {"figure", testFigure},
                                            {"faults", testFaults},
                                        });
