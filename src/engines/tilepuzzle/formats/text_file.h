// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::tilepuzzle {

/** Goes through a text line by line, remembering which one it's on for errors. Doesn't own the text. */
class LineReader {
public:
    /** Reads `text`, which has to outlive it. */
    explicit LineReader(std::string_view text) : _rest(text) {}
    /** Goes to the next line; false at the end. Leaves out blank lines and those starting with "//". */
    bool next();
    /** Goes to the next line whatever is on it; false at the end. */
    bool nextRaw();
    /** The line it's on, without its line ending. */
    std::string_view line() const { return _line; }
    /** An error about the line it's on. */
    Error fail(const std::string &why) const;

private:
    std::string_view _rest;
    std::string_view _line;
    int _number = 0;
};

/** Splits "name: value"; false if there's no colon straight after a word. */
bool splitKey(std::string_view line, std::string_view &key, std::string_view &value);
/** The words between spaces. */
std::vector<std::string_view> splitWords(std::string_view line);
/** A whole number from 0 to 999999, with nothing after it. */
bool parseNumber(std::string_view word, int &out);
/** Reads a whole text file, up to 1 MiB. */
Error readTextFile(const std::filesystem::path &file, std::string &out);
/** Writes a text file, leaving the one there as it was if it can't. */
Error writeTextFile(const std::filesystem::path &file, const std::string &text);

} // namespace reluva::tilepuzzle
