// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// LEGO Alpha Team's text for a translation pack (T29): the entries of its
// six *_EN.TXT tables, by file and key, and its .DDF fonts with a pack's
// letters, laid over the game in rebuilt archives. See
// docs/common/translation.md#lego-alpha-team.

#include "common/archive.h"
#include "common/content_folder_layer.h"
#include "common/translation_files.h"
#include "common/types.h"
#include "graphics/text_letters.h"

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace reluva {
class ContentSession;
}

namespace reluva::netimmerse::alphateam {

/** The name every line's font is given: which font draws which line isn't known, so a letter is checked in all. */
inline constexpr const char *kTranslationFont = "every font";

/** A .DDF font, and its page of the bytes 128 to 255, made for a pack's text (fontForText). */
struct FontForText {
    std::vector<uint8_t> font; ///< the .DDF
    std::vector<uint8_t> page; ///< its page 1, as TGA
    int unplaced = 0;          ///< letters with no room on the page, drawn as nothing
    bool changed = false;      ///< whether any letter is other than the font's
};

/**
 * A font of the game, `font` (.DDF) and its pages `page0` and `page1`
 * (TGA), for a pack's text in `lettering.text`: each byte from 128 at its
 * letter, the font's own glyph where it has the letter, else one built of
 * its parts or made of `lettering.made`, and none where neither is. All
 * Cyrillic and Greek is there, on page 1, which the game draws at a size
 * of its own (DdfFont): a letter is built there of page 0's glyphs scaled
 * to it. Page 1 is packed again from the top left, kept glyphs copied as
 * they are; page 0 and the bytes below 128 stay the font's. Fails for a
 * font not laid out as the game's are (two pages split at 128, each an
 * 8-bit TGA with a palette).
 */
Error fontForText(const std::vector<uint8_t> &font, const std::vector<uint8_t> &page0,
                  const std::vector<uint8_t> &page1, const FontLettering &lettering, FontForText &out);

/** What the netimmerse engine knows of Alpha Team's text, for a translation. */
std::shared_ptr<const TranslationAdapter> translationAdapter();

/**
 * The text tables and fonts of the game in `install`, `layers` over it
 * (the lowest first), each as the game finds it: loose in `install`, then
 * in the highest of the layers' archives (a member loose at a layer's top,
 * in a folder named as its archive, or a whole archive), then the
 * release's. Names are the members', normalized.
 */
std::unique_ptr<Archive> textFiles(const std::filesystem::path &install, const std::vector<ContentFolderLayer> &layers);

/**
 * The session's translation, or else the pack in `packFolder` (where not
 * empty), over the game in `install` with `layers`: the tables and fonts
 * it changes written into `folder` (emptied first) and their archives
 * rebuilt there with them (generatedLayers), added on top of `layers`.
 * Without a translation nothing is done; what it shows, and what it
 * can't, is told in `log`.
 */
Error translateFiles(const std::filesystem::path &install, const ContentSession *session,
                     const std::filesystem::path &packFolder, const std::filesystem::path &folder,
                     std::vector<ContentFolderLayer> &layers, std::vector<std::string> *log = nullptr);

} // namespace reluva::netimmerse::alphateam
