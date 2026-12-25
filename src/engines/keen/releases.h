// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The five Commander Keen games and their files. See
// docs/engines/keen/formats/files.md.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::keen {

/** A file as a release has it. */
struct ReleaseFile {
    const char *name;
    uint64_t size;
    const char *md5; ///< Of all of it, in hex.
};

/** A game, and the one release of it that Reluva knows. */
struct Game {
    const char *id;
    const char *title;
    const char *version;
    const char *extension;  ///< Its own files' ending, in lower case.
    const char *programMd5; ///< The program's as detection takes it (kDetectionHashBytes).
    /** Everything it needs: its program, the other files of kMainFiles, then the rest. */
    std::vector<ReleaseFile> files;

    /** Its program's file name. */
    const char *program() const { return files.front().name; }
};

/** How many of Game::files any release would have by those names: the program and what it draws and plays with. */
constexpr size_t kMainFiles = 4;

/** Every game, in the series' order. */
const std::vector<Game> &games();
/** The game with this id, or null. */
const Game *findGame(const std::string &gameId);

} // namespace reluva::keen
