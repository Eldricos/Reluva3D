// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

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
Error readContentFileRange(const std::filesystem::path &absolutePath, uint64_t offset, uint64_t length,
                           uint64_t limit, std::vector<uint8_t> &out);

} // namespace reluva
