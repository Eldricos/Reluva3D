// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_storage.h"
#include "common/content_stack.h"

#include <span>

namespace reluva {

/** Distinguish refusal before creation from an incomplete newly created file. */
enum class ContentCreateState { kRefused, kIncomplete, kCreated };

struct ContentCreateResult {
    ContentCreateState state;
    Error error;
};

/** Exclusively create a bounded file in a prepared writable category.
 * Existing files are never opened for writing; parents must already exist.
 * Caller supplies all protected roots and excludes concurrent hierarchy
 * mutation. Incomplete creations are retained for explicit recovery.
 * This is not a transactional replacement or a persistence guarantee.
 */
ContentCreateResult createContentFile(const ContentWritablePaths &paths, bool temporaryVanilla,
                                      ContentStoragePurpose purpose, std::string_view name,
                                      const std::vector<ProtectedContentRoot> &sources, std::span<const uint8_t> bytes,
                                      uint64_t limit);

/** Prepare nested directories beneath an existing writable category.
 * Existing plain directories are accepted; links and non-directories are refused.
 * Failure may leave newly created empty directories. Caller excludes concurrent
 * hierarchy mutation and provides the complete protected-source inventory.
 */
Error prepareContentDirectory(const ContentWritablePaths &paths, bool temporaryVanilla, ContentStoragePurpose purpose,
                              std::string_view name, const std::vector<ProtectedContentRoot> &sources);

/** Read a published writable file within the same category and boundary policy.
 * Staging files are inaccessible through this interface. Failure preserves out.
 */
Error readWritableContentFile(const ContentWritablePaths &paths, bool temporaryVanilla, ContentStoragePurpose purpose,
                              std::string_view name, const std::vector<ProtectedContentRoot> &sources, uint64_t limit,
                              std::vector<uint8_t> &out);

/** Open an owned checked reader without buffering the writable file.
 * The caller must provide complete protected roots and exclude hierarchy mutation during open.
 */
Error openWritableContentReader(const ContentWritablePaths &paths, bool temporaryVanilla, ContentStoragePurpose purpose,
                                std::string_view name, const std::vector<ProtectedContentRoot> &sources,
                                ContentReadBudget budget, std::unique_ptr<ContentReader> &out);

/** Replacement state distinguishes a published file from retained staging evidence. */
enum class ContentReplaceState { kRefused, kStaged, kReplaced };

struct ContentReplaceResult {
    ContentReplaceState state;
    Error error;
    std::filesystem::path stage;
};

/** Replace an existing plain writable file only if its bytes match expected.
 * Stage in the same directory, verify both files and publish by rename.
 * Failure after staging retains the named stage; no automatic cleanup.
 * Caller excludes concurrent hierarchy and file mutation and supplies all
 * protected roots. This is not a crash-recovery transaction.
 */
ContentReplaceResult replaceContentFile(const ContentWritablePaths &paths, bool temporaryVanilla,
                                        ContentStoragePurpose purpose, std::string_view name,
                                        const std::vector<ProtectedContentRoot> &sources,
                                        std::span<const uint8_t> expected, std::span<const uint8_t> bytes,
                                        uint64_t limit, const std::function<bool()> &beforePublish = {});

/**
 * Replace one of Reluva's own small records (a script's data, a mod's
 * provenance; never a game's file) with `bytes` whole: written beside it
 * under a staging name, then renamed over it, so a reader sees the old
 * record or the new one. Its folders are made as needed, by Windows'
 * long path form there.
 */
Error replaceContentRecord(const std::filesystem::path &file, std::string_view bytes);

/** Atomically publish a new verified file without replacing an existing entry.
 * Uses the replacement result states; kReplaced means publication succeeded.
 * Caller excludes concurrent hierarchy mutation. Stages are retained on failure.
 */
ContentReplaceResult publishNewContentFile(const ContentWritablePaths &paths, bool temporaryVanilla,
                                           ContentStoragePurpose purpose, std::string_view name,
                                           const std::vector<ProtectedContentRoot> &sources,
                                           std::span<const uint8_t> bytes, uint64_t limit,
                                           const std::function<bool()> &beforePublish = {});

/** Publish verified output for the exact declared dependencies.
 * Paths must belong to the active session. Caller serializes all mutations.
 * The expected digest must come from trusted transformation evidence.
 * Existing entries are never replaced; output key is set only on publication.
 */
ContentReplaceResult publishDerivedCache(const ContentStack &stack, const ContentCacheDescriptor &descriptor,
                                         const std::vector<ContentCacheInput> &inputs, ContentReadBudget inputBudget,
                                         const ContentWritablePaths &paths, bool temporaryVanilla,
                                         const std::vector<ProtectedContentRoot> &sources,
                                         std::span<const uint8_t> bytes, uint64_t outputLimit,
                                         std::string_view expectedDigest, std::string &outKey);

/** Execute a trusted in-process adapter using verified owned input snapshots.
 * No filesystem paths are passed to the adapter. Caller serializes mutations;
 * this is not a sandbox. Failure before publication preserves outKey.
 */
using ContentTransformAdapter = std::function<Error(std::span<const ContentTransformInput>, ContentTransformOutput &)>;
ContentReplaceResult executeContentTransform(const ContentStack &stack, const ContentTransformRequest &request,
                                             const ContentWritablePaths &paths, bool temporaryVanilla,
                                             const std::vector<ProtectedContentRoot> &sources,
                                             const ContentTransformAdapter &adapter, std::string &outKey);

/** Read a cache hit only with current dependencies and trusted output evidence.
 * The output digest must be retained independently of the untrusted cache file.
 * Input budget applies to each verification pass. Failure preserves out.
 * Caller supplies active-session paths and serializes mutations.
 */
Error readDerivedCache(const ContentStack &stack, const ContentCacheDescriptor &descriptor,
                       const std::vector<ContentCacheInput> &inputs, ContentReadBudget inputBudget,
                       const ContentWritablePaths &paths, bool temporaryVanilla,
                       const std::vector<ProtectedContentRoot> &sources, uint64_t outputLimit,
                       std::string_view expectedDigest, std::vector<uint8_t> &out);

/** Canonical persistent receipt, not an authenticity or authorization proof. */
struct ContentCacheReceipt {
    std::string key;
    std::string digest;
    uint64_t size = 0;
};

/** Encode/decode strict versioned evidence. Failure preserves output. */
Error encodeContentCacheReceipt(const ContentCacheReceipt &receipt, std::vector<uint8_t> &out);
Error decodeContentCacheReceipt(std::span<const uint8_t> bytes, ContentCacheReceipt &out);

/** Publish a receipt only after verifying the artifact against trusted evidence.
 * Existing receipts are never overwritten. Missing receipts can be recovered
 * by repeating verification with independently trusted evidence.
 */
ContentReplaceResult publishCacheReceipt(const ContentStack &stack, const ContentCacheDescriptor &descriptor,
                                         const std::vector<ContentCacheInput> &inputs, ContentReadBudget inputBudget,
                                         const ContentWritablePaths &paths, bool temporaryVanilla,
                                         const std::vector<ProtectedContentRoot> &sources, uint64_t outputLimit,
                                         const ContentCacheReceipt &trusted);

/** Require the stored receipt to match independent trusted evidence and verify
 * current dependencies and artifact bytes. Failure preserves out.
 */
Error readReceiptedCache(const ContentStack &stack, const ContentCacheDescriptor &descriptor,
                         const std::vector<ContentCacheInput> &inputs, ContentReadBudget inputBudget,
                         const ContentWritablePaths &paths, bool temporaryVanilla,
                         const std::vector<ProtectedContentRoot> &sources, uint64_t outputLimit,
                         const ContentCacheReceipt &trusted, std::vector<uint8_t> &out);

} // namespace reluva
