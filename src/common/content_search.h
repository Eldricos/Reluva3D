// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/content_session.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/** One layer a session adds to the game's files, lowest priority first. */
struct ContentSearchLayer {
    std::string id; ///< "official:<id>" or "mod:<local ID>", as in ContentStack
    ContentKind kind = ContentKind::kCommunityOverlay;
    std::filesystem::path folder;
    /** The mod's metadata; null for official content. */
    const ModInfo *mod = nullptr;
    /**
     * Normalized names this layer leaves out because a per-resource choice
     * picked a layer below it (applyResourceChoices); empty until then.
     */
    std::set<std::string> hidden;
};

/** The layers `session` adds, official content first, each in increasing priority. */
std::vector<ContentSearchLayer> contentSearchLayers(const ContentSession &session);

/**
 * Whether a layer has a file by its normalized name; null `layer` asks
 * about the game's own release, its install and official layers.
 */
using ContentLayerSupplies = std::function<bool(const ContentSearchLayer *layer, std::string_view name)>;

/**
 * Apply `session`'s per-resource choices to its `layers` (as
 * contentSearchLayers gives them): for each choice whose chosen mod or
 * release has the file, every layer above the chosen one gets the name in
 * its `hidden`. A choice of a mod the session doesn't mount (a native mod
 * not selected) does nothing, as the mod supplies nothing.
 * @return The choices left as they were because the chosen one hasn't got
 *         the file, in plain words; the usual order decides those.
 */
std::vector<std::string> applyResourceChoices(const ContentSession &session, std::vector<ContentSearchLayer> &layers,
                                              const ContentLayerSupplies &supplies);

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
 * `archive` without the names `hidden` picks (given each normalized): a
 * mod's code an engine won't run without a review, or an add-on a profile
 * leaves out. Hidden names are neither listed nor read.
 */
std::unique_ptr<Archive> hideContentNames(std::unique_ptr<Archive> archive,
                                          std::function<bool(std::string_view name)> hidden);

/**
 * Add `session`'s layers to `set` above what is already there. Layer i
 * takes priorities firstPriority + i * layerSpan up to the next layer's,
 * so an archive's rank must be below layerSpan. An official layer's
 * deletions and renames become a view over everything below it, archives
 * the engine adds there later included; renames all happen at once, so
 * two names can swap. The profile's per-resource choices are applied
 * (applyResourceChoices) to the archives the layers open, the release's
 * being what `set` then has. Nothing is added on failure.
 * @param unmet Where the choices not applied are told, if given.
 */
Error mountContentSession(const ContentSession &session, SearchSet &set, int firstPriority, int layerSpan,
                          const ContentLayerOpener &open = openLooseContentLayer,
                          std::vector<std::string> *unmet = nullptr);

/** The layers `official` adds, named and ordered as contentSearchLayers names them. */
std::vector<ContentSearchLayer> officialSearchLayers(const std::vector<OfficialContent> &official);

/**
 * mountContentSession for official layers alone, as a game is played
 * without a mod profile (ContentManager::vanillaLaunch).
 */
Error mountOfficialContent(const std::vector<OfficialContent> &official, SearchSet &set, int firstPriority,
                           int layerSpan, const ContentLayerOpener &open = openLooseContentLayer);

/** Where the file an executable role runs comes from. */
struct ContentExecutable {
    /** The layer that has it ("official:<id>"), or empty for the game's own install. */
    std::string layer;
    /** Its name in that layer or install, from which `role`'s name was renamed. */
    std::string name;
    /** The file in the layer's folder; empty for the install. */
    std::filesystem::path path;
};

/**
 * The file `role` runs: as the last official layer naming the role has
 * it, followed down through the renames below to the layer that has it.
 * All empty when no layer names the role, so the engine's own choice
 * stands. Fails when a layer below deletes or renames it away.
 */
Error contentExecutable(const ContentSession &session, std::string_view role, ContentExecutable &out);
/** The same for official layers played without a profile. */
Error contentExecutable(const std::vector<OfficialContent> &layers, std::string_view role, ContentExecutable &out);

} // namespace reluva
