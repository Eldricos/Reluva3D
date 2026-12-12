// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"

#include <filesystem>

namespace reluva {

/**
 * Reads a bounded regular file without following links. On POSIX systems
 * each path component is opened relative to a directory descriptor.
 * Windows holds checked ancestor handles without delete sharing and
 * reads a validated file handle; it does not use NT-relative traversal.
 * On failure the destination is unchanged.
 */
Error readContentFile(const std::filesystem::path &absolutePath, uint64_t limit, std::vector<uint8_t> &out);

/** Read an exact byte range from a checked file handle without whole-file allocation.
 * Limit applies to the requested range, not the file size. Failure preserves out.
 */
Error readContentFileRange(const std::filesystem::path &absolutePath, uint64_t offset, uint64_t length, uint64_t limit,
                           std::vector<uint8_t> &out);

/** Open a checked read-only file handle without allocating resource bytes.
 * Successful handles own their file independently of the caller.
 */
Error openContentReader(const std::filesystem::path &absolutePath, ContentReadBudget budget,
                        std::unique_ptr<ContentReader> &out);

/** A file's size and SHA-256 (lower-case hex), read through a checked handle in bounded chunks. */
Error hashContentFile(const std::filesystem::path &absolutePath, uint64_t &size, std::string &digest);

} // namespace reluva
