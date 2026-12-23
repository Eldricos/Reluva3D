// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace reluva {

/** Some of the files that decide how the game plays, as the engine finds them. */
struct PlayFiles {
    std::string what;   ///< For the player: "scripts", say.
    size_t count = 0;   ///< How many there are.
    std::string digest; ///< An MD5 of their names, sizes and contents.
};

/** A release's PlayFiles::digest for each group, in the order the engine gives them. */
struct PlayRelease {
    std::string name;
    std::vector<std::string> digests;
};

/** The release in `releases` all of `files` are of, or null. */
const PlayRelease *playRelease(const std::vector<PlayFiles> &files, const std::vector<PlayRelease> &releases);

/** What differs in `files` from the closest of `releases`, each a sentence for the player. */
std::vector<std::string> alteredPlayFiles(const std::vector<PlayFiles> &files,
                                          const std::vector<PlayRelease> &releases);

} // namespace reluva
