// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::storm3d {

/**
 * The game's announcements (`events.odf`): blocks `Name{ ... }` of what
 * each says and how often, the computer's voice by the player's race. See
 * docs/engines/storm3d/games/armada/formats/events.md.
 */
class Events {
public:
    /** One announcement. */
    struct Event {
        std::map<std::string, std::vector<std::string>> sounds; // by race ("federation"), its sounds' files
        std::vector<std::string> sound;                         // or the same for every race
        std::string text;
        double interval = 0;       // TriggerInterval: seconds before it's said again
        bool global = false;       // said for every player's units, not only the player's own
        int priority = 0;          // SoundPriority
        bool saveLocation = false; // SaveLocation: where it happened is kept, for Space to jump to
        /** Marker: a ring on the minimap where it happened, `radius` pixels shrinking one each `shrink` seconds. */
        struct Marker {
            int radius = 10;
            float shrink = 0.2f;
            float time = 0; // seconds it starts again for
            std::array<float, 3> colour{1, 1, 1};
        };
        std::optional<Marker> marker;
    };

    /** Reads the file's text; a block it can't make out is passed over. */
    Error parse(std::string_view text);
    /** An event by name; null if there's none. */
    const Event *find(const std::string &name) const;

private:
    std::map<std::string, Event> _events;
};

} // namespace reluva::storm3d
