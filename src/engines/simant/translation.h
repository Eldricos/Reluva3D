// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/content_folder_layer.h"
#include "common/translation_files.h"
#include "graphics/font.h"

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// SimAnt's text for a translation pack (T50): the words in its SHARED
// database (the messages, the tutorial, the info texts, the menus) by
// their records, the program's own that it shows, and its help's. See
// docs/engines/simant/systems/translation.md.

namespace reluva {
class ContentSession;
}

namespace reluva::simant {

/**
 * The SHARED database as a translation reads it, among the game's files:
 * its index's length (4 bytes, lowest first), the index, then its records.
 */
inline constexpr const char *kSharedFile = "shared.dat";

/** What the SimAnt engine knows of the game's text, for a translation. */
std::shared_ptr<const TranslationAdapter> translationAdapter();

/**
 * The game's files a translation reads, in `release` with `layers` over
 * it (lowest first): SHARED as kSharedFile, the program (always the
 * release's), and the help's words as kHelpTextFile.
 */
std::unique_ptr<Archive> textFiles(const std::filesystem::path &release, std::vector<ContentFolderLayer> layers);

/** As textFiles, with each folder of `over` a mod's layer: for the translator's tools. */
Error releaseFiles(const std::filesystem::path &release, const std::vector<std::filesystem::path> &over,
                   std::unique_ptr<Archive> &out);

/** What a translation gives the game besides its files (translateFiles). */
struct Translated {
    std::vector<uint8_t> program; ///< with its words and dialogs; empty where they're the release's
    std::map<std::string, std::string, std::less<>> help; ///< the help's words, for its viewer
    /// The code page of the program's Windows text and of what's typed
    /// (packCodePage); unset without a translation.
    std::optional<text::CodePage> codePage;
    /// Reluva's own font's letters the pack needs, for the menus, the
    /// dialogs and the help, which Windows draws (font::setExtraLetters).
    font::ExtraLetters letters;
};

/**
 * The session's translation, or else the pack in `packFolder` (where not
 * empty), over the release with `content`'s layers (lowest first):
 * SHARED.NDX and SHARED.DAT with the pack's words written into `folder`,
 * emptied first, which is put over the layers, and the rest in `out`.
 * Without a translation nothing is done; what it shows, and what it
 * can't, is told in `log`.
 */
Error translateFiles(const std::filesystem::path &release, std::vector<ContentFolderLayer> &layers,
                     const ContentSession *session, const std::filesystem::path &packFolder,
                     const std::filesystem::path &folder, Translated &out, std::vector<std::string> *log = nullptr);

} // namespace reluva::simant
