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

/** Observed relationship to the preceding file contribution, even across a whiteout. */
enum class ContentComparison { kNotCompared, kFirst, kIdentical, kDifferent, kUnavailable };

/** One event in a resource's ordered history. */
struct ContentHistoryEntry {
    std::string id;
    ContentKind kind = ContentKind::kBase;
    bool deleted = false;
    bool winning = false;
    ContentComparison comparison = ContentComparison::kNotCompared;
    std::string readError;
};

/** A visible virtual entry. Directories are implicit and have no single supplier. */
struct ContentEntry {
    std::string name;
    bool directory = false;
    std::string source;
};

/** Observed dependency identity; order is significant to the transformation. */
struct ContentCacheDependency {
    std::string role;
    std::string identity;
};

/** A required visible input and its expected active origin. */
struct ContentCacheInput {
    std::string role;
    std::string name;
    std::string origin;
};

/** Owned input snapshot; identity is computed from these exact bytes. */
struct ContentTransformInput {
    ContentCacheDependency dependency;
    std::vector<uint8_t> bytes;
};

/** Exact transformation configuration. Options are canonical caller-supplied bytes. */
struct ContentCacheDescriptor {
    std::string target;
    std::string release;
    std::string adapterVersion;
    std::string transformation;
    std::string transformationVersion;
    std::string outputRole;
    std::string options;
    std::vector<ContentCacheDependency> dependencies;
};

/** Derive a versioned SHA-256 key from observed evidence, not an access grant.
 * Invalid descriptors preserve out. Dependency authorization is separate.
 */
Error contentCacheKey(const ContentCacheDescriptor &descriptor, std::string &out);

/** Ordered resource layers, independent of a game's runtime or writable data. */
class ContentStack {
public:
    /** Adds a higher-priority layer; rejects duplicate IDs and ambiguous visible paths. */
    Error add(ContentLayer layer);
    /** An owned copy of the supplying layer ID, empty when absent or hidden. */
    std::string source(std::string_view name) const;
    /** Reads from the winning layer, without falling back after a read error. */
    Error read(std::string_view name, std::vector<uint8_t> &out) const;
    /** Read a bounded range from the winner only, with no fallback on refusal. */
    Error readRange(std::string_view name, uint64_t offset, uint64_t length, uint64_t limit,
                    std::vector<uint8_t> &out) const;
    /** Open the winning resource only. Successful stack changes revoke prior readers. */
    Error openReader(std::string_view name, ContentReadBudget budget, std::unique_ptr<ContentReader> &out) const;
    /** Visible names once each, sorted by normalized name. */
    std::vector<std::string> list() const;
    /** Find a file or implicit directory by normalized path; empty denotes the root.
     * Failure leaves out unchanged. No resource bytes are read.
     */
    Error attributes(std::string_view name, ContentEntry &out) const;
    /** Immediate children of a virtual directory, sorted by normalized name.
     * Empty denotes the root. Returned paths are normalized and relative to the root.
     */
    Error listDirectory(std::string_view name, std::vector<ContentEntry> &out) const;
    /** Names affected by two or more layers, including virtual deletions. */
    std::vector<ContentConflict> conflicts() const;
    /** Describe all contributions to one file, including applicable whiteouts.
     * Byte comparison is opt-in and uses whole-resource archive reads. It is
     * observational, not integrity verification. Failed reads are reported in
     * the history without changing the winner. Invalid paths leave out unchanged.
     */
    Error history(std::string_view name, bool compareBytes, std::vector<ContentHistoryEntry> &out) const;
    /** Cache identity of every ordered layer, resource byte and deletion.
     * Not an authenticity or security check; context includes release and adapter version.
     */
    Error fingerprint(std::string_view context, std::string &out) const;
    /** SHA-256 identity over ordered mounted inputs, including hidden lower bytes.
     * Budget applies to resource bytes across all layers; unsupported readers refuse.
     * Context identifies the intended use and adapter version. Failure preserves out.
     * The caller must serialize changes; this does not prove a stable disk snapshot.
     */
    Error integrityFingerprint(std::string_view context, ContentReadBudget budget, std::string &out) const;

    /** Identify one indexed member, including a hidden lower-layer member.
     * Empty layerId selects the visible winner. Context must identify the purpose.
     * Failure preserves out; no fallback to another layer or unbounded read.
     */
    Error memberIntegrity(std::string_view layerId, std::string_view name, std::string_view context,
                          ContentReadBudget budget, std::string &out) const;

    /** Resolve ordered visible inputs with one cumulative byte budget.
     * Every input must name its expected winning origin. Failure preserves out.
     * Caller serializes stack and filesystem changes; evidence is not a read grant.
     */
    Error resolveCacheDependencies(const std::vector<ContentCacheInput> &inputs, ContentReadBudget budget,
                                   std::vector<ContentCacheDependency> &out) const;

    /** Capture visible inputs under one cumulative byte budget.
     * Identities use the same framing as resolveCacheDependencies.
     * Failure preserves out. Caller serializes source and stack mutations.
     */
    Error snapshotTransformInputs(const std::vector<ContentCacheInput> &inputs, ContentReadBudget budget,
                                  std::vector<ContentTransformInput> &out) const;

private:
    friend class ContentCopyIndex;
    Error memberIntegrityBounded(std::string_view layerId, std::string_view name, std::string_view context,
                                 ContentReadBudget &budget, std::string &out) const;
    struct IndexedLayer {
        ContentLayer content;
        std::map<std::string, std::string> names;
    };

    const IndexedLayer *find(std::string_view name) const;
    std::vector<IndexedLayer> _layers;
    std::map<std::string, size_t> _visible;
    std::shared_ptr<const int> _readerGeneration;
};

} // namespace reluva
