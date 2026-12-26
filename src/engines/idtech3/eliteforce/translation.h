// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Elite Force's text for a translation pack (T19): the strings of its
// ext_data tables, by file and key, written into copies laid over the
// files the game mounts. See docs/common/translation.md#elite-force.

#include "common/archive.h"
#include "common/translation_files.h"

#include <filesystem>
#include <limits>
#include <memory>
#include <string>
#include <vector>

namespace reluva {
class ContentSession;
}

namespace reluva::idtech3::eliteforce {

/**
 * The most bytes of a quoted string the game's parser keeps (ui.qvm
 * 114797, efuix86.dll 0x40003d16); a longer one shows the wrong part of
 * itself.
 */
inline constexpr size_t kStringBytes = 1024;
/** Where a translation's files are searched: before every other archive. */
inline constexpr int kTranslationPriority = std::numeric_limits<int>::max();

/** What the id Tech 3 engine knows of Elite Force's text, for a translation. */
std::shared_ptr<const TranslationAdapter> translationAdapter();

/**
 * The text tables and fonts `set` holds, each as the game reads it: the
 * English names (`name.dat`), which the game reads unless g_language
 * names another language. Reads through `set`, which it keeps.
 */
std::unique_ptr<Archive> textFiles(std::shared_ptr<const SearchSet> set);

/**
 * The session's translation, or else the pack in `packFolder` (where not
 * empty), over what `set` mounts: the tables it changes, and the pack's
 * fonts, added to `set` at kTranslationPriority. Without a translation
 * nothing is done; what it shows, and what it can't, is told in `log`.
 */
Error translateMounted(SearchSet &set, const ContentSession *session, const std::filesystem::path &packFolder,
                       std::vector<std::string> *log = nullptr);

} // namespace reluva::idtech3::eliteforce
