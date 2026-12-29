// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Reluva's own lines for a game, as a translation pack gives them (T42):
// reluva.txt, a file an engine gives among the game's, each line its
// English and, after a tab, what's shown in its place. Its adapter lists
// the lines in a pack's reluva.tsv and fills the file. See
// docs/common/translation.md.

#include "common/translation.h"

#include <cstddef>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/** The name an engine gives Reluva's own lines, among the game's files. */
inline constexpr std::string_view kOwnTextFile = "reluva.txt";
/** The pack's table they're in. */
inline constexpr std::string_view kOwnTextTable = "reluva.tsv";

/** reluva.txt before a pack's words: `lines`' English, a line each. */
std::string ownTextFile(const std::vector<std::string_view> &lines);
/** reluva.txt's lines that have words, by their English. */
std::map<std::string, std::string, std::less<>> readOwnText(std::string_view file);
/** reluva.txt with the words of `applied` for `lines` that fit (ownTextFits); how many in `filled`. */
std::string fillOwnText(const std::vector<std::string_view> &lines,
                        const std::map<TranslationKey, std::string> &applied, size_t *filled = nullptr);
/** Whether a line of reluva.txt can hold `words`: a line end or a tab can't be in one. */
bool ownTextFits(std::string_view words);

} // namespace reluva
