// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's X-Wing command for starting at any mission of the campaign,
// to try one without flying all before it.

#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/xwing/formats/pilot.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

using namespace reluva::tool;
namespace xwing = reluva::xwing;

void printStanding(const xwing::PilotStanding &p) {
    std::printf("%s: score %d, %d flights, rating %d (%d points towards the next), rank %d, Kalidor Crescent %d\n",
                p.name.c_str(), p.score, p.flights, p.rating, p.ratingPoints, p.rank, p.crescent);
    for (int i = 0; i < xwing::kCampaignMissions; ++i)
        if (const auto &r = p.campaign[size_t(i)]; r.flown)
            std::printf("  mission %d: flown %d, won %d, lost %d, best score %d, best time %d s, best award %d\n", i,
                        r.flown, r.won, r.lost, r.bestScore, r.bestTime, r.bestAward);
}

int cmdPilot(int argc, char **argv) {
    if (argc != 3 && argc != 5) {
        std::fprintf(stderr, "usage: reluva-tool xwing pilot <pilot.plt> [<mission, 0 to %d> <new.plt>]\n",
                     xwing::kCampaignMissions - 1);
        return 2;
    }
    std::vector<uint8_t> pilot;
    if (!reluva::readFile(argv[2], pilot)) {
        std::fprintf(stderr, "can't read %s\n", argv[2]);
        return 1;
    }
    int mission = 0;
    reluva::Error err;
    if (argc == 5) {
        char *end = nullptr;
        const long wanted = std::strtol(argv[3], &end, 10);
        err = xwing::setCampaignMission(pilot, *argv[3] && !*end && wanted >= 0 && wanted < 1000 ? int(wanted) : -1);
    }
    if (!err)
        err = xwing::campaignMission(pilot, mission);
    xwing::PilotStanding standing;
    if (!err)
        err = xwing::pilotStanding(pilot, standing);
    if (err) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    if (argc == 5 && !reluva::writeFile(argv[4], pilot)) {
        std::fprintf(stderr, "can't write %s\n", argv[4]);
        return 1;
    }
    printStanding(standing);
    if (mission == xwing::kCampaignMissions)
        std::printf("the campaign is won\n");
    else
        std::printf("at mission %d of the campaign (MISSIONS/MISSION.LST)\n", mission);
    return 0;
}

const Commands kCommands("xwing",
                         {
                             {"pilot", "<pilot.plt> [<mission> <new.plt>]",
                              "how a pilot has done and which mission it's at, or a copy at another", cmdPilot},
                         });

} // namespace
