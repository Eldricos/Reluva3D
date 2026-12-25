// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva {

/** How a stream was imploded, which it doesn't say itself: a zip entry's flags do, by bits 1 and 2. */
struct ImplodeKind {
    bool window8K = false;    ///< Copies reach back 8 KB, not 4.
    bool literalTree = false; ///< Literals are coded too, not stored as they are.
};

/**
 * Unpacks data PKZIP 1 "imploded" (zip's compression method 6), whose
 * size is known. This isn't PKWARE's DCL "implode" (decompressDCL).
 * @return An error if the data is damaged or cut short; `out` then holds
 *         what came before.
 */
Error explode(const uint8_t *data, size_t dataSize, size_t size, const ImplodeKind &kind, std::vector<uint8_t> &out);

} // namespace reluva
