// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The content check (the content system's adapter obligations) for a
// native port whose files are one search set with a profile's layers
// over it: what engines like Star Trek: Generations' and Harbinger's
// content-check commands share.

#pragma once

#include "common/content_set_scripts.h"
#include "devtools/content_check.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace reluva::tool {

/** What the check needs of one game's engine. */
struct SetContentGame {
    const MetaEngine *meta = nullptr;
    /** The game: its engine, game ID, description and folder, and a target name for the check. */
    GameTarget base;
    /**
     * The game's files as it reads them: with `session`'s layers over
     * them (none if null) and its scripts' files in `scripts`.
     */
    std::function<Error(const ContentSession *session, const ContentScriptFolders &scripts,
                        std::shared_ptr<const SearchSet> &out)>
        mount;
    /** Run the scripts `target`'s session agreed to, as the engine does at its start. */
    std::function<Error(const GameTarget &target, ContentScriptFolders &out, std::vector<std::string> &log)> runScripts;
    /** Which of the game's files (by its names, normalized) the test mod may give a line more. */
    std::function<bool(const std::string &name)> replaceable;
    /** How long each run of the game lasts, in its own time (ms), and the keys pressed, by when. */
    uint64_t runMillis = 20000;
    std::vector<std::pair<uint64_t, uint32_t>> keys;
    /**
     * How far each screen shown moves the game's clock (ms), for a game
     * paced by its screen rather than by waiting; 0 for none.
     */
    uint32_t frameMillis = 0;
};

/**
 * The game run for `target` as the launcher runs it, without a window:
 * `keys` pressed by when (ms), and closed at `millis` of its own time.
 * @param frameMillis How far each screen shown moves its clock (ms), for a game paced by its screen.
 * @param screens If given, how many screens it showed and their checksum.
 * @param ran If given, how long it ran, in its own time (ms).
 */
Error runHeadless(const MetaEngine &meta, const GameTarget &target,
                  const std::vector<std::pair<uint64_t, uint32_t>> &keys, uint64_t millis, uint32_t frameMillis = 0,
                  std::string *screens = nullptr, uint64_t *ran = nullptr);

/**
 * Each name a search set gives the game, normalized, with its bytes'
 * SHA-256, or "(unreadable)" for one it lists but can't read (a damaged
 * member of the release's); a name listed twice is printed and counted
 * in `problems`.
 */
FileDigests playedFiles(const SearchSet &set, int &problems);

/**
 * A mod profile with the real game, in a content system of its own in
 * `scratch`: what the game reads without a profile, with an empty one and
 * with a test mod (imported as a player's package, laid out by the
 * engine's layout), a rival mod above it whose files the profile's
 * choices leave out, a mod's script, and an unused mod; a run of the
 * game without a profile, with the empty one (the same screens) and with
 * the mods, every write in the profile's folder; safe mode; and the
 * install and the mods unchanged. Prints what it finds; the number of
 * problems, or 1 if it couldn't run.
 */
int setContentCheck(const SetContentGame &game, const std::filesystem::path &scratch);

} // namespace reluva::tool
