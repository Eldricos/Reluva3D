// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"

#include <memory>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace reluva {

/** The role of a layer in a game's content configuration. */
enum class ContentKind {
    kBase,
    kOfficialPatch,
    kOfficialExpansion,
    kOfficialBonus,
    kCommunityOverlay,
    kNativeMod,
    kCompatibilityPatch,
    kEnhancement
};

/** A read-only archive and the names it hides in lower layers. */
struct ContentLayer {
    std::string id;
    ContentKind kind = ContentKind::kCommunityOverlay;
    std::unique_ptr<Archive> archive;
    std::unordered_set<std::string> deletions;
};

/** Ordered resource layers, independent of a game's runtime or writable data. */
class ContentStack {
public:
    /** Adds a higher-priority layer; rejects duplicate IDs and invalid names. */
    Error add(ContentLayer layer);
    /** The ID of the layer supplying a name, empty when absent or hidden. */
    std::string_view source(std::string_view name) const;
    /** Reads from the winning layer, without falling back after a read error. */
    Error read(std::string_view name, std::vector<uint8_t> &out) const;
    /** Visible names once each, sorted by normalized name. */
    std::vector<std::string> list() const;

private:
    const ContentLayer *find(std::string_view name) const;
    std::vector<ContentLayer> _layers;
};

} // namespace reluva
