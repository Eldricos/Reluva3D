// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/content_layout.h"
#include "common/content_script.h"
#include "common/content_search.h"
#include "common/content_session.h"
#include "common/content_set_scripts.h"
#include "common/types.h"
#include "engines/engine.h"

#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::age {

/**
 * How many archives one folder (the install, or a mod's) may add; a mod
 * profile's layers get priorities above every archive of the folders
 * below them.
 */
constexpr int kPrioritiesPerFolder = 1000;

/**
 * A folder's files as the game reads its own: every .ar archive in it
 * (later names, compared in lower case, ranked above earlier ones), with
 * the folder's loose files above them. A mod's folder (`modFolder`)
 * hides its Reluva manifest. See docs/engines/age/games/mm2/formats/ar.md
 * for what is and isn't known about the original's order.
 *
 * An archive that can't be opened is skipped and reported in `warnings`.
 */
Error openGameFolder(const std::filesystem::path &dir, bool modFolder, std::vector<std::string> &warnings,
                     std::vector<ContentLayerArchive> &out);

/**
 * Whether `name`, a file's name in any case, is one of the archives the
 * game shipped with: mm2core.ar, mm2tex.ar, mm2aud.ar and mm2audex.ar.
 */
bool ownArchive(std::string_view name);

/**
 * The .ar files in `install` the game didn't ship with (ownArchive): the
 * add-ons a player dropped there, in the order openGameFolder ranks them,
 * lowest first.
 */
std::vector<std::filesystem::path> addOnArchivesIn(const std::filesystem::path &install);

/**
 * Replaces what `set` holds with an install's files (openGameFolder). A
 * folder without any archive is an error, and leaves `set` as it was.
 */
Error mountGame(SearchSet &set, const std::filesystem::path &install, std::vector<std::string> &warnings);

/** The folders of files mods' scripts wrote (runContentScripts). */
using ScriptFolders = ContentScriptFolders;

/**
 * The same under a mod profile's launch session: the install without its
 * add-ons (addOnArchivesIn), which the profile plays only as mods, then
 * each of the session's layers in its order, each opened as a game
 * folder, later ones searched first, and a mod's script's files in
 * `scripts` just above its mod's, so the mods above still win. On
 * failure `set` is left as it was.
 */
Error mountContentGame(SearchSet &set, const std::filesystem::path &install, const ContentSession &session,
                       std::vector<std::string> &warnings, const ScriptFolders &scripts = {});

/**
 * What a mod's script may use in Midtown Madness 2 (P6.8): sized for the
 * game's files (the largest of its archives' members is about 4 MB), and
 * never to write what runs as code.
 */
ContentScriptLimits scriptLimits();

/**
 * Run the scripts the player let `session`'s mods run, lowest mod first,
 * each reading the game's files as they are under its mod
 * (mountContentGame up to its mod's layer, earlier scripts' files
 * included). The files each writes are kept in a folder under `cache`
 * (keepContentFiles), given in `out` for mountContentGame; a script's
 * data is kept in `savePath` (contentScriptDataPath). Fails with the
 * first script that does, or whose check() stops the start.
 * @param log Where the scripts' printing goes, each line with its mod.
 */
Error runContentScripts(const ContentSession &session, const std::filesystem::path &install,
                        const std::filesystem::path &savePath, const std::filesystem::path &cache, ScriptFolders &out,
                        std::vector<std::string> &log);

/**
 * The game's files as its start mounts them for `target`, in the one step
 * the engine's run and its content check share. Under a mod profile its
 * mods' scripts run first (runContentScripts, their files under the save
 * folder's `cache`), the files are mounted with theirs (mountContentGame),
 * and the profile's options start as the game's (startOptionsFrom);
 * without one, the install as it is (mountGame). On failure `set` is left
 * as it was.
 * @param log Where the scripts' printing goes, each line with its mod.
 * @param scripts The folders the scripts wrote, if given.
 */
Error startContent(const GameTarget &target, SearchSet &set, std::vector<std::string> &warnings,
                   std::vector<std::string> &log, ScriptFolders *scripts = nullptr);

/**
 * Where Midtown Madness 2's mods put their files (P6.9d): archives at the
 * game's top, which it reads as it reads its own, and loose files under
 * the folders its archives hold, which it reads above them.
 */
ContentLayout mm2ContentLayout();

} // namespace reluva::age
