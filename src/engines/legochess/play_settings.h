// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace reluva::legochess {

/** The program's plug-ins that draw it (docs/engines/legochess/systems/running.md). */
enum class Renderer { kDirectX, kGlide, kSoftware };

/**
 * How the game is played, from the launcher's settings for it (the
 * engine's options, MetaEngine::engineOptions).
 */
struct PlaySettings {
    Renderer renderer = Renderer::kDirectX;
    int width = 640;
    int height = 480;
};

/**
 * The game's PlaySettings from its settings (GameTarget::settings); one
 * that isn't a choice is left at its default. The screen is no larger than
 * the renderer offers.
 */
PlaySettings playSettings(const std::map<std::string, std::string> &settings);

/**
 * `settings` as the program's own configuration keeps them in the
 * registry: the values' names, and what each holds.
 */
std::vector<std::pair<std::string, std::vector<uint8_t>>> videoValues(const PlaySettings &settings);

} // namespace reluva::legochess
