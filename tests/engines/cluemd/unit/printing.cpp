// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What Clue: Master Detective prints, as text files: how the notes and the
// history are set out, the files' names, and the menu that asks for them
// (docs/engines/cluemd/systems/printing.md).

#include "common/stream.h"
#include "engines/cluemd/game/match.h"
#include "engines/cluemd/game/printing.h"
#include "engines/cluemd/ui/desk.h"
#include "tests/engines/cluemd/pressing.h"
#include "tests/engines/cluemd/rig.h"
#include "tests/support/test.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::cluemd;
using test::click;
using test::shows;
using test::tap;

namespace {

std::vector<std::string> lines(const std::string &text) {
    std::vector<std::string> out(1);
    for (const char c : text) {
        if (c == '\n')
            out.emplace_back();
        else
            out.back() += c;
    }
    out.pop_back(); // what follows the last line's end
    return out;
}

std::string textOf(const std::filesystem::path &path) {
    std::vector<uint8_t> bytes;
    CHECK(readFile(path, bytes));
    return {bytes.begin(), bytes.end()};
}

// Suspect 0, called Bo, suspect 2 and suspect 9, with nothing said yet.
Match someMatch(const Board &board) {
    Players players;
    for (const size_t who : {0, 2, 9})
        players[who].kind = PlayerKind::kHuman;
    players[0].name = "Bo";
    Chance chance(Chance::Kind::kOriginal, 7);
    return {board, players, chance};
}

Said said(int who, Theory theory, bool accusation = false) {
    Said out;
    out.who = uint8_t(who);
    out.theory = theory;
    out.accusation = accusation;
    return out;
}

void testNotes(const std::filesystem::path &tmp) {
    const test::Rig rig(tmp);
    std::vector<std::string> sheet = lines(printedNotes(rig.data.program.text));
    CHECK(sheet.size() == 40);
    sheet.resize(40);
    CHECK(sheet[1] == "message 29" && sheet[14] == "message 30" && sheet[25] == "message 31");
    CHECK(sheet[0] == std::string(80, '-') && sheet[2] == sheet[0] && sheet[39] == sheet[0]);
    CHECK(sheet[13] == std::string(25, '-') + std::string(54, ' ') + "|");
    // Not in the order of their numbers.
    CHECK(sheet[3] == "suspect 0     |_|_|_|_|_|" + std::string(54, ' ') + "|");
    CHECK(sheet[12].starts_with("suspect 4 ") && sheet[16].starts_with("weapon 2 ") &&
          sheet[27].starts_with("room 3 "));
}

void testGame(const std::filesystem::path &tmp) {
    const test::Rig rig(tmp);
    const GameText &text = rig.data.program.text;
    Match match = someMatch(rig.data.program.board);
    CHECK(printedGame(text, match).empty());

    match.history = {said(0, {1, 13, 23}), said(2, {12, 22, 30}, true)};
    match.history[0].answered[0] = match.history[0].answered[9] = true;
    std::vector<std::string> page = lines(printedGame(text, match));
    CHECK(page.size() == 11);
    page.resize(11);
    CHECK(page[1] == "message 33              message 34                message 35");
    CHECK(page[3] == "suspect 0               suspect 0                 suspect 0 (Bo)");
    CHECK(page[4] == "(Bo)                    room 0                    suspect 9");
    CHECK(page[5] == std::string(24, ' ') + "weapon 0");
    CHECK(page[6].empty() && page[10].empty());
    CHECK(page[7] == "suspect 2               message 36                suspect 9");
    CHECK(page[8] == std::string(50, ' ') + "room 11" && page[9] == std::string(50, ' ') + "weapon 7");
}

void testFiles(const std::filesystem::path &tmp) {
    CHECK(storePrinted(tmp, "Game", "one\n") == "printed/Game.txt");
    CHECK(storePrinted(tmp, "Game", "two\n") == "printed/Game 2.txt");
    CHECK(textOf(tmp / "printed" / "Game.txt") == "one\n" && textOf(tmp / "printed" / "Game 2.txt") == "two\n");
    // What's there already isn't written again.
    CHECK(storePrinted(tmp, "Game", "two\n") == "printed/Game 2.txt");
    CHECK(!std::filesystem::exists(tmp / "printed" / "Game 3.txt"));

    CHECK(storePrinted({}, "Game", "one\n").empty());
    CHECK(writeFile(tmp / "file", {1}) && storePrinted(tmp / "file", "Game", "one\n").empty());
}

void testMenu(const std::filesystem::path &tmp) {
    test::Rig rig(tmp / "install");
    Desk desk(rig.stage, rig.data, tmp / "saves");
    rig.stage.setPointerShown(true);
    // Chooses from the third menu, then goes through `steps`.
    const auto choose = [&](int item, const std::vector<test::Step> &steps) {
        rig.system.steps.insert(rig.system.steps.end(), {click(156, 3), click(156, (item + 1) * 8)});
        rig.system.steps.insert(rig.system.steps.end(), steps.begin(), steps.end());
        rig.system.steps.push_back(test::Step(test::press(20, 20)));
        Outcome outcome = desk.wait(); // for the press on the bar, at first
        while (outcome == Outcome::kGoOn && !rig.system.done())
            outcome = desk.wait();
        CHECK(outcome == Outcome::kGoOn);
    };
    choose(1, {shows("printed/Notes.txt"), tap(key::kReturn)});
    choose(2, {shows("Nothing has been"), tap(key::kReturn)}); // nothing's been said
    CHECK(textOf(tmp / "saves" / "printed" / "Notes.txt") == printedNotes(rig.data.program.text));

    // The last game, and the one that's on before it.
    Match last = someMatch(rig.data.program.board);
    last.history = {said(0, {1, 13, 23})};
    Match now = last;
    now.history = {said(2, {1, 13, 23})};
    desk.keepLast(last);
    choose(2, {shows("printed/Game.txt"), tap(key::kReturn)});
    desk.setState([&](SavedGame &game) { game.match = now; });
    choose(2, {shows("printed/Game 2.txt"), tap(key::kReturn)});
    CHECK(textOf(tmp / "saves" / "printed" / "Game.txt") == printedGame(rig.data.program.text, last));
    CHECK(textOf(tmp / "saves" / "printed" / "Game 2.txt") == printedGame(rig.data.program.text, now));
}

} // namespace

static const test::Suite kSuite("cluemd.unit.printing",
                                {{"notes", testNotes}, {"a game", testGame}, {"files", testFiles}, {"menu", testMenu}});
