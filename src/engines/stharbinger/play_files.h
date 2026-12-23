// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/stharbinger/detection.h"

#include <cstddef>
#include <string>
#include <vector>

namespace reluva::stharbinger {

/** Some of the files that decide how the game plays, as the engine finds them. */
struct PlayFiles {
    std::string what;   ///< For the player: "scripts", say.
    size_t count = 0;   ///< How many there are.
    std::string digest; ///< An MD5 of their names, sizes and contents.
};

/** A release's PlayFiles::digest for each group, in playFiles()'s order. */
struct PlayRelease {
    std::string name;
    std::vector<std::string> digests;
};

/**
 * The files that decide how the game in `parts` plays, in groups that are
 * always the same: its scripts, action sequences, animations and
 * conversations. They are looked up as the engine does, so one that would
 * be read in place of another counts, wherever it is; so does one missing.
 * The pictures, the sounds and the other videos aren't among them.
 */
std::vector<PlayFiles> playFiles(const std::vector<GamePart> &parts);

/** The releases whose files are known, each with both its CDs. */
const std::vector<PlayRelease> &playReleases();

/** The release in `releases` all of `files` are of, or null. */
const PlayRelease *playRelease(const std::vector<PlayFiles> &files, const std::vector<PlayRelease> &releases);

/** What differs in `files` from the closest of `releases`, each a sentence for the player. */
std::vector<std::string> alteredPlayFiles(const std::vector<PlayFiles> &files,
                                          const std::vector<PlayRelease> &releases);

} // namespace reluva::stharbinger
