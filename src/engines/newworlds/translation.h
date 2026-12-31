// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/content_folders.h"
#include "common/translation_files.h"
#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <vector>

// What Reluva knows of New Worlds' text for a translation (T57): the
// missions' string tables, the mission lists' titles and the lines of
// Reluva's own mission scripts, given to the game as UTF-8, and the
// letters its two fonts lack added to them. See
// docs/engines/newworlds/systems/translation.md.

namespace reluva {
class ContentSession;
}

namespace reluva::ttf {
class Font;
}

namespace reluva::newworlds {

class GameFiles;
struct GameFont;

/** The font name every line gives (TranslatableText::font): fe8pt and fe5pt, as a line can be drawn in either. */
inline constexpr const char *kTextFonts = "fe8pt and fe5pt";

/** What the engine knows of the game's text, for a translation. */
std::shared_ptr<const TranslationAdapter> translationAdapter();

/**
 * The text and fonts as the engine reads them from `files`: the string
 * tables of the missions the lists name, level.dat and kapla.rse, the
 * scripts' lines (kOwnTextFile) and fe8pt's and fe5pt's .fif and .fbp.
 * `files` must outlive `out`.
 */
Error textFiles(const GameFiles &files, std::unique_ptr<Archive> &out);

/** textFiles over `release` with each folder of `over` above it as a mod's layer, for the translator's tools. */
Error releaseFiles(const std::filesystem::path &release, const std::vector<std::filesystem::path> &over,
                   std::unique_ptr<Archive> &out);

/** What a translation gives the game besides its files (translateFiles). */
struct TranslatedText {
    bool translated = false;
    std::shared_ptr<ttf::Font> made; ///< the pack's font.ttf; null for none
    std::set<uint32_t> letters;      ///< every letter of the translated text past ASCII
};

/**
 * The session's translation, or else the pack in `packFolder` (where not
 * empty), over `files`: the tables and lists it changes written into
 * `folder`, emptied first, put over `files`' layers; the scripts' lines
 * given to setScriptWords. Without a translation nothing is done; what it
 * shows, and what it can't, is told in `log`.
 */
Error translateFiles(GameFiles &files, const ContentSession *session, const std::filesystem::path &packFolder,
                     const std::filesystem::path &folder, TranslatedText &out, std::vector<std::string> *log = nullptr);

/**
 * The letters of `text` that `font` lacks, built of its own (BitmapLetters)
 * or made of the pack's font.ttf, added to it (GameFont::addLetters);
 * nothing for the game's own text.
 */
void addPackLetters(GameFont &font, const TranslatedText &text);

} // namespace reluva::newworlds
