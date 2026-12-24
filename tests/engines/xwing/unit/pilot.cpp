// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// X-Wing's unit tests: a pilot's place in the campaign.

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

} // namespace

static const test::Suite kTests("xwing.unit.pilot",
                                {
                                    {"campaign", [](const std::filesystem::path &) { testCampaign(); }},
                                });
