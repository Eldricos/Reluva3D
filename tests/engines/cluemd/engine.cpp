// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Clue: Master Detective as a whole, without the game's files: an install
// made up here is found, played as far as it goes, and shown in the data
// viewer. What happens goes in a record (tests/support/record.h), compared
// with tests/engines/cluemd/data/engine-record.txt.
//
//   reluva-tests cluemd.engine [--update]

#include "engines/registry.h"
#include "engines/viewer_registry.h"
#include "tests/engines/cluemd/install.h"
#include "tests/engines/cluemd/pressing.h"
#include "tests/engines/cluemd/rig.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using test::click;
using test::keyDown;
using test::pause;
using test::press;
using test::shows;
using test::tap;

namespace {

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    std::filesystem::create_directories(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("cluemd");
    if (!engine)
        return test::fail("cluemd isn't registered");
    rec.add("detect.empty", static_cast<int64_t>(engine->detect(dir).size()));
    test::makeCluemd(dir);
    rec.add("detect.games", static_cast<int64_t>(engine->detect(dir).size()));

    GameTarget target;
    target.gameId = "cluemd";
    target.path = dir;
    target.savePath = tmp / "saves";

    // The opening cut short, two suspects given players and a third one's
    // kind gone all the way round; not enough to start. Then a new game from
    // the menu, a look at About, and out by Quit.
    const auto play = [&](const std::string &name, std::vector<test::Step> steps) {
        test::PressingSystem sys;
        sys.steps = std::move(steps);
        const Error err = engine->create(sys, target)->run();
        rec.add(name + ".result", err ? "error: " + err.message : std::string(sys.done() ? "ok" : "ended early"));
        rec.add(name + ".screens", std::to_string(sys.changes) + " " + sys.screens.hex());
        rec.add(name + ".title", sys.title());
    };
    std::vector<test::Step> steps = {tap(key::kEscape), click(5, 5), tap(key::kReturn), tap(key::kReturn)};
    for (const int x : {0, 70, 70, 130, 130, 130, 130, 130})
        steps.push_back(click(x, 75));
    steps.insert(steps.end(),
                 {click(150, 100), tap(key::kReturn), click(200, 170), click(84, 3), click(84, 20), tap(key::kReturn),
                  click(12, 3), click(12, 20), click(150, 180), click(84, 3), click(84, 50), tap(key::kReturn)});
    play("play", std::move(steps));
    play("closed", {test::leave()});

    // A game, by the original's random numbers, whose first solution is
    // known (unit/match.cpp): a turn moved and ended, one with nothing done
    // but accusing wrongly, one accusing rightly; and by Reluva's.
    steps = {tap(key::kEscape), tap(key::kReturn), tap(key::kReturn), tap(key::kReturn)};
    for (const int x : {0, 70, 130, 150})
        steps.push_back(click(x, x == 150 ? 100 : 75));
    const std::vector<test::Step> begun = steps;
    const auto accuse = [&](int suspect, int room, int weapon) {
        steps.insert(steps.end(), {tap(key::kReturn), pause(5), click(230, 3), click(230, 20), tap(key::kReturn),
                                   click(20 + suspect * 64, 20), click(20 + room % 6 * 48, 30 + room / 6 * 96),
                                   click(20 + weapon * 64, 20)});
    };
    steps.insert(steps.end(),
                 {shows("suspect 0"), shows("goes first."), tap(key::kReturn), pause(5), click(4, 28), click(12, 28),
                  click(124, 84), pause(1), click(20, 28), click(4, 84), click(124, 84), pause(4), click(132, 84),
                  click(20, 20), click(20, 20), click(116, 106), click(124, 84)});
    accuse(0, 0, 0);
    steps.insert(steps.end(), {shows("It is not."), tap(key::kReturn), click(124, 84)});
    accuse(3, 10, 0);
    steps.insert(steps.end(), {pause(4), shows("Well done"), shows("suspect 2"), tap(key::kReturn), shows("On paper ?"),
                               tap(key::kReturn), shows("printed/Game.txt"), tap(key::kReturn),
                               shows(test::kCluemdStart), test::leave()});
    target.settings = {{"random_numbers", "original"}, {"seed", "7"}};
    play("game", std::move(steps));
    steps = begun;
    steps.insert(steps.end(),
                 {shows("goes first."), tap(key::kReturn), pause(5), click(230, 3), click(230, 36), test::leave()});
    target.settings = {{"seed", "7"}};
    play("reluva-numbers", std::move(steps));
    steps = begun;
    steps.insert(steps.end(), {tap(key::kReturn), pause(5), click(4, 28), click(160, 3), test::leave()});
    target.settings["graphics"] = "cga";
    play("cga", std::move(steps));
    target.settings.erase("graphics");

    // The picture's shape is asked for before the first screen.
    const auto shapeWith = [&](const std::string &setting) {
        GameTarget other = target;
        other.settings["picture_shape"] = setting;
        test::PressingSystem system;
        system.steps = {test::leave()};
        CHECK(!engine->create(system, other)->run());
        return system.pictureShape();
    };
    CHECK(shapeWith("") == std::pair(4, 3) && shapeWith("monitor") == std::pair(4, 3));
    CHECK(shapeWith("square") == std::pair(0, 0));

    // One saved, gone on with from the launcher, and one that isn't there.
    steps = begun;
    steps.insert(steps.end(), {tap(key::kReturn), pause(5), click(4, 28), click(84, 3), click(84, 28), click(110, 132),
                               test::leave()});
    play("saving", std::move(steps));
    for (const SavedGameInfo &save : engine->savedGames(target)) {
        rec.add("saved", save.label);
        target.resumeSave = save.id;
    }
    play("resumed", {pause(1), click(124, 84), pause(4), test::leave()});
    target.resumeSave = "GONE.CLU";
    play("resumed-gone", {});
    target.resumeSave.clear();

    // Computer players by themselves, one of each level, for a while.
    steps = {tap(key::kEscape), tap(key::kReturn), tap(key::kReturn), tap(key::kReturn)};
    for (const int x : {0, 0, 70, 70, 70, 130, 130, 130, 130, 150})
        steps.push_back(click(x, x == 150 ? 100 : 75));
    steps.push_back(shows("goes first."));
    for (int i = 0; i < 10; ++i)
        steps.insert(steps.end(), {tap(key::kReturn), pause(4)});
    steps.push_back(test::leave());
    target.settings = {{"random_numbers", "original"}, {"seed", "7"}, {"computer_levels", "three"}};
    play("computers", std::move(steps));

    // Every page of the viewer, with something chosen on each.
    if (const MetaViewer *viewer = findViewer("cluemd")) {
        test::PressingSystem sys;
        sys.steps = {keyDown(key::kRight), keyDown('c'),
                     keyDown(key::kTab),   keyDown(key::kDown),
                     press(5, 5),          keyDown(key::kTab),
                     keyDown(key::kDown),  keyDown(key::kTab),
                     keyDown(key::kTab),   keyDown(key::kPageDown),
                     keyDown(key::kTab),   keyDown(key::kRight),
                     keyDown(key::kDown),  press(90, 30),
                     press(90, 190),       keyDown('o'),
                     keyDown(key::kEscape)};
        const Error err = viewer->create(sys, target)->run();
        rec.add("viewer.result", err ? "error: " + err.message : std::string("ok"));
        rec.add("viewer.screens", std::to_string(sys.changes) + " " + sys.screens.hex());
        rec.add("viewer.title", sys.title());
    } else {
        rec.fail("viewer", "none");
    }
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/cluemd/data/engine-record.txt", "cluemd.engine",
              "tests/engines/cluemd/engine.cpp");
}

} // namespace

static const test::Suite kSuite("cluemd.engine", {{"play through", engineTest}});
