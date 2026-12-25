// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::platformer {

/**
 * A part of one of the engine's text files: its `[name]`, and its lines
 * with comments (`#` or `;` first) and blank lines left out.
 */
struct TextSection {
    std::string name;
    std::vector<std::string> lines;
    std::vector<int> lineNumbers; // each line's in the file, from 1, for messages
};

/**
 * Splits a file into its sections. Lines before the first section are
 * an error, but for comments; so is a file over `maxBytes`.
 */
Error splitSections(std::string_view text, std::vector<TextSection> &out, size_t maxBytes = 16u << 20);

/** A `key=value` line, both trimmed; false if it has no `=` or no key. */
bool keyValue(std::string_view line, std::string &key, std::string &value);

/**
 * A line's words, split at white space; a word in double quotes keeps its
 * spaces, with `\"`, `\\` and `\n` inside it. A `key="value"` word keeps
 * its key before the quote. False for a quote left open.
 */
bool splitWords(std::string_view line, std::vector<std::string> &out);

/** A value as splitWords reads it back: quoted when it has to be. */
std::string quoteWord(std::string_view value);

/** A whole number from `min` to `max`; false for anything else. */
bool parseNumber(std::string_view text, int &out, int min, int max);

/** A colour as `#rrggbb`; false for anything else. */
///@{
bool parseColor(std::string_view text, Color &out);
std::string formatColor(Color c);
///@}

/** A text file whole; false when it can't be read or is over `maxBytes`. */
bool readText(const std::filesystem::path &path, std::string &out, size_t maxBytes = 16u << 20);

/** Writes a text file whole, replacing the old one only once the new one is written. */
Error writeText(const std::filesystem::path &path, std::string_view text);

/**
 * Whether `name` is a plain file name for a project's file: letters,
 * digits, `-`, `_` and `.`, not starting with a dot, with no folders.
 * Names from a project's own files are checked so, so that none reaches
 * outside it.
 */
bool plainFileName(std::string_view name);

} // namespace reluva::platformer
