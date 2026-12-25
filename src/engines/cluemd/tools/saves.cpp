// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool cluemd saved: what a saved game holds, the original's or
// Reluva's (docs/engines/cluemd/formats/saves.md), and whether Reluva would
// write the same. And reluva-tool cluemd printed, for
// tools/cluemd-re/emu/prints.py to compare with the original.

#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/cluemd/game/game_data.h"
#include "engines/cluemd/game/printing.h"
#include "engines/cluemd/game/saved_game.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;
using namespace reluva::cluemd;

void printMatch(const Match &match, const Computers::Knowledge &known) {
    const Theory &solution = match.solution();
    std::printf("solution: %d %d %d\n", solution.room, solution.suspect, solution.weapon);
    for (size_t who = 0; who < match.seats.size(); ++who) {
        const Seat &seat = match.seats[who];
        std::printf("%zu: at %d%s%s%s, cards", who, seat.place, seat.out ? ", out" : "", seat.called ? ", called" : "",
                    seat.autoReply ? "" : ", replies by hand");
        for (const uint8_t card : seat.cards)
            std::printf(" %d", card);
        if (seat.kind == PlayerKind::kHuman) {
            std::printf(", notes \"%s\"", std::string(seat.notes.begin(), seat.notes.end()).c_str());
        } else if (isComputer(seat.kind)) {
            std::printf(", knows ");
            for (int card = 1; card < kCards; ++card) {
                int holder = 0;
                while (holder < Deductions::kHolders && known[who].of(holder, uint8_t(card)) != Deductions::Known::kHas)
                    ++holder;
                std::printf("%s", holder == Deductions::kHolders    ? "."
                                  : holder == Deductions::kSolution ? "S"
                                                                    : std::to_string(holder).c_str());
            }
        }
        std::printf("\n");
    }
    const Walk &walk = match.walk;
    std::printf("turn of %d: dice %d %d, steps left %d, walked %zu of", match.current, walk.dice().first,
                walk.dice().second, walk.steps(), walk.walked());
    for (const uint8_t place : walk.places())
        std::printf(" %d", place);
    std::printf("\n");
    for (const Said &said : match.history) {
        std::printf("said by %d: %s%d %d %d", said.who, said.accusation ? "accuses " : "", said.theory.room,
                    said.theory.suspect, said.theory.weapon);
        for (size_t who = 0; who < said.answered.size(); ++who)
            if (said.answered[who])
                std::printf(", %zu answers", who);
        std::printf("\n");
    }
}

// Reads the game's program and a saved game; false, having said why, if it can't.
bool load(const char *folder, const char *file, ProgramData &program, std::vector<uint8_t> &bytes, SavedGame &game) {
    Error err = loadProgramData(folder, Display::kEga, program);
    if (!err)
        err = readFile(file, bytes) ? readSavedGame(bytes, program.board, game) : Error::fail("can't be read");
    if (err)
        std::fprintf(stderr, "%s: %s\n", file, err.message.c_str());
    return !err;
}

int cmdSaved(int argc, char **argv) {
    if (argc != 4) {
        std::fprintf(stderr, "usage: reluva-tool cluemd saved <game folder> <saved game>\n");
        return 2;
    }
    ProgramData program;
    std::vector<uint8_t> bytes;
    SavedGame game;
    if (!load(argv[2], argv[3], program, bytes, game))
        return 1;
    std::printf("comments %s, fast %s\n", game.comments ? "on" : "off", game.fast ? "on" : "off");
    for (size_t i = 0; i < game.players.size(); ++i)
        if (game.players[i].kind != PlayerKind::kNeutral)
            std::printf("%zu: %s \"%s\"\n", i, program.text.players[size_t(game.players[i].kind)].c_str(),
                        game.players[i].name.c_str());
    if (game.match) {
        constexpr const char *kParts[] = {"all", "moving", "suggesting", "done"};
        std::printf("left of the turn: %s\n", kParts[size_t(game.part)]);
        printMatch(*game.match, game.known);
    } else {
        std::printf("choosing the players\n");
    }

    const std::vector<uint8_t> again = writeSavedGame(game);
    std::vector<size_t> different;
    for (size_t i = 0; i < again.size(); ++i)
        if (again[i] != bytes[i])
            different.push_back(i);
    std::printf("written again: %zu bytes differ", different.size());
    for (size_t i = 0; i < std::min<size_t>(different.size(), 12); ++i)
        std::printf("%s 0x%zx", i ? "," : ", at", different[i]);
    std::printf("\n");
    return 0;
}

int cmdPrinted(int argc, char **argv) {
    const std::string what = argc == 5 ? argv[3] : "";
    if (what != "notes" && what != "game") {
        std::fprintf(stderr, "usage: reluva-tool cluemd printed <game folder> notes|game <saved game>\n");
        return 2;
    }
    ProgramData program;
    std::vector<uint8_t> bytes;
    SavedGame game;
    if (!load(argv[2], argv[4], program, bytes, game))
        return 1;
    if (what == "notes")
        std::fputs(printedNotes(program.text).c_str(), stdout);
    else if (game.match)
        std::fputs(printedGame(program.text, *game.match).c_str(), stdout);
    return 0;
}

const Commands kCommands("cluemd", {{"saved", "<game folder> <saved game>",
                                     "what a saved game holds, and whether Reluva would write the same", cmdSaved},
                                    {"printed", "<game folder> notes|game <saved game>",
                                     "what Print Note or Print Game writes, in a saved game", cmdPrinted}});

} // namespace
