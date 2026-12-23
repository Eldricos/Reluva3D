// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Windows Help files (.hlp): their topics' titles, text, links and
// pictures, from the format's public description (Manfred Winterhoff's
// helpfile.txt, which documents helpdeco). Fonts, macros and pictures'
// hot spots are skipped. See docs/common/winhelp.md.

#include "common/types.h"

#include <cstdint>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::winhelp {

/** In a topic's text, where a picture stands and where a link's words are. */
constexpr char kPictureMark = '\x01'; // kPictureMark, the picture's number (|bm<n>), kPictureMark
constexpr char kLinkMark = '\x02';    // kLinkMark, the topic's index, kLinkMark, its words, kLinkEnd
constexpr char kLinkEnd = '\x03';

/** A help topic with UTF-8 title and text. */
struct Topic {
    std::string title;
    // Paragraphs separated by blank lines; a table's cells by tabs, its
    // rows by blank lines. Windows' quotes and dashes as plain ASCII. With
    // the marks above for pictures and links (plainText() leaves them out).
    std::string text;
};
/** A topic's text without the picture and link marks: the pictures dropped, the links' words kept. */
std::string plainText(const std::string &text);

/** Ways into the help: contents from the companion CNT, the rest from the HLP. */
struct Navigation {
    /** A contents heading (topic -1) or a link to a topic. Depth starts at 1. */
    struct Entry {
        int depth = 1;
        std::string label;
        int topic = -1;
    };
    /** A keyword can point to several topics. */
    struct Keyword {
        std::string label;
        std::vector<int> topics;
    };
    std::vector<Entry> contents;
    std::vector<Keyword> keywords;
    std::map<uint32_t, int> contexts; ///< Topics by the numbers a program asks for them by (HELP_CONTEXT).
    int contentsTopic = -1;           ///< The topic that's the contents, if the file says.
};

/** Topics in file order. Optionally the ways into them. */
Error readHelp(const std::vector<uint8_t> &file, std::vector<Topic> &out, Navigation *navigation = nullptr,
               std::string_view contents = {});

/** A picture (`|bm<n>`: the help compiler's own form of a bitmap), as RGBA. */
struct Picture {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> rgba;
};
/** The numbered picture entries in a .hlp file, in numeric order. */
Error listPictures(const std::vector<uint8_t> &file, std::vector<int> &out);
/** Draws a Windows metafile over a picture of the size it's to have, all white. */
using DrawMetafile = std::function<Error(std::span<const uint8_t> metafile, Picture &picture)>;
/**
 * Picture `number` of a .hlp file (the `<n>` of `|bm<n>`).
 * @param draw For metafiles that are more than one whole bitmap, which fail without it
 *             (image::drawHelpMetafile is one).
 */
Error readPicture(const std::vector<uint8_t> &file, int number, Picture &out, const DrawMetafile &draw = {});

/**
 * The pieces, for tests: the help compiler's LZ77, and its numbers that
 * take one or two bytes (two or four for the longs) as their lowest bit says.
 */
std::vector<uint8_t> decompressLz77(const uint8_t *data, size_t size);
/**
 * Its run-length packing: a byte with the top bit set, that many (less the
 * bit) bytes as they are; else the next byte that many times.
 */
std::vector<uint8_t> unpackRuns(const uint8_t *data, size_t size);

} // namespace reluva::winhelp
