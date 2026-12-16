// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Mods' scripts (P6.8) for a game whose files are one search set with a
// profile's layers over it (mountContentSession): each script reads the
// game as it is under its own mod, and the files it writes are read just
// above that mod.

#pragma once

#include "common/content_folders.h"
#include "common/content_search.h"

#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva {

/**
 * The folders of files mods' scripts wrote (runContentSetScripts), by the
 * layer of the mod whose script wrote each ("mod:<local ID>").
 */
using ContentScriptFolders = std::map<std::string, std::filesystem::path>;

/**
 * `open`, with each layer's script folder in `scripts` added above what
 * `open` adds for it, at `rank` (below the session's layer span). With
 * `top`, the layers above it add nothing. Fails with the layer's error,
 * or if `top` isn't one of `session`'s layers.
 */
Error withContentScriptFolders(const ContentSession &session, ContentLayerOpener open, ContentScriptFolders scripts,
                               int rank, const std::optional<std::string> &top, ContentLayerOpener &out);

/**
 * How an engine makes its search set afresh: its game's own files, then
 * `session`'s layers over them as `open` opens each (mountContentSession).
 */
using ContentSetMount = std::function<Error(const ContentLayerOpener &open, std::shared_ptr<const SearchSet> &out)>;

/**
 * Run the scripts the player let `session`'s mods run, lowest mod first,
 * each over the set `mount` makes with the layers up to its mod's,
 * earlier scripts' files included. The files each writes are kept in a
 * folder under `run.cache` (keepContentFiles), given in `out` for
 * withContentScriptFolders; a script's data is kept in `run.savePath`
 * (contentScriptDataPath). Fails with the first script that does, or
 * whose check() stops the start.
 * @param open How the engine opens a layer, the scripts' folders aside.
 * @param rank Where in its mod's layer a script's folder goes.
 * @param log Where the scripts' printing goes, each line with its mod.
 */
Error runContentSetScripts(const ContentSession &session, const ContentFolderScripts &run,
                           const ContentLayerOpener &open, int rank, const ContentSetMount &mount,
                           ContentScriptFolders &out, std::vector<std::string> &log);

} // namespace reluva
