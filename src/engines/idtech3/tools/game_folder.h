// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A game folder given to reluva-tool's id Tech 3 commands (".../BaseEF"),
// mounted as the engine mounts it.

#pragma once

#include "common/archive.h"
#include "common/text.h"
#include "engines/idtech3/client/scene.h"

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::idtech3::tool {

/**
 * The game folder's install (the folder above it) and its own name, for
 * the mods list ("$modlist").
 */
std::pair<std::filesystem::path, std::string> idTech3Folders(const char *folder);

/**
 * Mounts the game folder, printing its warnings to stderr.
 * @param skip Paks left out (lower case), as the launcher leaves out the
 *        Expansion Pack's when it's turned off.
 * @return False, having printed why, if it can't be mounted.
 */
bool mountIdTech3(const char *folder, reluva::SearchSet &set, const std::vector<std::string> &skip = {});

/**
 * Lays the Elite Force translation pack in `pack` over `set`, printing
 * what it shows and what it can't.
 * @param written Where not null, a folder the files it lays over are
 *        written to, for a pack's author to see what the game is given.
 * @param typed Where given, the code page the game's typed letters are
 *        sent in for this pack, as the engine's start sets it.
 * @return False, having printed why, if the pack can't be read or the
 *         files written.
 */
bool translateIdTech3(const char *pack, reluva::SearchSet &set, const char *written = nullptr,
                      std::optional<reluva::text::CodePage> *typed = nullptr);

/**
 * A digest of what `pictures` draw, as 16 hex digits: the same for the
 * same screen, run after run, and on every platform.
 * @param shaderName A picture's shader's name.
 */
std::string picturesDigest(const std::vector<Picture> &pictures, const std::function<std::string(int32_t)> &shaderName);

} // namespace reluva::idtech3::tool
