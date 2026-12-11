// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/content_session.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace reluva {

/** One layer a session adds to the game's files, lowest priority first. */
struct ContentSearchLayer {
    std::string id; ///< "official:<id>" or "mod:<local ID>", as in ContentStack
    ContentKind kind = ContentKind::kCommunityOverlay;
    std::filesystem::path folder;
    /** The mod's metadata; null for official content. */
    const ModInfo *mod = nullptr;
};

/** The layers `session` adds, official content first, each in increasing priority. */
std::vector<ContentSearchLayer> contentSearchLayers(const ContentSession &session);

/** An archive an engine opened from one layer, and its rank within it (0 lowest). */
struct ContentLayerArchive {
    std::unique_ptr<Archive> archive;
    int rank = 0;
};

/**
 * How an engine opens one layer's folder: loose files, its own packages,
 * or both. Adding nothing leaves the layer out of the search set, for a
 * layer the engine applies some other way.
 */
using ContentLayerOpener = std::function<Error(const ContentSearchLayer &, std::vector<ContentLayerArchive> &)>;

/**
 * The default opener: the folder's loose files, without its Reluva
 * manifest, through ModDirectoryArchive. Refuses native mods and
 * enhancements, which need their engine's own opener.
 */
Error openLooseContentLayer(const ContentSearchLayer &layer, std::vector<ContentLayerArchive> &out);

/**
 * `archive` without the names `hidden` picks (given each normalized), for
 * a mod's code an engine won't run without a review. Hidden names are
 * neither listed nor read.
 */
std::unique_ptr<Archive> hideContentNames(std::unique_ptr<Archive> archive,
                                          std::function<bool(std::string_view name)> hidden);

/**
 * Add `session`'s layers to `set` above what is already there. Layer i
 * takes priorities firstPriority + i * layerSpan up to the next layer's,
 * so an archive's rank must be below layerSpan. Official content with
 * deletions is refused: a search set can't hide a file. Nothing is added
 * on failure.
 */
Error mountContentSession(const ContentSession &session, SearchSet &set, int firstPriority, int layerSpan,
                          const ContentLayerOpener &open = openLooseContentLayer);

} // namespace reluva
