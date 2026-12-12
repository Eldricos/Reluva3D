// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <iosfwd>

namespace reluva {

/**
 * How much a VCDIFF delta may ask for. A window's source segment, its
 * delta encoding and its target are each held in memory while it is
 * decoded; the caller (an engine, for its own patches) sets the budget.
 */
struct VcdiffLimits {
    uint64_t segment = 256ull << 20;  ///< a window's source segment, in bytes
    uint64_t encoding = 256ull << 20; ///< a window's delta encoding, in bytes
    uint64_t window = 64ull << 20;    ///< a window's target, in bytes
    uint64_t target = 16ull << 30;    ///< the whole target, in bytes
};

/**
 * Applies a VCDIFF delta (RFC 3284) to `source`, writing the target to
 * `target`, which starts empty: windows copy from the source or from the
 * target written so far. The default code table only: a delta with
 * secondary compression or its own code table is refused. An application
 * header (xdelta3's) is skipped, and a window's Adler-32 of its target
 * (xdelta3's) checked. Fails on anything malformed or over `limits`;
 * `target` may then hold part of the result.
 */
Error applyVcdiff(std::istream &source, std::istream &delta, std::iostream &target, const VcdiffLimits &limits = {});

/** The same, file to file; `target` is replaced, and removed on failure. */
Error applyVcdiffFile(const std::filesystem::path &source, const std::filesystem::path &delta,
                      const std::filesystem::path &target, const VcdiffLimits &limits = {});

} // namespace reluva
