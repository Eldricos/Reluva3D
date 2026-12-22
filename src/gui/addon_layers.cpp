// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/addon_layers.h"

#include <algorithm>

namespace reluva {

namespace {

AddonStatus withLayer(AddonStatus status, const std::string &layer, const std::vector<std::string> &stored) {
    if (status == AddonStatus::kUnsupported || status == AddonStatus::kInstalled)
        return status;
    if (layer.empty())
        return AddonStatus::kUnsupported;
    return std::find(stored.begin(), stored.end(), layer) != stored.end() ? AddonStatus::kInstalled : status;
}

} // namespace

GameAddons addonsWithLayers(GameAddons addons, const AddonLayers &layers, const std::vector<std::string> &stored) {
    addons.patch = withLayer(addons.patch, layers.patch, stored);
    addons.expansion = withLayer(addons.expansion, layers.expansion, stored);
    return addons;
}

Error keepAddOn(const MetaEngine &meta, ContentManager &manager, const GameTarget &target, const ImportPlan &plan,
                bool expansion) {
    std::vector<OfficialLayerPlan> layers;
    if (Error e = meta.addOnLayers(target, plan, expansion, layers))
        return e;
    return manager.storeAddOnLayers(meta.contentGame(target), layers);
}

} // namespace reluva
