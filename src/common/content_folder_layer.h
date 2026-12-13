// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <filesystem>
#include <set>
#include <string>

namespace reluva {

/**
 * A layer an engine reads as a plain folder over the game's own files (a
 * mod profile's layer, as a hosted program's drive shows it).
 */
struct ContentFolderLayer {
    std::filesystem::path folder;
    /** Normalized names (normalizeArchiveName) left out: per-resource choices of a layer below. */
    std::set<std::string> hidden;
    bool operator==(const ContentFolderLayer &) const = default;
};

} // namespace reluva
