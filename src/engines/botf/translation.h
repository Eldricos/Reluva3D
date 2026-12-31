// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/content_folder_layer.h"
#include "common/text.h"
#include "common/translation_files.h"
#include "common/types.h"

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

// Birth of the Federation's text for a translation pack (T56): what
// lexicon.dic's entries say, by their numbers, written into a copy of it
// that a translation's folder puts loose over stbof.res, in the pack's
// code page, with the letters the game's fonts lack added to them. See
// docs/engines/botf/systems/translation.md.

namespace reluva {
class ContentSession;
}

namespace reluva::ttf {
class Font;
}

namespace reluva::botf {

class Font;

/** The font name the lexicon's lines give (TranslatableText::font): every one of the screens'. */
inline constexpr const char *kScreensFont = "the screens' fonts";
/** The font name of Options' title, the one line drawn in human28.fnt. */
inline constexpr const char *kOptionsTitleFont = "Options' title";

/** What the engine knows of the game's text, for a translation. */
std::shared_ptr<const TranslationAdapter> translationAdapter();

/**
 * The text and fonts as the engine reads them from stbof.res, `layers`
 * (lowest first) over `release`: lexicon.dic and each .fnt, a layer's
 * loose at its top in place of the archive's.
 */
Error textFiles(const std::filesystem::path &release, const std::vector<ContentFolderLayer> &layers,
                std::unique_ptr<Archive> &out);

/** textFiles with each folder of `over` above the release as a mod's layer, for the translator's tools. */
Error releaseFiles(const std::filesystem::path &release, const std::vector<std::filesystem::path> &over,
                   std::unique_ptr<Archive> &out);

/** What the screens draw a translation's text with (addPackLetters). */
struct TranslatedLetters {
    text::CodePage codePage = text::CodePage::kWindows1252; ///< of lexicon.dic's bytes
    bool translated = false;                                ///< whether a pack is played
    std::shared_ptr<ttf::Font> made;                        ///< the pack's font.ttf; null for none
};

/**
 * The session's translation, or else the pack in `packFolder` (where not
 * empty), over the release with `layers` (lowest first): its lexicon.dic
 * written into `folder`, emptied first, which is put over `layers`; what
 * the text is drawn with in `letters`. Without a translation nothing is
 * done; what it shows, and what it can't, is told in `log`.
 */
Error translateFiles(const std::filesystem::path &release, std::vector<ContentFolderLayer> &layers,
                     const ContentSession *session, const std::filesystem::path &packFolder,
                     const std::filesystem::path &folder, TranslatedLetters &letters,
                     std::vector<std::string> *log = nullptr);

/**
 * The letters of `letters`' code page past ASCII that `font` lacks, built
 * of its own (BitmapLetters) or made of the pack's font.ttf, added to it
 * (Font::addLetters); nothing for the game's own text.
 */
void addPackLetters(Font &font, const TranslatedLetters &letters);

} // namespace reluva::botf
