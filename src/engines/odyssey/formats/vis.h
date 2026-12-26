// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace reluva::odyssey {

/**
 * Which rooms of an area each sees (VIS), as
 * docs/engines/odyssey/games/kotor/formats/vis.md describes. Read by the
 * indent, not the counts, which three files of the game get wrong.
 */
struct Visibility {
    /** A room, and those it sees, as written. */
    struct Room {
        std::string name;
        std::vector<std::string> sees;
    };
    std::vector<Room> rooms;

    /** Reads the text; never fails: a seen room before any room is passed over. */
    explicit Visibility(std::string_view text = {});

    /** The rooms `room` sees, its name matched without case; nullptr if it isn't listed. */
    const std::vector<std::string> *seenFrom(std::string_view room) const;
};

} // namespace reluva::odyssey
