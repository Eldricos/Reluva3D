// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"

#include <map>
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

/** A read-only archive and the names it hides in lower layers.
 * A trailing slash marks a subtree whiteout; same-layer files may restore descendants. */
struct ContentLayer {
    std::string id;
    ContentKind kind = ContentKind::kCommunityOverlay;
    std::unique_ptr<Archive> archive;
    std::unordered_set<std::string> deletions;
};

/** One layer's contribution to an overlapping resource. */
struct ContentContribution {
    std::string id;
    bool deleted = false;
};

/** Contributions in increasing priority; the last one wins or hides the file. */
struct ContentConflict {
    std::string name;
    std::vector<ContentContribution> layers;
};

/** Ordered resource layers, independent of a game's runtime or writable data. */
class ContentStack {
public:
    /** Adds a higher-priority layer; rejects duplicate IDs and ambiguous visible paths. */
    Error add(ContentLayer layer);
    /** An owned copy of the supplying layer ID, empty when absent or hidden. */
    std::string source(std::string_view name) const;
    /** Reads from the winning layer, without falling back after a read error. */
    Error read(std::string_view name, std::vector<uint8_t> &out) const;
    /** Visible names once each, sorted by normalized name. */
    std::vector<std::string> list() const;
    /** Names affected by two or more layers, including virtual deletions. */
    std::vector<ContentConflict> conflicts() const;
    /** Cache identity of every ordered layer, resource byte and deletion.
     * Not an authenticity or security check; context includes release and adapter version.
     */
    Error fingerprint(std::string_view context, std::string &out) const;

private:
    struct IndexedLayer {
        ContentLayer content;
        std::map<std::string, std::string> names;
    };

    const IndexedLayer *find(std::string_view name) const;
    std::vector<IndexedLayer> _layers;
};

} // namespace reluva
