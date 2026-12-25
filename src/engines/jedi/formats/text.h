// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::jedi {

/** A number as the game keeps lengths and places: 16 bits whole, 16 bits of fraction. */
using Fixed = int32_t;

/** One of the game's Fixed numbers, for drawing and messages. */
constexpr double toDouble(Fixed value) {
    return value / 65536.0;
}

/** Which comments a kind of text file has. */
enum class Comments {
    kNone,
    kHash, // a line starting with #; lines are read by 0x1e4d4
    // Two kinds, as in C, and letters are read as capitals (0x15e9c). A
    // comment that starts on a line takes the whole of it.
    kC,
};

/** A text file's lines in turn, its comments and blank lines left out, as the game reads them. */
class TextLines {
public:
    TextLines(const std::vector<uint8_t> &data, Comments comments);

    /** Moves to the next line; false at the end, where text() is empty. */
    bool next();
    std::string_view text() const { return _at < _lines.size() ? std::string_view(_lines[_at].text) : ""; }
    /** Why the line can't be read, with where it is. */
    Error fail(const std::string &why) const;

private:
    struct Line {
        std::string text;
        int number;
    };
    std::vector<Line> _lines;
    size_t _at = size_t(-1); // before the first
};

/**
 * Takes a line apart as the game does, with C's scanf: `LineScan(line)
 * .is("AMBIENT").number(light).ok()` is " AMBIENT %d". Blanks may stand
 * before every part, capitals and small letters differ, and what follows
 * the last part asked for doesn't matter. After a part that isn't there
 * nothing more is read, and the values asked for keep what they had.
 */
class LineScan {
public:
    explicit LineScan(std::string_view line) : _rest(line) {}

    /** The text itself, `keyword`. */
    LineScan &is(std::string_view keyword);
    /** A value: a word, up to the next blank; whole numbers; and numbers with a fraction. */
    ///@{
    LineScan &word(std::string &out);
    LineScan &number(int &out);
    LineScan &number(float &out);
    /** What is past 16 bits of fraction is cut off, as the game does (0x8eed8). */
    LineScan &fixed(Fixed &out);
    /** The same for a script's numbers, which the game has more digits of. */
    LineScan &exact(Fixed &out);
    ///@}
    /** The very next character, blank or not, and any blanks before what comes next. */
    ///@{
    LineScan &character(char &out);
    LineScan &blanks();
    ///@}

    /** Whether every part asked for was there. */
    bool ok() const { return _ok; }
    /** How many values were read, before the first part missing. */
    int read() const { return _read; }

private:
    void skipBlanks();
    bool take(double &out);

    std::string_view _rest;
    int _read = 0;
    bool _ok = true;
};

/** The words of a line, split at spaces and tabs. */
std::vector<std::string> words(std::string_view line);

/** A line of a sequence (SEQ ... SEQEND), in an .o or .inf file: a setting's name and what follows it. */
struct Setting {
    std::string name;
    std::vector<std::string> values;
};

} // namespace reluva::jedi
