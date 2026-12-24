// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>

namespace reluva::newworlds {

/// A file built into the program: the mission scripts, as
/// cmake/EmbedFileTable.cmake writes them into a generated .cpp.
struct EmbeddedFile {
    const char *name; ///< Its path from its folder's parent: scripts/c4.nws.
    const unsigned char *data;
    std::size_t size;
};

/// The mission scripts (game/scripts/scripts.cmake's list), in that order.
extern const EmbeddedFile kEmbeddedFiles[];
extern const std::size_t kEmbeddedFileCount;

} // namespace reluva::newworlds
