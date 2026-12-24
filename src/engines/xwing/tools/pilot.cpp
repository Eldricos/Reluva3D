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
    if (err) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    if (argc == 5 && !reluva::writeFile(argv[4], pilot)) {
        std::fprintf(stderr, "can't write %s\n", argv[4]);
        return 1;
    }
    if (mission == xwing::kCampaignMissions)
        std::printf("the campaign is won\n");
    else
        std::printf("at mission %d of the campaign (MISSIONS/MISSION.LST)\n", mission);
    return 0;
}

const Commands kCommands("xwing", {
                                      {"pilot", "<pilot.plt> [<mission> <new.plt>]",
                                       "which mission a pilot stands at, or a copy standing at another", cmdPilot},
                                  });

} // namespace
