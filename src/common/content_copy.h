// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_stack.h"
#include "common/content_write.h"

namespace reluva {

/** Local session binding; empty profile denotes vanilla. */
struct ContentCopyScope {
    std::string targetId;
    std::string profileId;
    std::string sessionId;
    bool operator==(const ContentCopyScope &) const = default;
};

/** Provenance of one prospective redirected copy.
 * Storage identity is not a resource name or a host path.
 */
struct ContentCopyRecord {
    std::string name;
    std::string origin;
    std::string storageId;
    bool published = false;
    std::filesystem::path storageRoot;
    std::string originName;
    bool operator==(const ContentCopyRecord &) const = default;
};

/** Logical merged entry; source is the original layer ID or empty for a new file. */
struct ContentOverlayEntry {
    ContentEntry entry;
    bool redirected = false;
};

/** Publication outcome; an unpublished object is retained for management recovery. */
enum class ContentCopyState { kRefused, kUnpublished, kPublished };

struct ContentCopyResult {
    ContentCopyState state;
    Error error;
    std::filesystem::path retainedFile;
};

/** Bounded private edit snapshot, not an operating-system file mapping.
 * Uncommitted edits never affect the merged view. The span cannot resize.
 */
class ContentWriteMapping {
public:
    /** Mutable bytes owned by this snapshot. */
    std::span<uint8_t> bytes() { return _edited; }

private:
    friend class ContentCopyIndex;
    std::weak_ptr<const int> _view;
    std::string _name;
    std::filesystem::path _root;
    uint64_t _limit = 0;
    std::vector<uint8_t> _expected;
    std::vector<uint8_t> _edited;
};

/** In-memory provenance index for one exact authorized resource view.
 * Records alone do not authorize disk reads or prove copied bytes.
 * Any successful stack change invalidates the complete index, including
 * base-derived records. Cross-session persistence requires stronger evidence.
 */
class ContentCopyIndex {
public:
    ContentCopyIndex() = default;
    ContentCopyIndex(const ContentCopyIndex &) = delete;
    ContentCopyIndex &operator=(const ContentCopyIndex &) = delete;
    /** Revoke the session and all of its handles without removing files. */
    void revoke();
    /** Start a new empty index, bound to a nonempty resolved stack. */
    Error begin(const ContentStack &stack, const ContentCopyScope &scope);
    /** Capture the current winner, without reading or copying resource bytes.
     * Refuses duplicate logical names or storage identities.
     */
    Error record(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name,
                 std::string_view storageId, ContentCopyRecord &out);
    /** Copy the winning resource through a bounded reader, using derived storage.
     * Records become published only after exclusive creation and byte verification.
     * Caller supplies complete protected roots and serializes filesystem mutations.
     * Unsupported readers refuse; no unbounded whole-resource fallback.
     */
    ContentCopyResult copy(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name,
                           const ContentStorageRoots &roots, std::string_view compatibility, bool temporaryVanilla,
                           const std::vector<ProtectedContentRoot> &sources, uint64_t limit, ContentCopyRecord &out);
    /** Exclusively create a new logical file; implicit parents are allowed.
     * No immutable file/directory may be replaced. New files are session-only
     * until the mutation checkpoint format is defined.
     */
    ContentCopyResult create(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name,
                             const ContentStorageRoots &roots, std::string_view compatibility, bool temporaryVanilla,
                             const std::vector<ProtectedContentRoot> &sources, std::span<const uint8_t> bytes,
                             uint64_t limit, ContentCopyRecord &out);
    /** Rename a visible file without changing its immutable source or storage identity.
     * Destination must be unoccupied; retired names cannot be restored as deletions.
     */
    ContentCopyResult rename(const ContentStack &stack, const ContentCopyScope &scope, std::string_view from,
                             std::string_view to, const ContentStorageRoots &roots, std::string_view compatibility,
                             bool temporaryVanilla, const std::vector<ProtectedContentRoot> &sources, uint64_t limit,
                             ContentCopyRecord &out);
    /** Hide one visible file or directory subtree without modifying physical bytes.
     * A subtree deletion uses an explicit directory flag; root deletion is refused.
     */
    Error remove(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name, bool directory);
    /** Remove exactly one whiteout; other ancestor or descendant whiteouts remain. */
    Error restore(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name, bool directory);
    /** Query a record only within its original authorized view and scope. */
    Error lookup(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name,
                 ContentCopyRecord &out) const;

    /** Resolve a logical file or directory without exposing physical storage names. */
    Error attributes(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name,
                     ContentOverlayEntry &out) const;
    /** Enumerate logical children, never scanning redirected storage. */
    Error listDirectory(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name,
                        std::vector<ContentOverlayEntry> &out) const;
    /** Read the merged winner within a byte limit; published copy errors never fall back. */
    Error read(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name,
               const ContentStorageRoots &roots, std::string_view compatibility, bool temporaryVanilla,
               const std::vector<ProtectedContentRoot> &sources, uint64_t limit, std::vector<uint8_t> &out) const;

    /** Open a bounded merged reader. Stack changes, publication and session reset revoke it. */
    Error openReader(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name,
                     const ContentStorageRoots &roots, std::string_view compatibility, bool temporaryVanilla,
                     const std::vector<ProtectedContentRoot> &sources, ContentReadBudget budget,
                     std::unique_ptr<ContentReader> &out) const;

    /** Open a private fixed-size edit snapshot within the supplied byte budget. */
    Error mapWrite(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name,
                   const ContentStorageRoots &roots, std::string_view compatibility, bool temporaryVanilla,
                   const std::vector<ProtectedContentRoot> &sources, uint64_t limit, ContentWriteMapping &out) const;
    /** Compare the current winner to the captured bytes and publish an exclusive new object.
     * Successful commits revoke all snapshots and readers; failures preserve the current view.
     * The caller serializes mutations and supplies complete protected roots.
     */
    ContentCopyResult commitMapping(const ContentStack &stack, const ContentCopyScope &scope,
                                    const ContentStorageRoots &roots, std::string_view compatibility,
                                    bool temporaryVanilla, const std::vector<ProtectedContentRoot> &sources,
                                    const ContentWriteMapping &mapping, ContentCopyRecord &out);

    /** Explicit immutable recovery checkpoint, not automatic discovery.
     * Caller serializes changes and supplies a trusted local checkpoint ID on recovery.
     * Temporary vanilla sessions cannot be checkpointed or recovered.
     * Limit bounds the complete evidence including original and redirected bytes.
     */
    ContentCreateResult checkpoint(const ContentStack &stack, const ContentCopyScope &scope,
                                   const ContentStorageRoots &roots, std::string_view compatibility,
                                   const std::vector<ProtectedContentRoot> &sources, uint64_t limit,
                                   std::string &checkpointId) const;
    /** Restore an exact checkpoint into a fresh index; failure preserves the current view. */
    Error recover(const ContentStack &stack, const ContentCopyScope &scope, const ContentStorageRoots &roots,
                  std::string_view compatibility, const std::vector<ProtectedContentRoot> &sources,
                  std::string_view checkpointId, uint64_t limit);

private:
    ContentCopyResult publish(const ContentStack &stack, const ContentCopyScope &scope, const std::string &key,
                              const std::string &origin, const ContentWritablePaths &paths, bool temporaryVanilla,
                              const std::vector<ProtectedContentRoot> &sources, std::span<const uint8_t> bytes,
                              uint64_t limit, ContentCopyRecord &out, const ContentCopyRecord *prior = nullptr,
                              const std::vector<uint8_t> *original = nullptr);
    Error availableName(const ContentStack &stack, const std::string &key) const;
    bool hidden(std::string_view key) const;
    std::map<std::string, ContentOverlayEntry> visibleEntries(const ContentStack &stack) const;
    Error recoveryEvidence(const ContentStack &stack, const ContentCopyScope &scope, std::string_view compatibility,
                           uint64_t limit, std::vector<uint8_t> &out) const;
    bool matches(const ContentStack &stack, const ContentCopyScope &scope) const;
    ContentCopyScope _scope;
    std::weak_ptr<const int> _generation;
    std::shared_ptr<const int> _viewGeneration;
    std::map<std::string, ContentCopyRecord> _records;
    std::unordered_set<std::string> _whiteouts;
    std::unordered_set<std::string> _renameSources;
    std::map<std::string, std::vector<uint8_t>> _originalBytes;
};

} // namespace reluva
