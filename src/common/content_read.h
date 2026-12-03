// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <filesystem>

namespace reluva {

/**
 * Reads a bounded regular file without following links. On POSIX systems
 * each path component is opened relative to a directory descriptor.
 * Windows currently uses checked paths, not handle-relative traversal.
 * On failure the destination is unchanged.
 */
Error readContentFile(const std::filesystem::path &absolutePath, uint64_t limit,
                      std::vector<uint8_t> &out);

} // namespace reluva
