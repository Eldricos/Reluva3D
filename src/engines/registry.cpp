// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/registry.h"

#include "common/archive.h"

namespace reluva {

// Each engine exposes one accessor. The list of those built is generated
// from engines.cfg (cmake/ReluvaEngines.cmake), the testbed's first.
#define RELUVA_ENGINE(accessor) const MetaEngine &accessor();
#include "engines/engine_list.inc"
#undef RELUVA_ENGINE

Error MetaEngine::translationProgress(const GameTarget &target, const std::filesystem::path &pack,
                                      TranslationProgress &out) const {
    std::unique_ptr<Archive> files;
    std::shared_ptr<const TranslationAdapter> adapter;
    if (Error e = translationFiles(target, {}, files, adapter))
        return e;
    return reluva::translationProgress(adapter, std::move(files), pack, out);
}

const std::vector<const MetaEngine *> &allEngines() {
    static const std::vector<const MetaEngine *> kEngines = {
#define RELUVA_ENGINE(accessor) &accessor(),
#include "engines/engine_list.inc"
#undef RELUVA_ENGINE
    };
    return kEngines;
}

const MetaEngine *findEngine(std::string_view id) {
    for (const MetaEngine *e : allEngines())
        if (id == e->id())
            return e;
    return nullptr;
}

std::vector<DetectedGame> detectGames(const std::filesystem::path &dir) {
    std::vector<DetectedGame> all;
    for (const MetaEngine *e : allEngines()) {
        auto found = e->detect(dir);
        all.insert(all.end(), found.begin(), found.end());
    }
    return all;
}

std::vector<ImportPlan> planImports(const std::filesystem::path &source) {
    std::vector<ImportPlan> all;
    for (const MetaEngine *e : allEngines()) {
        auto found = e->planImport(source);
        all.insert(all.end(), found.begin(), found.end());
    }
    return all;
}

} // namespace reluva
