// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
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
    int line = 0;                 // its [name]'s
};

/**
 * Splits a file into its sections. Lines before the first section are
 * an error, but for comments; so is a file over `maxBytes`. A UTF-8
 * byte-order mark at the start is skipped.
 */
Error splitSections(std::string_view text, std::vector<TextSection> &out, size_t maxBytes = 16u << 20);

/**
 * The lines of a file that its reader doesn't use: keys it doesn't know
 * in the sections it reads, and whole sections it doesn't read. Kept to
 * be written back, so that a later version's settings, or a person's own,
 * outlive a save. Comments and blank lines aren't kept.
 */
struct UnusedLines {
    std::vector<std::pair<std::string, std::string>> keys;                  // a read section's name, and the line
    std::vector<std::pair<std::string, std::vector<std::string>>> sections; // a section not read, and its lines

    /** Keeps a line of a section that's read. */
    void addKey(const std::string &section, const std::string &line);
    /** Keeps a section that isn't read, whole. */
    void addSection(const TextSection &section);
    /** The lines kept of a section that's read, each ending in a new line; empty for none. */
    std::string keysOf(const std::string &section) const;
    /** The sections kept whole, each after a blank line and its [name]. */
    std::string writeSections() const;

    /** Equal when every line is. */
    bool operator==(const UnusedLines &) const = default;
};

/** How a section's lines are told apart, so that a comment before one stays before it (keepComments). */
enum class LineKind {
    kKeys,    // by key, the first of a key, its second, and so on; a line without `=` by its text
    kRows,    // by place, when the section has as many lines as before
    kObjects, // by `id=`, else by the same text, else the next of the same first word
};

/** The kind of each section's lines, by its name; null: kKeys for all. */
using SectionLines = LineKind (*)(std::string_view section);

/**
 * `written`, a file as a writer makes it, with the comments of `old`, the
 * file it replaces, put back where they were: before the line or section
 * header they came before, or at the end of their section, as matched by
 * `lines`; the comments at the top of the file stay at its top. `written`'s
 * own comments are left out, since `old` has the maker's. A comment
 * before a line or section `written` hasn't goes with it, but for rows
 * when their count changes, whose comments go to their section's start.
 * Blank lines are `written`'s, but within a run of comments, and after
 * those at the top. docs/engines/platformer/systems/editor.md#comments.
 */
std::string keepComments(std::string_view old, std::string_view written, SectionLines lines = nullptr);

/**
 * Writes a file (writeText) with the comments of the one it replaces kept
 * (keepComments): of `from`, or when that's empty of `path` itself; with
 * none there, as it is.
 */
Error writeKeepingComments(const std::filesystem::path &path, std::string_view text, SectionLines lines = nullptr,
                           const std::filesystem::path &from = {});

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

/**
 * The one of `names` nearest to `name`, for a "did you mean": within
 * `most` letters changed, added or taken out, and nearer than any other;
 * empty when none is.
 */
std::string nearestName(std::string_view name, const std::vector<std::string> &names, int most = 2);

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
 * Whether `name` is a plain file name for a project's file: up to 64
 * letters, digits, `-`, `_` and `.`, not starting with a dot or with two
 * dots together, with no folders.
 * Names from a project's own files are checked so, so that none reaches
 * outside it.
 */
bool plainFileName(std::string_view name);

} // namespace reluva::platformer
