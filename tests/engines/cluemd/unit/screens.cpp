// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Clue: Master Detective's alerts, menus, pointer and choice of players, on
// a made-up install whose letters can be read back off the screen.

#include "common/headless_system.h"
#include "engines/cluemd/game/game_data.h"
#include "engines/cluemd/ui/alert.h"
#include "engines/cluemd/ui/desk.h"
#include "engines/cluemd/ui/setup_screen.h"
#include "engines/cluemd/ui/shortcuts.h"
#include "engines/cluemd/ui/stage.h"
#include "tests/engines/cluemd/install.h"
#include "tests/engines/cluemd/pressing.h"
#include "tests/engines/cluemd/rig.h"
#include "tests/support/test.h"

#include <map>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::cluemd;
using test::click;
using test::focus;
using test::mouse;
using test::pause;
using test::press;
using test::read;
using test::reads;
using test::release;
using test::Rig;
using test::tap;
using test::typed;

namespace {

void testAlertLayout() {
    const Alert two("[3][|Twelve chars|ab][Yes|Never]");
    CHECK(two.lines == std::vector<std::string>({"", "Twelve chars", "ab"}));
    CHECK(two.box == Cells(14, 9, 28, 15));
    CHECK(two.buttons.size() == 2 && two.buttons[0].cells == Cells(16, 13, 19, 14) &&
          two.buttons[1].cells == Cells(21, 13, 26, 14));
    CHECK(two.buttonAt({16 * 8, 13 * 8}) == 1 && two.buttonAt({19 * 8, 13 * 8}) == 0);
    CHECK(two.buttonAt({26 * 8 - 1, 14 * 8 - 1}) == 2 && two.buttonAt({22 * 8, 14 * 8}) == 0);
    const Alert one("[0][Odd][Ok]");
    CHECK(one.buttons.size() == 1 && one.buttons[0].cells == Cells(19, 12, 21, 13));
    // Whatever is written, there's something to show.
    for (const char *written : {"", "[", "no brackets", "[0][", "[0][a][", "]][["})
        CHECK(Alert(written).lines.size() == 1);
}

void testAlertAnswers(const std::filesystem::path &tmp) {
    Rig rig(tmp);
    rig.stage.canvas().write(15, 10, 7, "behind");
    const std::string alert = "[3][|Twelve chars|ab][Yes|Never]";
    // Only a release on a button counts.
    rig.system.steps = {reads(15, 10, "Twelve chars"), reads(16, 13, "Yes"), press(130, 106),
                        tap(key::kBackspace),          release(5, 5),        click(170, 106)};
    CHECK(ask(rig.stage, alert) == 2 && rig.system.done());
    CHECK(read(rig.stage.canvas().surface(), 15, 10, 6) == "behind");
    rig.system.steps.insert(rig.system.steps.end(),
                            {click(130, 106), tap(key::kReturn), tap(key::kKpEnter), tap(key::kEscape), test::leave()});
    CHECK(ask(rig.stage, alert) == 1);
    CHECK(ask(rig.stage, alert) == 1);
    CHECK(ask(rig.stage, alert) == 1);
    CHECK(ask(rig.stage, alert) == 0);
    CHECK(ask(rig.stage, alert) == 0 && rig.system.done());
    CHECK(rig.stage.next().kind == Input::Kind::kLeave); // still
}

void testMenus(const std::filesystem::path &tmp) {
    Rig rig(tmp);
    MenuBar menus(rig.data.program.text.menus);
    menus.draw(rig.stage.canvas());
    CHECK(read(rig.stage.canvas().surface(), 0, 0, 25) ==
          " Menu 0" + std::string(2, '\0') + " Menu 1" + std::string(2, '\0') + " Menu 2");
    CHECK(menus.menuAt({7, 4}) == 0 && menus.menuAt({8, 0}) == 1 && menus.menuAt({63, 6}) == 1);
    CHECK(menus.menuAt({64, 4}) == 0 && menus.menuAt({80, 4}) == 2 && menus.menuAt({80, 7}) == 0);
    CHECK(menus.menuAt({224, 4}) == 4 && menus.menuAt({290, 4}) == 0);

    menus.setTicked(Command::kPrintGame, true);
    menus.setEnabled(Command::kSounds, false);
    const auto inverted = [](int row, bool is) {
        return test::Step([=](const Surface &shown) { CHECK((shown.row(row * 8 + 7)[19 * 8] == 15) == is); });
    };
    rig.system.steps = {reads(19, 2, "Item 6"), reads(19, 3, "Item 7/"), mouse(EventType::kMouseMove, 155, 20),
                        inverted(2, true),      inverted(3, false),      mouse(EventType::kMouseMove, 155, 41),
                        inverted(2, false),     inverted(5, false),      press(155, 25),
                        inverted(3, true),      release(155, 25)};
    CHECK(menus.choose(rig.stage, 3) == Command::kPrintGame);
    rig.system.steps.insert(rig.system.steps.end(), {click(155, 41), click(215, 25), test::leave()});
    for (int i = 0; i < 3; ++i) // an item that's off, beside them, and leaving
        CHECK(menus.choose(rig.stage, 3) == Command::kNone);
    CHECK(rig.system.done());
}

void testDesk(const std::filesystem::path &tmp) {
    Rig rig(tmp);
    Desk desk(rig.stage, rig.data);
    desk.clear();
    CHECK(desk.menus().ticked(Command::kComments) && desk.menus().ticked(Command::kSounds) &&
          !desk.menus().ticked(Command::kFastGame));
    const auto choose = [&](int menu, int item) {
        const int x = menu * 72 - 60;
        rig.system.steps.insert(rig.system.steps.end(), {click(x, 3), click(x, (item + 1) * 8)});
    };
    const auto then = [&](std::vector<test::Step> steps) {
        rig.system.steps.insert(rig.system.steps.end(), steps.begin(), steps.end());
    };
    // A press on the bar is the screen's to ignore.
    const auto wait = [&] {
        Outcome outcome = desk.wait();
        while (outcome == Outcome::kGoOn && !rig.system.done())
            outcome = desk.wait();
        return outcome;
    };
    choose(3, 3); // Comments, Sounds and Fast Game
    choose(3, 4);
    choose(3, 6);
    choose(2, 1); // New Game: no, then yes
    then({reads(15, 10, "Once more ?"), tap(key::kEscape)});
    choose(2, 1);
    then({tap(key::kReturn)});
    CHECK(wait() == Outcome::kNewGame && rig.system.done());
    CHECK(!desk.menus().ticked(Command::kComments) && !desk.menus().ticked(Command::kSounds) &&
          desk.menus().ticked(Command::kFastGame));

    // About is a screen with the menus still on it.
    choose(1, 1);
    then({reads(1, 2, "about 0"), reads(1, 20, "about 18"), reads(15, 22, test::kCluemdExit), click(100, 180)});
    choose(3, 3);
    then({click(125, 180), press(20, 20)});
    CHECK(wait() == Outcome::kGoOn && rig.system.done());
    CHECK(desk.menus().ticked(Command::kComments) && rig.stage.pointer() == Point(20, 20));
    CHECK(read(rig.stage.canvas().surface(), 1, 2, 7) == std::string(7, '\0'));

    choose(1, 1); // Quit in About leaves both
    choose(2, 5);
    then({tap(key::kReturn)});
    CHECK(wait() == Outcome::kLeave && rig.system.done());
}

void testPointer(const std::filesystem::path &tmp) {
    Rig rig(tmp);
    const auto next = [&](const Event &ev) {
        rig.system.steps.push_back(ev);
        return rig.stage.next().kind;
    };
    CHECK(rig.stage.pointer() == Point(152, 92));
    CHECK(next(mouse(EventType::kMouseMove, 319, 199)) == Input::Kind::kMove);
    CHECK(rig.stage.pointer() == Point(310, 188));
    CHECK(next(press(-5, 0)) == Input::Kind::kPress && rig.stage.pointer() == Point(6, 4));

    // The glass is drawn round where it points, the arrow from there.
    const auto drawn = [&](int x, int y, uint8_t colour) {
        rig.system.steps.push_back({[=](const Surface &shown) { CHECK(shown.row(y)[x] == colour); }});
        next(mouse(EventType::kMouseMove, 100, 50));
    };
    next(mouse(EventType::kMouseMove, 100, 50));
    drawn(94, 44, 0);
    rig.stage.setPointerShown(true);
    drawn(94, 44, 6);
    rig.stage.changePointer();
    drawn(100, 50, 9);
    drawn(94, 44, 0);

    CHECK(rig.stage.next(rig.stage.now()).kind == Input::Kind::kNone);
}

void testSetup(const std::filesystem::path &tmp) {
    Rig rig(tmp);
    Desk desk(rig.stage, rig.data);
    Players players;
    players[9].name = "Zed";
    SetupScreen setup(desk, players);
    // Cards and their introductions; kinds, round again to the first; too few to start.
    rig.system.steps = {reads(0, 9, "player 0"),
                        reads(1, 10, "......."),
                        reads(33, 22, "Zed...."),
                        reads(16, 12, test::kCluemdStart),
                        click(20, 20),
                        reads(17, 10, "intro 0"),
                        tap(key::kReturn),
                        click(300, 160),
                        reads(17, 10, "intro 9"),
                        tap(key::kReturn),
                        click(0, 72),
                        reads(0, 9, "player 1"),
                        click(100, 79)};
    for (int i = 0; i < 5; ++i)
        rig.system.steps.push_back(click(200, 175));
    rig.system.steps.insert(rig.system.steps.end(),
                            {click(140, 100), reads(16, 10, "Not enough"), tap(key::kReturn), click(319, 168),
                             click(319, 168), click(130, 72), click(191, 103)});
    CHECK(setup.run() == Outcome::kGoOn && rig.system.done());
    CHECK(players[0].kind == PlayerKind::kHuman && players[1].kind == PlayerKind::kHuman);
    CHECK(players[2].kind == PlayerKind::kHuman && players[8].kind == PlayerKind::kNeutral);
    CHECK(players[9].kind == PlayerKind::kComputer1);

    // Nothing in Play can be chosen before the game.
    rig.system.steps.insert(rig.system.steps.end(), {click(230, 3), click(230, 20), test::leave()});
    CHECK(setup.run() == Outcome::kLeave && rig.system.done());
}

void testNames(const std::filesystem::path &tmp) {
    Rig rig(tmp);
    Desk desk(rig.stage, rig.data);
    Players players;
    SetupScreen setup(desk, players);
    rig.system.steps = {click(70, 85), reads(9, 10, "_......"), tap(key::kBackspace), typed("Ann"),
                        reads(9, 10, "Ann_..."), tap(key::kBackspace),
                        typed("\xc3\xa9\t"), // letters the game's font hasn't
                        typed("na May"), reads(9, 10, "Anna Ma"), tap(key::kReturn),
                        // On from what's there; the next press ends it, and counts.
                        click(70, 85), tap(key::kBackspace), reads(9, 10, "Anna M_"), click(320, 180),
                        reads(9, 10, "Anna M."), reads(33, 22, "_......"), typed("Bo"), tap(key::kEscape),
                        typed("x"), // not typing any more
                        click(70, 85), test::leave()};
    CHECK(setup.run() == Outcome::kLeave && rig.system.done());
    CHECK(players[1].name == "Anna M" && players[9].name == "Bo");
}

// Keys given to the pointer are letters again while a name is typed.
void testBoundKeys(const std::filesystem::path &tmp) {
    Rig rig(tmp, {{"binding.interface.enter", "key:E"}});
    Desk desk(rig.stage, rig.data);
    Players players;
    SetupScreen setup(desk, players);
    rig.system.steps = {click(70, 85), tap('e'), typed("e"), tap('d'), typed("d"), tap(key::kReturn), test::leave()};
    CHECK(setup.run() == Outcome::kLeave && rig.system.done());
    CHECK(players[1].name == "ed");
}

// The menus' commands that can have an input of their own.
void testShortcuts(const std::filesystem::path &tmp) {
    for (const input::Action &action : shortcutActions())
        CHECK(shortcut(action.id) != Command::kNone);
    CHECK(shortcut("left_click") == Command::kNone);

    Rig rig(tmp, {{"binding.interface.load_game", "key:L"}, {"binding.interface.show_notes", "key:N"}});
    Desk desk(rig.stage, rig.data, tmp / "saves");
    std::vector<Command> played;
    desk.setPlay([&](Command command) {
        played.push_back(command);
        return Outcome::kGoOn;
    });
    desk.menus().setEnabled(Command::kShowNotes, false);
    // Not while it can't be chosen from the menu either, nor over an alert or a menu.
    rig.system.steps = {pause(1),
                        tap('n'),
                        test::Step([&](const Surface &) {
                            CHECK(played.empty());
                            desk.menus().setEnabled(Command::kShowNotes, true);
                        }),
                        tap('n'),
                        test::Step([&](const Surface &) { CHECK(played.size() == 1); }),
                        click(12, 3),
                        tap('n'),
                        click(200, 100),
                        tap('l'),
                        pause(1),
                        reads(13, 10, "message 13"),
                        tap('n'),
                        tap(key::kEscape),
                        press(20, 20)};
    while (!rig.system.done())
        CHECK(desk.wait() == Outcome::kGoOn);
    CHECK(played == std::vector{Command::kShowNotes});
}

// The button held as the window loses the focus: let go of, but nowhere.
void testFocus(const std::filesystem::path &tmp) {
    Rig rig(tmp);
    Desk desk(rig.stage, rig.data);
    const test::Step noMenu = {[](const Surface &shown) { CHECK(read(shown, 1, 2, 6) != "Item 0"); }};
    rig.system.steps = {
        click(12, 3), reads(1, 2, "Item 0"), click(200, 100), press(12, 3), focus(false), focus(true), pause(1),
        noMenu,       release(12, 3),        noMenu,          press(20, 20)};
    while (!rig.system.done())
        CHECK(desk.wait() == Outcome::kGoOn);

    rig.system.steps.push_back(focus(false));
    rig.stage.waitForRelease();
    CHECK(rig.system.done());
}

// A display that shows a picture every so many milliseconds.
struct SlowSystem : HeadlessSystem {
    uint32_t every = 0;
    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        delayMillis(every);
    }
};

// Waits one after the other take as long however many pictures are shown.
void testFrameRate(const std::filesystem::path &tmp) {
    test::makeCluemd(tmp);
    GameData data;
    CHECK(!loadGame(tmp, Display::kEga, data));
    for (const uint32_t every : {0, 6, 23}) { // with Stage's own 10
        SlowSystem system;
        system.every = every;
        Stage stage(system, data, {});
        system.delayMillis(5000);
        const uint64_t start = system.getMillis();
        for (int i = 0; i < 60; ++i)
            CHECK(stage.hold(frames(8)) == Stage::Held::kOver);
        const uint64_t took = system.getMillis() - start;
        CHECK(took >= 60 * frames(8) && took <= 60 * frames(8) + 40);
        // One after some time without any is as long as it says.
        system.delayMillis(1000);
        const uint64_t later = system.getMillis();
        stage.hold(500);
        CHECK(system.getMillis() >= later + 500);
    }
}

} // namespace

static const test::Suite kSuite("cluemd.unit.screens",
                                {
                                    {"alert layout", [](const std::filesystem::path &) { testAlertLayout(); }},
                                    {"alert answers", testAlertAnswers},
                                    {"menus", testMenus},
                                    {"desk", testDesk},
                                    {"pointer", testPointer},
                                    {"setup", testSetup},
                                    {"names", testNames},
                                    {"bound keys", testBoundKeys},
                                    {"shortcuts", testShortcuts},
                                    {"focus", testFocus},
                                    {"frame rate", testFrameRate},
                                });
