// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Jedi Knight's and Mysteries of the Sith's text for a translation pack
// (T19): their .uni string tables by file and key, written into copies
// the game reads as loose files over its archives. See
// docs/common/translation.md#jedi-knight-and-mysteries-of-the-sith.

#include "common/archive.h"
#include "common/content_folder_layer.h"
#include "common/text.h"
#include "common/translation_files.h"
#include "engines/sith/formats/font.h"
#include "graphics/text_letters.h"

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva {
class ContentSession;
}

namespace reluva::sith {

/** The most bytes of a table's line the game reads; the rest of it is dropped (0x435b77). */
inline constexpr size_t kStringLineBytes = 254;

/**
 * `font` for a pack's text, in `lettering.text` (T25): each byte at its
 * letter, the font's own glyph where it has the letter, else one built of
 * its parts or made of `lettering.made`, and no glyph where none is, so
 * that the game draws its fallback. The
 * glyphs the font keeps stay where they are in its strip, those built
 * or made after them. Fails if the strip has more than 256 colours to
 * build letters of.
 */
Error fontForText(const Font &font, const FontLettering &lettering, Font &out);

/** What the sith engine knows of the games' text, for a translation. */
std::shared_ptr<const TranslationAdapter> translationAdapter();

/**
 * The string tables and fonts of the game in `install`, `layers` over it
 * (the lowest first), each as the game finds it: a loose file at drive C's
 * top, then in `resource`, then in the archives of `Resource`. An
 * episode's table is named `episode/<episode>/misc/cogstrings.uni`, the
 * episode's archive's name without its extension, and found in the
 * episode's folder, then its archive; a loose `misc/cogstrings.uni` at
 * the top is every episode's, and named so instead.
 */
std::unique_ptr<Archive> textFiles(const std::filesystem::path &install, const std::vector<ContentFolderLayer> &layers);

/**
 * The session's translation, or else the pack in `packFolder` (where not
 * empty), over the game in `install` with `layers`: the tables it changes
 * written into `folder` (emptied first) as the game finds them first, and
 * that folder added on top of `layers`. Without a translation nothing is
 * done; what it shows, and what it can't, is told in `log`.
 * @param typed Given the code page of the pack's text, where not null and
 *     there's a translation (Win32Process::typedCodePage).
 */
Error translateFiles(const std::filesystem::path &install, const ContentSession *session,
                     const std::filesystem::path &packFolder, const std::filesystem::path &folder,
                     std::vector<ContentFolderLayer> &layers, std::vector<std::string> *log = nullptr,
                     std::optional<text::CodePage> *typed = nullptr);

} // namespace reluva::sith
