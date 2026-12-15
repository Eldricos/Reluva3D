// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/content_layout.h"
#include "common/content_search.h"
#include "common/content_session.h"
#include "common/types.h"

#include <filesystem>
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

/**
 * The same under a mod profile's launch session: the install without its
 * add-ons (addOnArchivesIn), which the profile plays only as mods, then
 * each of the session's layers in its order, each opened as a game
 * folder, later ones searched first. On failure `set` is left as it was.
 */
Error mountContentGame(SearchSet &set, const std::filesystem::path &install, const ContentSession &session,
                       std::vector<std::string> &warnings);

/**
 * Where Midtown Madness 2's mods put their files (P6.9d): archives at the
 * game's top, which it reads as it reads its own, and loose files under
 * the folders its archives hold, which it reads above them.
 */
ContentLayout mm2ContentLayout();

} // namespace reluva::age
