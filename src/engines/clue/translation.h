// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Clue's text for a translation pack (T11): its text files line by line,
// dialogInfo.res's labels by dialog and control, and Reluva's own English
// (reluva.txt), each written over the English where the game reads it.
// See docs/common/translation.md#clue.

#include "common/archive.h"
#include "common/content_folder_layer.h"
#include "common/translation_files.h"
#include "engines/clue/game_data.h"

#include <filesystem>
#include <memory>
#include <vector>

namespace reluva {
class ContentSession;
}

namespace reluva::clue {

/** What Clue's engine knows of its text, for a translation. */
std::shared_ptr<const TranslationAdapter> translationAdapter();

/**
 * The game's files as `data` finds them, each by its name, and Reluva's
 * own English (kOwnTextFile) where they haven't got it.
 */
std::unique_ptr<Archive> gameFiles(std::shared_ptr<const GameData> data);

/**
 * The game in `gameDir`, each folder of `over` above it as a mod's layer
 * (the lowest first), as gameFiles has them: for the translator's tools.
 */
Error releaseFiles(const std::filesystem::path &gameDir, Language language,
                   const std::vector<std::filesystem::path> &over, std::unique_ptr<Archive> &out);

/**
 * The session's translation, or else the pack in `packFolder` (where not
 * empty), over the game `data` reads: the files it changes written into
 * `folder` (emptied first) and that folder added on top of `layers`. Without
 * a translation nothing is done; what it shows, and what it can't, is told
 * in `log`, and what the fonts need for its text in `lettering`.
 */
Error translateFiles(const GameData &data, const ContentSession *session, const std::filesystem::path &packFolder,
                     const std::filesystem::path &folder, std::vector<ContentFolderLayer> &layers,
                     std::vector<std::string> *log = nullptr, TranslationLettering *lettering = nullptr);

} // namespace reluva::clue
