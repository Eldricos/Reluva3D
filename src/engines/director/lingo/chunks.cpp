// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/lingo/chunks.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <vector>

namespace reluva::director {

namespace {

/** A part of a text, by its places. */
struct Part {
    size_t from = 0;
    size_t to = 0;
};

std::vector<Part> split(const std::string &text, Part within, char separator) {
    std::vector<Part> parts;
    size_t from = within.from;
    for (size_t at = within.from; at < within.to; ++at) {
        if (text[at] != separator)
            continue;
        parts.push_back({from, at});
        from = at + 1;
    }
    parts.push_back({from, within.to});
    return parts;
}

std::vector<Part> wordsOf(const std::string &text, Part within) {
    const auto isSpace = [&](size_t at) { return std::isspace(static_cast<unsigned char>(text[at])) != 0; };
    std::vector<Part> parts;
    size_t at = within.from;
    while (at < within.to) {
        if (isSpace(at)) {
            ++at;
            continue;
        }
        const size_t from = at;
        while (at < within.to && !isSpace(at))
            ++at;
        parts.push_back({from, at});
    }
    return parts;
}

/** The first and last places of a range in `count` pieces; false if it has none of them. */
bool place(const ChunkRange &range, size_t count, size_t &first, size_t &last) {
    if (range.first < 0 || size_t(range.first) > count)
        return false;
    first = size_t(range.first);
    last = std::min(count, size_t(std::max(range.first, range.last)));
    return true;
}

Part narrowed(const std::vector<Part> &parts, const ChunkRange &range, Part within) {
    size_t first = 0;
    size_t last = 0;
    if (!place(range, parts.size(), first, last))
        return {within.to, within.to};
    return {parts[first - 1].from, parts[last - 1].to};
}

Part find(const std::string &text, const ChunkExpression &what) {
    Part part = {0, text.size()};
    if (what.lines.first != 0)
        part = narrowed(split(text, part, '\r'), what.lines, part);
    if (what.items.first != 0)
        part = narrowed(split(text, part, ','), what.items, part);
    if (what.words.first != 0)
        part = narrowed(wordsOf(text, part), what.words, part);
    if (what.chars.first != 0) {
        size_t first = 0;
        size_t last = 0;
        if (!place(what.chars, part.to - part.from, first, last))
            return {part.to, part.to};
        part = {part.from + first - 1, part.from + last};
    }
    return part;
}

} // namespace

std::string takeChunk(const std::string &text, const ChunkExpression &what) {
    const Part part = find(text, what);
    return text.substr(part.from, part.to - part.from);
}

std::string deleteChunk(const std::string &text, const ChunkExpression &what) {
    const Part part = find(text, what);
    return text.substr(0, part.from) + text.substr(part.to);
}

} // namespace reluva::director
