// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/text.h"

#include <algorithm>
#include <cstddef>

namespace reluva::keen::vorticons {

namespace {

constexpr char kEnd = 0x1a;
constexpr char kLineEnd = 0x1f; // one that stays; a carriage return alone only wraps
constexpr char kReturn = '\r';
constexpr char kHighlight = '~';

// The text as one line to a paragraph, each still ending in a carriage
// return and another character (0xb364).
std::string joinLines(std::span<const uint8_t> text) {
    std::string joined;
    const auto at = [&](size_t i) { return i < text.size() ? char(text[i]) : kEnd; };
    for (size_t i = 0; at(i) != kEnd; ++i) {
        if (at(i) == kLineEnd) {
            joined += kReturn;
        } else if (at(i) != kReturn) {
            joined += at(i);
        } else if (at(i + 2) != kReturn) {
            joined += ' ';
            ++i;
        } else {
            for (; at(i) == kReturn; i += 2)
                joined.append({kReturn, at(i + 1)});
            --i;
        }
    }
    return joined;
}

} // namespace

size_t textSize(std::span<const uint8_t> data) {
    const auto end = std::find(data.begin(), data.end(), uint8_t(kEnd));
    return end == data.end() ? 0 : size_t(end - data.begin()) + 1;
}

std::vector<TextLine> layOutText(std::span<const uint8_t> text, int columns) {
    const std::string joined = joinLines(text);
    const size_t width = size_t(std::max(columns, 1));
    std::vector<TextLine> lines;
    const auto add = [&](size_t from, size_t to) {
        TextLine &line = lines.emplace_back();
        line.highlight = from < to && joined[from] == kHighlight;
        line.text = joined.substr(from + (line.highlight ? 1 : 0), to - from - (line.highlight ? 1 : 0));
    };
    size_t start = 0;
    while (true) {
        // As the game does it (0xb4df): a line's end is looked for in the
        // width alone, so one just past it is broken at a space before.
        const size_t stop = std::min(joined.size(), start + width);
        const size_t end = joined.find(kReturn, start);
        if (end < stop) {
            add(start, end);
            start = end + 2;
        } else if (stop == joined.size() && stop < start + width) {
            add(start, stop);
            return lines;
        } else {
            size_t space = stop;
            while (space > start && (space == joined.size() || joined[space] != ' '))
                --space;
            add(start, space > start ? space : stop);
            start = space > start ? space + 1 : stop;
        }
        if (start > joined.size())
            return lines;
    }
}

} // namespace reluva::keen::vorticons
