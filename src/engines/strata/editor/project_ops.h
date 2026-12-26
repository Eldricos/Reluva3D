// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/strata/project.h"

#include <string>
#include <vector>

namespace reluva::strata {
class TextureSet;
} // namespace reluva::strata

/**
 * The project's episodes, maps and prefabs as the editor's Project and
 * Prefabs popups change them: each change made to strata.ini or the
 * folders at once, as those popups make every change.
 */
namespace reluva::strata::edit {

/** Adds an episode at the end, starting at map `start`, and saves strata.ini. */
Error addEpisode(Project &project, const std::string &start);

/** Removes episode `index` and saves strata.ini; the only one left can't be, as a game needs one to start. */
Error removeEpisode(Project &project, size_t index);

/** The project's maps whose next or secret exit's map is `name`, and those that can't be read. */
std::vector<std::string> mapsNaming(const Project &project, TextureSet &textures, const std::string &name);

/**
 * Renames map `from` to `to`, a name no other map has, and what names
 * it: the episodes that start at it (saving strata.ini), and the next
 * and secret exit's map of the project's other maps, each written again
 * by the editor's writer. `skip` is left to the caller: the map open in
 * the editor, whose own copy has to change.
 * @param rewritten The maps written again, if not null.
 */
Error renameMap(Project &project, TextureSet &textures, const std::string &from, const std::string &to,
                const std::string &skip = {}, std::vector<std::string> *rewritten = nullptr);

/** Deletes map `name`'s file; refused for one an episode starts at. */
Error deleteMap(Project &project, const std::string &name);

/** Deletes prefab `name`'s file. */
Error deletePrefab(Project &project, const std::string &name);

} // namespace reluva::strata::edit
