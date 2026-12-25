// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/config.h"

#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace reluva::zero {

/** What a body does that sounds by what it does it on. */
enum class FoleyMove : uint8_t {
    kLeftWalk,
    kRightWalk,
    kLeftRun,
    kRightRun,
    kLeftStop,
    kRightStop,
    kJump,
    kLand,
    kRoll,
    kProne,
    kSquat,
    kStand,
    kBodyFall,
};
constexpr size_t kFoleyMoves = size_t(FoleyMove::kBodyFall) + 1;

/**
 * The sounds of bodies on each kind of ground: "ffx_" chunks, which the
 * maps' sounds come with (docs/engines/zero/games/swbf/formats/sounds.md).
 */
class Foley {
public:
    /** Learns those of a chunk's settings, beside what it knows. */
    void learn(const ConfigItem &settings);
    /**
     * The sound's hashed name; 0 where it makes none.
     * @param ground The ground's group: "metal_foley". The map's own is kTerrain.
     * @param body The soldier's class of them (SoldierClass::foley).
     */
    uint32_t sound(const std::string &ground, const std::string &body, FoleyMove move) const;
    /** How many kinds of body on a kind of ground it knows. */
    size_t size() const { return _bodies.size(); }

    /** All the sounds they name. */
    std::set<uint32_t> sounds() const;

    static constexpr const char *kTerrain = "terrain_foley";

private:
    struct Body {
        uint32_t type = 0; // the soldiers' class of it, hashed
        std::array<uint32_t, kFoleyMoves> sounds{};
    };
    std::map<uint32_t, Body> _bodies;                  // by name
    std::map<uint32_t, std::vector<uint32_t>> _groups; // the bodies' names, by the ground's
};

} // namespace reluva::zero
