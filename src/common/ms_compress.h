// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Files packed by Microsoft's COMPRESS.EXE (SZDD and KWAJ), as setup disks
// of MS-DOS and Windows 3.1's time hold them: SETUP.EX_, README.TX_. See
// docs/common/ms-compress.md.

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/** Whether it's one of COMPRESS.EXE's files, by its first bytes. */
bool isCompressedFile(std::span<const uint8_t> file);

/**
 * Unpacks one.
 * @return An error if it's something else, damaged, cut short, or larger
 *         than `maxSize` unpacked; `out` is then not to be used.
 */
Error expandFile(std::span<const uint8_t> file, std::vector<uint8_t> &out, size_t maxSize = size_t(1) << 31);

/**
 * What the file `name` was called before it was packed: "setup.ex_" gives
 * "setup.exe" where the file says so, or its whole name where that's kept.
 * `name` as it is if nothing's known.
 */
std::string expandedName(std::string_view name, std::span<const uint8_t> file);

} // namespace reluva
