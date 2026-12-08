// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_storage.h"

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
Error prepareContentDirectory(const ContentWritablePaths &paths, bool temporaryVanilla,
                              ContentStoragePurpose purpose, std::string_view name,
                              const std::vector<ProtectedContentRoot> &sources);

} // namespace reluva
