// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A game's Windows Help (common/winhelp.h) in a translation pack's words
// (T42): its topics' titles and paragraphs, its contents and its index,
// each by its place. An engine gives them as one file among the game's,
// reluva-help.txt, with their English; its adapter lists them and fills
// the file with the pack's, which the engine gives its help viewer. The
// help's pictures and links are written in a pack's table as
// {picture N} and {link N}words{/link}, and a translation keeps the same.
// See docs/common/translation.md.

#include "common/translation.h"
#include "common/winhelp.h"

#include <cstddef>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/**
 * The file an engine gives the help's words in, among the game's files:
 * a heading saying whose they are, then each line a key, a tab and its
 * words as a table's cell.
 */
inline constexpr std::string_view kHelpTextFile = "reluva-help.txt";
/** The pack's table they're in. */
inline constexpr std::string_view kHelpTable = "help.tsv";

/** A help's words a pack can give, in its table's form. */
struct HelpLine {
    std::string key; ///< "topic 3 title", "topic 3 paragraph 2", "contents 4", "keyword 10": counted from 1
    std::string english;
};
/** The words in a help's topics and ways in; a paragraph without words (a picture alone) isn't one. */
std::vector<HelpLine> helpLines(const std::vector<winhelp::Topic> &topics, const winhelp::Navigation &navigation);

/** A help's words by key: its English, or as a pack gives them. */
using HelpWords = std::map<std::string, std::string, std::less<>>;
/**
 * reluva-help.txt as the engine gives it, before a pack's words: each of
 * the help's lines and its English. Empty if `help` can't be read.
 * @param contents The help's contents file (.cnt), if it has one.
 */
std::string helpTextFile(const std::vector<uint8_t> &help, std::string_view contents = {});
/** reluva-help.txt's lines, as helpTextFile or writeHelpWords gave them. */
HelpWords readHelpWords(std::string_view file);
/** Whether reluva-help.txt has a pack's words (writeHelpWords) rather than the help's English. */
bool helpTranslated(std::string_view file);
/**
 * reluva-help.txt with a pack's words: the lines of `applied` for
 * kHelpTextFile that fit their English, which `english` (the file as
 * helpTextFile gave it) has; how many in `filled`.
 */
std::string writeHelpWords(std::string_view english, const std::map<TranslationKey, std::string> &applied,
                           size_t *filled = nullptr);
/** Whether `translation` can stand for `english`: the same pictures and links, each link closed. */
bool helpWordsFit(std::string_view english, std::string_view translation);

/** The topics and ways in with `words` in place of their English; the index sorted again by its words. */
void translateHelp(std::vector<winhelp::Topic> &topics, winhelp::Navigation &navigation, const HelpWords &words);

} // namespace reluva
