// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <vector>

namespace reluva::zero::swbf {

/** Where the game's data is, in an install. */
constexpr const char *kDataFolder = "GameData/Data/_LVL_PC/";

/** A data file of the English 1.0 release. */
struct DataFile {
    const char *name = nullptr; ///< Below kDataFolder.
    uint64_t size = 0;
    const char *md5 = nullptr; ///< Of the whole file.
};

/** Every data file the release installs, by name. */
const std::vector<DataFile> &dataFiles();

} // namespace reluva::zero::swbf
