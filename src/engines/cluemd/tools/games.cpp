// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool cluemd game and games: games between computer players alone,
// on the game's own screens but with nobody waited for
// (docs/engines/cluemd/TESTING.md).

#include "common/headless_system.h"
#include "common/zip.h"
#include "devtools/tool.h"
#include "engines/cluemd/game/chance.h"
#include "engines/cluemd/game/computers.h"
#include "engines/cluemd/game/game_data.h"
#include "engines/cluemd/game/match.h"
#include "engines/cluemd/ui/desk.h"
#include "engines/cluemd/ui/match_screen.h"
#include "engines/cluemd/ui/stage.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::cluemd;
using namespace reluva::tool;

/** A System on which nothing takes any time, until it's told to stop. */
class HastySystem : public HeadlessSystem {
public:
    bool stop = false;
    void delayMillis(uint32_t) override { HeadlessSystem::delayMillis(60'000); }
    bool pollEvent(Event &event) override {
        event.type = EventType::kQuit;
        return stop;
    }
};

constexpr const char *kOptionsHelp =
    "  players: 0 to 3 for each suspect: nobody, or a computer player's level\n"
    "  options: fast (Fast Game), quiet (without Comments), levels (used, unlike in the original),\n"
    "           original (its random numbers)\n";

struct Rules {
    Players players;
    Levels levels = Levels::kOne;
    Chance::Kind numbers = Chance::Kind::kReluva;
    bool fast = false;
    bool comments = true;
};

// Reads who plays each suspect, as "1230000000"; false if that's no game for computers.
bool readPlayers(const std::string &kinds, Players &out) {
    if (kinds.size() != out.size())
        return false;
    for (size_t i = 0; i < kinds.size(); ++i) {
        if (kinds[i] < '0' || kinds[i] > '3')
            return false;
        if (kinds[i] != '0')
            out[i].kind = PlayerKind(int(PlayerKind::kComputer1) + kinds[i] - '1');
    }
    return std::ranges::count(kinds, '0') <= kSuspects - kFewestPlayers;
}

bool readOptions(int argc, char **argv, int first, Rules &out) {
    for (int i = first; i < argc; ++i) {
        const std::string_view word = argv[i];
        if (word == "fast")
            out.fast = true;
        else if (word == "quiet")
            out.comments = false;
        else if (word == "levels")
            out.levels = Levels::kThree;
        else if (word == "original")
            out.numbers = Chance::Kind::kOriginal;
        else
            return false;
    }
    return true;
}

// Plays one game; whether it ended before `alerts` of them were shown.
// `hear` is told of each.
template<typename Hear>
bool playOne(const GameData &data, const Rules &rules, Chance &chance, Match &match, int alerts, Hear hear) {
    HastySystem system;
    Stage stage(system, data, {});
    Desk desk(stage, data);
    desk.menus().setTicked(cluemd::Command::kFastGame, rules.fast);
    desk.menus().setTicked(cluemd::Command::kComments, rules.comments);
    MatchScreen screen(desk, match, chance, rules.levels);
    stage.answerAlerts = [&](std::string_view written) {
        if (written == message(data.program.text, Message::kPrintGame)) // it's over
            return 2;
        if (alerts > 0)
            hear(written, screen.computers());
        system.stop = --alerts <= 0;
        return 1;
    };
    return screen.run() == Outcome::kGoOn;
}

// What an alert says, and what the game is like then, as
// tools/cluemd-re/emu/computers.py has it of the original.
void print(std::string_view written, const Match &match, const Computers &computers) {
    std::vector<uint8_t> known;
    std::string places;
    for (int who = 0; who < kSuspects; ++who) {
        const Seat &seat = match.seats[size_t(who)];
        places += (places.empty() ? "" : " ") + std::to_string(seat.place);
        if (seat.kind == PlayerKind::kNeutral)
            continue;
        for (int holder = 0; holder < Deductions::kHolders; ++holder)
            for (int card = kFirstRoomCard; card < kCards; ++card)
                known.push_back(uint8_t(computers.knowledge()[size_t(who)].of(holder, uint8_t(card))));
    }
    const Dice dice = match.walk.dice();
    std::printf("%.*s | %d, %d %d, %s, %08x\n", int(written.size()), written.data(), match.current, dice.first,
                dice.second, places.c_str(), unsigned(crc32(known.data(), known.size())));
}

bool load(const char *folder, GameData &out) {
    if (const Error err = loadGame(folder, Display::kEga, out)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return false;
    }
    return true;
}

int cmdGame(int argc, char **argv) {
    Rules rules;
    if (argc < 5 || !readPlayers(argv[4], rules.players) || !readOptions(argc, argv, 5, rules)) {
        std::fprintf(stderr, "usage: reluva-tool cluemd game <game folder> <seed> <players> [option...]\n%s",
                     kOptionsHelp);
        return 2;
    }
    GameData data;
    if (!load(argv[2], data))
        return 1;
    constexpr int kMostAlerts = 2000; // some games never end
    Chance chance(rules.numbers, uint32_t(std::atoi(argv[3])));
    Match match(data.program.board, rules.players, chance);
    const bool ended =
        playOne(data, rules, chance, match, kMostAlerts,
                [&](std::string_view written, const Computers &computers) { print(written, match, computers); });
    std::printf("%s\n", ended ? "solved" : "not solved");
    return 0;
}

int cmdGames(int argc, char **argv) {
    Rules rules;
    const int games = argc > 3 ? std::atoi(argv[3]) : 0;
    if (argc < 5 || games < 1 || !readPlayers(argv[4], rules.players) || !readOptions(argc, argv, 5, rules)) {
        std::fprintf(stderr, "usage: reluva-tool cluemd games <game folder> <how many> <players> [option...]\n%s",
                     kOptionsHelp);
        return 2;
    }
    GameData data;
    if (!load(argv[2], data))
        return 1;
    constexpr int kMostAlerts = 20'000;
    std::array<int, kSuspects> won = {};
    std::vector<size_t> suggestions;
    for (int i = 0; i < games; ++i) {
        Chance chance(rules.numbers, uint32_t(i));
        Match match(data.program.board, rules.players, chance);
        if (!playOne(data, rules, chance, match, kMostAlerts, [](std::string_view, const Computers &) {})) {
            std::printf("game %d: not solved\n", i);
            continue;
        }
        ++won[size_t(match.current)];
        suggestions.push_back(match.history.size() - 1);
        if (!(match.history.back().theory == match.solution())) {
            std::printf("game %d: a wrong accusation\n", i);
            return 1;
        }
    }
    std::ranges::stable_sort(suggestions);
    std::printf("solved: %zu of %d\n", suggestions.size(), games);
    if (!suggestions.empty())
        std::printf("suggestions: %zu to %zu, half the games up to %zu\n", suggestions.front(), suggestions.back(),
                    suggestions[(suggestions.size() - 1) / 2]);
    for (size_t who = 0; who < won.size(); ++who)
        if (rules.players[who].kind != PlayerKind::kNeutral)
            std::printf("suspect %zu, level %d: won %d\n", who, levelOf(rules.players[who].kind) + 1, won[who]);
    return 0;
}

const Commands kCommands("cluemd", {{"game", "<game folder> <seed> <players> [option...]",
                                     "a game between computer players: all that's said", cmdGame},
                                    {"games", "<game folder> <how many> <players> [option...]",
                                     "how games between computer players end", cmdGames}});

} // namespace
