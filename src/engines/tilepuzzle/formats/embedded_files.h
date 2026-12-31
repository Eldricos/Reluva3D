// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>

// Files built into the program: cmake/EmbedFileTable.cmake makes a .cpp of
// their bytes, which includes this header and defines the table.

namespace reluva::tilepuzzle {

/** One file built in. */
struct EmbeddedFile {
    const char *name; // "starter/levels/hub.txt"
    const unsigned char *data;
    std::size_t size;
};

/** The starter game's files. */
///@{
extern const EmbeddedFile kEmbeddedFiles[];
extern const std::size_t kEmbeddedFileCount;
///@}

} // namespace reluva::tilepuzzle
