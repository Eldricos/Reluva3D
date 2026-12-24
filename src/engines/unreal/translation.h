// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The Fallen's text for a translation pack (T12): its .int files by file,
// section and key, and its dialogue tables' lines by record, each written
// over the English where the game reads it; and a pack's fonts
// (kTranslationFontPackage). See docs/common/translation.md#the-fallen.

#include "common/archive.h"
#include "common/content_folder_layer.h"
#include "common/translation_files.h"
#include "engines/unreal/formats/game_files.h"

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace reluva {
class ContentSession;
}

namespace reluva::unreal {

/** What the Unreal engine knows of The Fallen's text, for a translation. */
std::shared_ptr<const TranslationAdapter> translationAdapter();

/**
 * The files of `files` a translation reads, by their names from the game's
 * top: the int folder's .int files and dialogue tables, System's .int files
 * of the script packages, the packages the HUD's fonts are in, and a
 * pack's font package where a layer has one.
 */
std::unique_ptr<Archive> textFiles(const GameFiles &files);

/**
 * The game in `gameDir`, each folder of `over` above it as a mod's layer
 * (the lowest first), as textFiles has them: for the translator's tools.
 */
Error releaseFiles(const std::filesystem::path &gameDir, const std::vector<std::filesystem::path> &over,
                   std::unique_ptr<Archive> &out);

/**
 * The session's translation, or else the pack in `packFolder` (where not
 * empty), over `files`: the files it changes written into `folder` (emptied
 * first) and that folder added on top of `layers`. Without a translation
 * nothing is done; what it shows, and what it can't, is told in `log`.
 */
Error translateFiles(const GameFiles &files, const ContentSession *session, const std::filesystem::path &packFolder,
                     const std::filesystem::path &folder, std::vector<ContentFolderLayer> &layers,
                     std::vector<std::string> *log = nullptr);

} // namespace reluva::unreal
