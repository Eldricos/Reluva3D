// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>

namespace reluva::stlegacy {

/// A file built into the program, as cmake/EmbedFileTable.cmake writes
/// them into a generated .cpp: data/'s.
struct EmbeddedFile {
    const char *name; ///< Its path from its folder's parent: data/release-files.txt.
    const unsigned char *data;
    std::size_t size;
};

/// data/'s files, as the engine's CMakeLists.txt lists them.
extern const EmbeddedFile kEmbeddedFiles[];
extern const std::size_t kEmbeddedFileCount;

} // namespace reluva::stlegacy
