// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool cluemd saved: what a saved game holds, the original's or
// Reluva's (docs/engines/cluemd/formats/saves.md), and whether Reluva would
// write the same.

#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/cluemd/game/game_data.h"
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

int cmdSaved(int argc, char **argv) {
    if (argc != 4) {
        std::fprintf(stderr, "usage: reluva-tool cluemd saved <game folder> <saved game>\n");
        return 2;
    }
    ProgramData program;
    if (const Error err = loadProgramData(argv[2], program)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    std::vector<uint8_t> bytes;
    SavedGame game;
    if (!readFile(argv[3], bytes)) {
        std::fprintf(stderr, "%s can't be read\n", argv[3]);
        return 1;
    }
    if (const Error err = readSavedGame(bytes, program.board, game)) {
        std::fprintf(stderr, "%s: %s\n", argv[3], err.message.c_str());
        return 1;
    }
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

const Commands kCommands("cluemd", {{"saved", "<game folder> <saved game>",
                                     "what a saved game holds, and whether Reluva would write the same", cmdSaved}});

} // namespace
