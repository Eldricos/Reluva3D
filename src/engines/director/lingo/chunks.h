// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <string>

namespace reluva::director {

/** From one piece of a text to another, both counted from 1: a first of 0 is all of it, a last of 0 the first alone. */
struct ChunkRange {
    int first = 0;
    int last = 0;
};

/** What `char`, `word`, `item` and `line` take of a text together: lines first, then items, words and characters. */
struct ChunkExpression {
    ChunkRange chars;
    ChunkRange words;
    ChunkRange items;
    ChunkRange lines;
};

/** The piece of a text; empty if there's none. */
std::string takeChunk(const std::string &text, const ChunkExpression &what);
/** The text without the piece. */
std::string deleteChunk(const std::string &text, const ChunkExpression &what);

} // namespace reluva::director
