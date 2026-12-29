// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The Mystery of the Mummy's text for a translation pack (T47): its
// numbered lists (the inventory's things, the boxes' questions, each
// level's messages) by their numbers, a message's times kept; the panels'
// tips, which are the program's own; and its font written with a pack's
// letters. See docs/engines/phoenixvr/games/shmummy/systems/translation.md.

#include "common/archive.h"
#include "common/content_folder_layer.h"
#include "common/translation_files.h"

#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {
class ContentSession;
}

namespace reluva::phoenixvr {

class Folder;

/** The panels' tips, as a translation reads them: a line of each one's English (Panels::tipTexts). */
inline constexpr const char *kTipsFile = "reluva/tips.txt";

/** What the Phoenix VR engine knows of the game's text, for a translation. */
std::shared_ptr<const TranslationAdapter> translationAdapter();

/**
 * The files of `files` a translation reads: the lists, the font, the
 * pictures their text is drawn in (to measure it), and the tips as
 * kTipsFile. `files` is kept.
 */
std::unique_ptr<Archive> textFiles(const Folder &files);

/**
 * The game in `release`, each folder of `over` above it as a mod's layer
 * (the lowest first), as textFiles has it: for the translator's tools.
 */
Error releaseFiles(const std::filesystem::path &release, const std::vector<std::filesystem::path> &over,
                   std::unique_ptr<Archive> &out);

/**
 * The session's translation, or else the pack in `packFolder` (where not
 * empty), over the release with `layers` (lowest first): the files it
 * changes (the lists, the font with the pack's letters, the tips) written
 * into `folder`, emptied first, which is put over `layers`; the tips
 * shown in place of their English in `tips`. Without a translation
 * nothing is done; what it shows, and what it can't, is told in `log`.
 */
Error translateFiles(const std::filesystem::path &release, std::vector<ContentFolderLayer> &layers,
                     const ContentSession *session, const std::filesystem::path &packFolder,
                     const std::filesystem::path &folder, std::map<std::string, std::string> &tips,
                     std::vector<std::string> *log = nullptr);

/** A translated tips file's lines: each one's English, a tab, and what's shown in its place, by the English. */
std::map<std::string, std::string> readShownTips(std::string_view file);

} // namespace reluva::phoenixvr
