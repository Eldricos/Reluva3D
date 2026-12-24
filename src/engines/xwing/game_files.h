// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::xwing {

/** A file of the game's, in its install or on one of its CDs. */
struct GameFile {
    std::filesystem::path path;
    /** Its path in the install, or after "cd1/" or "cd2/" on a CD, with / between folders. */
    std::string name;
};

/**
 * Every file of an install and of the CDs found for it (findCds), by name,
 * letter case aside: the install's first, then CD 1's and CD 2's.
 */
std::vector<GameFile> findGameFiles(const std::filesystem::path &install,
                                    const std::map<std::string, std::string> &settings = {});

/** Those of `files` whose names end with `extension` (".opt"), letter case aside. */
std::vector<GameFile> filesEnding(const std::vector<GameFile> &files, std::string_view extension);

} // namespace reluva::xwing
