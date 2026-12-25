// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A whole career in the game, from an agent's first case to their
// retirement, played without a window.

#include "devtools/tool.h"
#include "engines/carmen/detection.h"
#include "engines/carmen/formats/agents.h"
#include "engines/carmen/tools/sleuth.h"

#include <cinttypes>
#include <cstdio>
#include <filesystem>
#include <string>
#include <utility>

namespace {

using namespace reluva;
using namespace reluva::carmen;
using namespace reluva::tool;

constexpr int kLeader = 0;

// How much the Chief has to say to an agent of a new rank: every other one comes with a new desk.
int wordsFor(int rank) {
    return rank % 2 ? 3 : 1;
}

// Has the agent solve a case, and hear what comes of it; then there's another, unless it was their last.
void solve(Sleuth &sleuth) {
    const Agent agent = *sleuth.agency.current(); // before the case is counted
    sleuth.solve().then([&sleuth, agent] {
        const auto &promotions = sleuth.data.program().promotions();
        const int solved = agent.cases + 1;
        sleuth.first([&] {
            if (sleuth.theCase->thief() == kLeader)
                sleuth.goOn(4);
            else if (solved == promotions.back())
                sleuth.goOn(2);
            else if (agent.rank + 1 < kRanks && solved >= promotions[agent.rank])
                sleuth.answer({[](const std::string &word) { return word; }}).goOn(wordsFor(agent.rank + 1));
            else
                sleuth.goOn(1);
            if (solved != promotions.back())
                sleuth.small(Sleuth::kYes);
        });
        // This step's own press is the first of those.
        const Sleuth::Step step = std::move(sleuth.steps.front());
        sleuth.steps.pop_front();
        step();
    });
}

int cmdCareer(int argc, char **argv) {
    if (argc != 5)
        return 2;
    GameData data;
    if (Error err = data.open(releases(), argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    const std::filesystem::path saves = argv[3];
    std::error_code ec;
    if (std::filesystem::exists(saves / kRosterFile, ec)) {
        std::fprintf(stderr, "%s has agents already\n", saves.string().c_str());
        return 1;
    }
    try {
        Sleuth sleuth(data, saves, {"Ada", 0, 0, 0}, uint32_t(parseNumber(argv[4])));
        int rank = -1;
        for (int cases = 0; sleuth.agency.current(); ++cases) {
            const Agent agent = *sleuth.agency.current();
            if (agent.cases != cases)
                throw Ending{Error::fail("Case " + std::to_string(cases) + " wasn't counted")};
            if (agent.rank != rank) {
                rank = agent.rank;
                std::printf("%2d cases: rank %d, %s\n", cases, rank, data.rankName(rank).c_str());
            }
            solve(sleuth);
            if (!sleuth.work())
                throw Ending{Error::fail("The game was left in case " + std::to_string(cases + 1))};
        }
        std::printf("retired; agents %zu, in the Hall of Fame %zu\n", sleuth.agency.agents().size(),
                    sleuth.agency.fame().size());
        std::printf("%d screens, %.1f seconds, checksum %016" PRIx64 "\n", sleuth.player.frames(),
                    double(sleuth.player.getMillis()) / 1000, sleuth.player.checksum());
    } catch (const Ending &ending) {
        std::fprintf(stderr, "%s\n", ending.why.message.c_str());
        return 1;
    }
    return 0;
}

const Commands kCommands("carmen",
                         {{"career", "<game folder> <new saves folder> <seed>",
                           "an agent's whole career, from their first case to their retirement, each case solved by "
                           "one who knows where the thief is; when each rank came",
                           cmdCareer}});

} // namespace
