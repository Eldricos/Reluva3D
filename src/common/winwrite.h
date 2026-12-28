// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Windows Write's documents (.wri), the readmes of Windows 3.1's time:
// their text, how it's formatted, and their pictures. See
// docs/common/winwrite.md. Lengths are in twips, 1440 to the inch.

#include "common/types.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::winwrite {

/** A font by name, with the kind of face Windows is to use without it. */
struct Font {
    /** Windows' families (FF_ROMAN and so on). */
    enum class Family { kAny, kRoman, kSwiss, kModern, kScript, kDecorative };
    std::string name;
    Family family = Family::kAny;
};

/** Text of one look. */
struct Run {
    // UTF-8, tabs among it; kPageBreak where the writer began a new page.
    std::string text;
    int font = 0; // an index into Document::fonts, which may not have it
    int halfPoints = 24;
    int raised = 0; // half points above the line, or below if negative
    bool bold = false;
    bool italic = false;
    bool underline = false;
};
/** In a run's text: a new page starts here. */
constexpr char kPageBreak = '\f';

/** A picture as the document holds it. */
struct Picture {
    /** What `data` is; kUnknown for a kind that isn't read. */
    enum class Kind { kUnknown, kMetafile, kDib };
    Kind kind = Kind::kUnknown;
    std::vector<uint8_t> data; // a metafile, or a bitmap from its BITMAPINFOHEADER on
    int width = 0;             // as shown
    int height = 0;
};

/** A paragraph: text, or one picture. */
struct Paragraph {
    /** Where it's printed: headers and footers on every page. */
    enum class Place { kBody, kHeader, kFooter };
    /** How its lines sit between the indents. */
    enum class Align { kLeft, kCentre, kRight, kBoth };
    Place place = Place::kBody;
    Align align = Align::kLeft;
    int leftIndent = 0;
    int rightIndent = 0;
    int firstIndent = 0; // the first line's, on top of the left one
    int lineSpacing = 240;
    std::vector<Run> runs;
    bool isPicture = false;
    Picture picture;
};

/** A document, its paragraphs in order. */
struct Document {
    std::vector<Font> fonts;
    std::vector<Paragraph> paragraphs;
    int textWidth = 8640;
};

/** Whether it's Write's, by its first bytes: Word for DOS's files have the same ones but for a page count. */
bool isWriteFile(std::span<const uint8_t> file);

/** Reads a document. Fails if it isn't one, or is cut short. */
Error readDocument(std::span<const uint8_t> file, Document &out);

} // namespace reluva::winwrite
