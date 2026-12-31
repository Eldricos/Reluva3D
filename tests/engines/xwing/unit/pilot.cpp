// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// X-Wing's unit tests: a pilot's place in the campaign, and how it
// has done.

#include "common/bytes.h"
#include "engines/xwing/formats/pilot.h"
#include "tests/support/test.h"

namespace {

using namespace reluva;
using namespace reluva::xwing;

void testCampaign() {
    std::vector<uint8_t> pilot(0x2520c, 0);
    int mission = -1;
    CHECK(!campaignMission(pilot, mission) && mission == 0);
    writeLE32(&pilot[0xacfe + 0x10], 2);           // mission 0 won twice
    writeLE32(&pilot[0xacfe + 0x18], 700);         // and what it has besides
    writeLE32(&pilot[0xacfe + 52 * 48 + 0x10], 1); // the last won out of turn
    CHECK(!campaignMission(pilot, mission) && mission == 1);
    pilot[0xacfd] = 7;
    pilot[0xacfe + 53 * 48] = 9;

    CHECK(!setCampaignMission(pilot, 9));
    CHECK(!campaignMission(pilot, mission) && mission == 9);
    CHECK(readLE32(&pilot[0xacfe + 0x10]) == 2 && readLE32(&pilot[0xacfe + 0x18]) == 700);
    CHECK(readLE32(&pilot[0xacfe + 8 * 48]) == 1 && readLE32(&pilot[0xacfe + 52 * 48 + 0x10]) == 0);
    CHECK(pilot[0xacfd] == 7 && pilot[0xacfe + 53 * 48] == 9); // nothing around them

    CHECK(!setCampaignMission(pilot, 52) && !campaignMission(pilot, mission) && mission == 52);
    writeLE32(&pilot[0xacfe + 52 * 48 + 0x10], 1);
    CHECK(!campaignMission(pilot, mission) && mission == kCampaignMissions);
    CHECK(!setCampaignMission(pilot, 0) && !campaignMission(pilot, mission) && mission == 0);

    CHECK(setCampaignMission(pilot, 53) && setCampaignMission(pilot, -1));
    pilot.pop_back();
    CHECK(campaignMission(pilot, mission) && setCampaignMission(pilot, 1));
}

void testStanding() {
    std::vector<uint8_t> pilot(0x2520c, 0);
    pilot[0] = 'A';
    pilot[1] = 'c';
    pilot[2] = 'e';
    writeLE32(&pilot[0xe], 41250);
    writeLE32(&pilot[0x8e], uint32_t(-300));
    writeLE32(&pilot[0x10e9e], 5);
    writeLE32(&pilot[0x10ea2], 6);
    writeLE32(&pilot[0x10ea6], 1);
    writeLE32(&pilot[0x10eaa], 12);
    const size_t last = 0xacfe + 52 * 48;
    writeLE32(&pilot[last], 3);
    writeLE32(&pilot[last + 0x10], 1);
    writeLE32(&pilot[last + 0x14], 2);
    writeLE32(&pilot[last + 0x18], 20000);
    writeLE32(&pilot[last + 0x1c], 610);
    writeLE32(&pilot[last + 0x24], 2);
    PilotStanding p;
    CHECK(!pilotStanding(pilot, p));
    CHECK(p.name == "Ace" && p.score == 41250 && p.flights == 12);
    CHECK(p.rating == 5 && p.ratingPoints == -300 && p.rank == 6 && p.crescent == 1);
    const PilotStanding::Record &r = p.campaign[52];
    CHECK(r.flown == 3 && r.won == 1 && r.lost == 2 && r.bestScore == 20000 && r.bestTime == 610 && r.bestAward == 2);
    CHECK(p.campaign[51].flown == 0);
    pilot.pop_back();
    CHECK(pilotStanding(pilot, p) && p.name.empty());
}

} // namespace

static const test::Suite kTests("xwing.unit.pilot",
                                {
                                    {"campaign", [](const std::filesystem::path &) { testCampaign(); }},
                                    {"standing", [](const std::filesystem::path &) { testStanding(); }},
                                });
