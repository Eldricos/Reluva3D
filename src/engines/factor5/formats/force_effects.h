// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::factor5 {

/** A force feedback effect as its designer left it, its settings still text. */
struct ForceDesign {
    std::string name;
    std::string type; // "Periodic", "Vector Force", "Ramp", "Spring", "Compound"
    std::map<std::string, std::string> settings;

    /** A setting that's a number; `otherwise` if it has none by that name. */
    int32_t number(const std::string &setting, int32_t otherwise = 0) const;
};

/**
 * `BUNDLE.003`: the game's force feedback effects, as
 * docs/engines/factor5/games/rogue/formats/force-effects.md describes.
 */
struct ForceProject {
    std::vector<ForceDesign> effects;

    /**
     * The effects that play as `name`: itself, or those a compound is made
     * of, in its order. Empty if there's no such effect or one of a
     * compound's is missing or a compound itself.
     */
    std::vector<const ForceDesign *> parts(std::string_view name) const;
};

/** Reads `BUNDLE.003`. */
Error parseForceProject(std::span<const uint8_t> data, ForceProject &out);

} // namespace reluva::factor5
