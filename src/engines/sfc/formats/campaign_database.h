// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::sfc {

/**
 * A campaign's database, `MetaAssets/db/Sfc2Spd.sds`, and its copy in each
 * save (docs/engines/sfc/games/sfc2/formats/sds.md), read only as far as
 * the player's character record: the commander's name, prestige and the
 * next story mission. The rest of the file is kept as it is.
 */
class CampaignDatabase {
public:
    /** Finds the player's record: an error if there isn't exactly one. */
    Error read(std::vector<uint8_t> data);
    /** The file with any changes made. */
    const std::vector<uint8_t> &data() const { return _data; }

    const std::string &commander() const { return _commander; }
    int32_t prestige() const;
    /** The script named, without `.scr`; empty when none is due. */
    const std::string &nextMission() const { return _nextMission; }
    /** The number the script that named it gave with it (350 or 450 seen). */
    uint32_t nextMissionValue() const;

    void setPrestige(int32_t prestige);
    /** Names the next story mission; the record grows or shrinks to fit it. */
    void setNextMission(const std::string &script, uint32_t value);

private:
    std::vector<uint8_t> _data;
    std::string _commander;
    std::string _nextMission;
    size_t _sizes = 0;    // the record's two sizes
    size_t _prestige = 0; // the word after the commander's name and one other
    size_t _mission = 0;  // the next mission's length, its letters, then its number
};

} // namespace reluva::sfc
