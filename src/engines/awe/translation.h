// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/content_session.h"
#include "common/translation.h"
#include "common/types.h"

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// A translation pack (common/translation.h) over Orient Express's text
// (T3): the game's tables under Text\ have a Translation column after each
// column of text, which the game shows in the text's place, so a pack is
// applied by filling those cells as a table is read. See
// docs/common/translation.md.

namespace reluva::awe {

/**
 * Every line of text in the tables under `text/` that a translation can
 * replace: each cell of a column followed by a Translation column, not
 * empty and not "0". A dialogue or movie line (a table with a Line
 * column) is keyed by its Name, Conver., Thread and Nest; any other row
 * by its first cell. The second row with the same key adds " #2", and so
 * on, in the table's order. The column is the text column's heading.
 */
std::vector<TranslatableText> translatableText(const Archive &files);

/**
 * A table's file with each line `applied` has for it in its Translation
 * cell, quoted where the cell needs it; every other byte as it was, in
 * UTF-16 with a byte order mark. `filled` counts the cells.
 * @param file The table's name, normalized.
 */
Error fillTranslations(std::string_view file, const std::vector<uint8_t> &table,
                       const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out,
                       size_t *filled = nullptr);

/** `files`, each table `applied` has lines for read with them filled in (fillTranslations). */
std::unique_ptr<Archive> translatedFiles(std::unique_ptr<Archive> files, std::map<TranslationKey, std::string> applied);

/**
 * The session's translation over `files`, the game's files as its mods
 * leave them; nothing done without one. What it shows, and what it can't,
 * is told in `log`.
 */
Error applyTranslation(const ContentSession &session, std::unique_ptr<Archive> &files,
                       std::vector<std::string> *log = nullptr);

} // namespace reluva::awe
