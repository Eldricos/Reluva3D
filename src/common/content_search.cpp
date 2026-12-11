// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_search.h"

#include "common/mod_directory_archive.h"

#include <limits>

namespace reluva {

std::vector<ContentSearchLayer> contentSearchLayers(const ContentSession &session) {
    std::vector<ContentSearchLayer> layers;
    for (const auto &item : session.plan().officialContent())
        layers.push_back({"official:" + item.id, item.kind, item.folder, nullptr});
    // The folder observed when the session started, not the one in the
    // mod's metadata.
    for (const auto &mod : session.plan().mountedMods())
        layers.push_back({"mod:" + mod.id, mod.kind, session.folder(mod.id), &mod});
    return layers;
}

Error openLooseContentLayer(const ContentSearchLayer &layer, std::vector<ContentLayerArchive> &out) {
    if (layer.kind == ContentKind::kNativeMod || layer.kind == ContentKind::kEnhancement)
        return Error::fail("This engine can't open " + layer.id + " as loose files");
    auto archive = std::make_unique<ModDirectoryArchive>();
    if (Error e = archive->open(layer.folder))
        return e;
    out.push_back({std::move(archive), 0});
    return Error::success();
}

Error mountContentSession(const ContentSession &session, SearchSet &set, int firstPriority, int layerSpan,
                          const ContentLayerOpener &open) {
    if (!session.plan().valid())
        return Error::fail("Content plan has not been resolved");
    if (layerSpan < 1)
        return Error::fail("Invalid content layer span");
    const auto layers = contentSearchLayers(session);
    const auto top = static_cast<int64_t>(firstPriority) + static_cast<int64_t>(layers.size()) * layerSpan;
    if (top > std::numeric_limits<int>::max())
        return Error::fail("Content layers don't fit above priority " + std::to_string(firstPriority));
    for (const auto &item : session.plan().officialContent())
        if (!item.deletions.empty())
            return Error::fail("official:" + item.id + " deletes files, which a search set can't hide");
    std::vector<std::pair<std::unique_ptr<Archive>, int>> staged;
    for (size_t i = 0; i < layers.size(); ++i) {
        std::vector<ContentLayerArchive> opened;
        if (Error e = open(layers[i], opened))
            return Error::fail(layers[i].id + ": " + e.message);
        for (auto &entry : opened) {
            if (!entry.archive || entry.rank < 0 || entry.rank >= layerSpan)
                return Error::fail(layers[i].id + ": archive rank outside its layer");
            staged.emplace_back(std::move(entry.archive), firstPriority + static_cast<int>(i) * layerSpan + entry.rank);
        }
    }
    for (auto &[archive, priority] : staged)
        set.add(std::move(archive), priority);
    return Error::success();
}

} // namespace reluva
