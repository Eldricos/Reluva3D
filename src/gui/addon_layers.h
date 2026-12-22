// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_manager.h"
#include "common/detection.h"
#include "common/types.h"
#include "engines/engine.h"

#include <string>
#include <vector>

namespace reluva {

/**
 * What Apply Patch... and Add Expansion... offer for a game whose mods the
 * content system keeps: an add-on with its layer stored (`stored`) is
 * installed, and one the engine can't keep as a layer isn't offered, as
 * writing it into the game's folder would change the release every
 * profile plays.
 */
GameAddons addonsWithLayers(GameAddons addons, const AddonLayers &layers, const std::vector<std::string> &stored);

/**
 * Keep `plan`, an add-on for `target` (MetaEngine::addToImport on an
 * empty plan), as official layers (MetaEngine::addOnLayers), stored by
 * `manager`, opened on `target`, which then plays it
 * (ContentManager::storeAddOnLayers). The game's folder isn't written.
 * @param expansion Whether it came from Add Expansion....
 */
Error keepAddOn(const MetaEngine &meta, ContentManager &manager, const GameTarget &target, const ImportPlan &plan,
                bool expansion);

} // namespace reluva
