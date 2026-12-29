// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The Crystal Key's text for a translation pack (T48): what its documents'
// fields show, by its English, written back into the documents a
// translation's folder puts loose over MEDIADB, in the pack's code page,
// with the letters its TrueType faces draw. See
// docs/engines/ishell/games/crystalkey/systems/translation.md.

#include "common/archive.h"
#include "common/content_folder_layer.h"
#include "common/text.h"
#include "common/translation_files.h"

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace reluva {
class ContentSession;
}

namespace reluva::ttf {
class Font;
}

namespace reluva::ishell {

/** What the documents' fields show, as a translation reads it: each different text once, a line each. */
inline constexpr const char *kFieldsFile = "reluva/fields.txt";

/** What the iShell engine knows of the game's text, for a translation. */
std::shared_ptr<const TranslationAdapter> translationAdapter();

/**
 * The title's documents as the runtime reads them, `layers` (lowest
 * first) over `release`: a layer's loose in Content in place of MEDIADB's.
 * Each is "content/<its name>", with kFieldsFile.
 */
Error textFiles(const std::filesystem::path &release, const std::vector<ContentFolderLayer> &layers,
                std::unique_ptr<Archive> &out);

/** textFiles with each folder of `over` above the release as a mod's layer, for the translator's tools. */
Error releaseFiles(const std::filesystem::path &release, const std::vector<std::filesystem::path> &over,
                   std::unique_ptr<Archive> &out);

/** What the runtime draws a translation's text with (Runtime::setLetters). */
struct TranslatedLetters {
    text::CodePage codePage = text::CodePage::kWindows1252;
    std::shared_ptr<ttf::Font> font; ///< the pack's font.ttf; null for none
};

/**
 * The session's translation, or else the pack in `packFolder` (where not
 * empty), over the release with `layers` (lowest first): each document
 * whose fields it changes written into `folder`'s Content, emptied first,
 * which is put over `layers`; what the text is drawn with in `letters`.
 * Without a translation nothing is done; what it shows, and what it
 * can't, is told in `log`.
 */
Error translateFiles(const std::filesystem::path &release, std::vector<ContentFolderLayer> &layers,
                     const ContentSession *session, const std::filesystem::path &packFolder,
                     const std::filesystem::path &folder, TranslatedLetters &letters,
                     std::vector<std::string> *log = nullptr);

} // namespace reluva::ishell
