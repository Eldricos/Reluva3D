// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What engines' content-check commands share: a content system of their
// own for an installed game, in a scratch folder, started as the launcher
// starts one, and the game's files fingerprinted to compare runs.

#pragma once

#include "common/content_manager.h"
#include "common/types.h"
#include "engines/engine.h"

#include <filesystem>
#include <map>
#include <set>
#include <string>

namespace reluva::tool {

/**
 * One installed game with a content system kept apart from the player's
 * (every file of it under a scratch folder): a profile with no mods, one
 * with the mods added as used, and the mods added as unused never in
 * either. The game's folder is only read.
 */
class ContentCheck {
public:
    /**
     * Sets it up in `scratch`, emptied first, for `game` (its engine, game
     * ID and folder; its target name is given here).
     */
    Error open(const std::filesystem::path &scratch, const GameTarget &game);
    /**
     * A mod folder of `files` (names with '/', and their bytes) in the
     * scratch folder, registered; enabled in the modded profile if `used`.
     */
    Error addMod(const std::string &name, const std::map<std::string, std::string> &files, bool used);
    /**
     * The game as the launcher starts it with the empty or the modded
     * profile, its save folders in the scratch folder; warnings accepted,
     * the mods' code and patches run as `runCode` says.
     */
    Error launch(const MetaEngine &meta, bool modded, GameTarget &out);
    /** Whether the player agrees to the mods' code and patches when asked. */
    bool runCode = false;
    /** Where a mod added by `name` is. */
    std::filesystem::path modFolder(const std::string &name) const { return _scratch / "mods" / name; }

private:
    std::filesystem::path _scratch;
    GameTarget _game;
    ContentManager _manager;
    std::string _empty;
    std::string _modded;
};

/** Each regular file under `root`, by its path there ('/'), with its bytes' SHA-256. */
using FileDigests = std::map<std::string, std::string>;
FileDigests digestFiles(const std::filesystem::path &root);
/** The SHA-256 of some bytes, in hex. */
std::string digestBytes(const std::string &bytes);
/**
 * Prints each name added, missing or different between two fingerprints
 * of the same thing, but those in `expected`, and how many; the number
 * found. `what` names it in the summary line.
 */
int compareDigests(const FileDigests &before, const FileDigests &after, const std::string &what,
                   const std::set<std::string> &expected = {});

} // namespace reluva::tool
