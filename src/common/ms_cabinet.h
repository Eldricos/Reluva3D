// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Microsoft's cabinets (.cab), as setup programs and patches carried them:
// docs/common/ms-cabinet.md.

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva {

/** One file of a cabinet, unpacked. */
struct CabinetFile {
    std::string name; ///< As stored, its folders with '/' between them.
    std::vector<uint8_t> data;
};

/**
 * Unpacks a whole cabinet, its checksums checked.
 * @return An error if it's something else, damaged, cut short, one of a
 *         set that goes on in another, packed by a method other than
 *         MSZIP, or larger than `maxSize` unpacked; `out` is then empty.
 */
Error unpackCabinet(std::span<const uint8_t> file, std::vector<CabinetFile> &out, size_t maxSize = size_t(1) << 30);

} // namespace reluva
