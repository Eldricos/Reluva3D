// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/xwing/formats/pilot.h"

#include "common/bytes.h"

#include <algorithm>

namespace reluva::xwing {

namespace {

// What the program writes of its memory from 0xacdbe0 on (0x522247).
constexpr size_t kSize = 0x2520c;
// A record for each mission of the campaign, at 0xad88de in memory.
constexpr size_t kRecords = 0xacfe;
constexpr size_t kRecordSize = 48;
constexpr size_t kFlown = 0;  // how many times
constexpr size_t kWon = 0x10; // how many times; the next mission's lock (0x547003)

Error check(const std::vector<uint8_t> &pilot) {
    return pilot.size() == kSize ? Error::success() : Error::fail("not a pilot of X-Wing Alliance's");
}

// Counted down where the pilot does badly.
int number(const std::vector<uint8_t> &pilot, size_t at) {
    return int(int32_t(readLE32(&pilot[at])));
}

size_t record(int mission) {
    return kRecords + size_t(mission) * kRecordSize;
}

} // namespace

Error campaignMission(const std::vector<uint8_t> &pilot, int &out) {
    if (Error err = check(pilot))
        return err;
    out = 0;
    while (out < kCampaignMissions && readLE32(&pilot[record(out) + kWon]) != 0)
        ++out;
    return Error::success();
}

Error setCampaignMission(std::vector<uint8_t> &pilot, int mission) {
    if (Error err = check(pilot))
        return err;
    if (mission < 0 || mission >= kCampaignMissions)
        return Error::fail("the campaign's missions are 0 to 52");
    for (int i = 0; i < kCampaignMissions; ++i) {
        uint8_t *at = &pilot[record(i)];
        if (i >= mission) {
            std::fill_n(at, kRecordSize, uint8_t(0));
        } else if (readLE32(at + kWon) == 0) {
            writeLE32(at + kFlown, std::max(readLE32(at + kFlown), uint32_t(1)));
            writeLE32(at + kWon, 1);
        }
    }
    return Error::success();
}

// By the function that adds a flight to them (0x42c310).
Error pilotStanding(const std::vector<uint8_t> &pilot, PilotStanding &out) {
    out = PilotStanding();
    if (Error err = check(pilot))
        return err;
    constexpr size_t kNameSize = 14;
    out.name = std::string(pilot.begin(), std::find(pilot.begin(), pilot.begin() + kNameSize, uint8_t(0)));
    out.score = number(pilot, 0xe);
    out.ratingPoints = number(pilot, 0x8e);
    out.rating = number(pilot, 0x10e9e);
    out.rank = number(pilot, 0x10ea2);
    out.crescent = number(pilot, 0x10ea6);
    out.flights = number(pilot, 0x10eaa);
    for (int i = 0; i < kCampaignMissions; ++i) {
        const size_t at = record(i);
        out.campaign[size_t(i)] = {number(pilot, at + kFlown), number(pilot, at + kWon), number(pilot, at + 0x14),
                                   number(pilot, at + 0x18),   number(pilot, at + 0x1c), number(pilot, at + 0x24)};
    }
    return Error::success();
}

} // namespace reluva::xwing
