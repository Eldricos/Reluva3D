// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/formats/vis.h"

#include <algorithm>
#include <cctype>

namespace reluva::odyssey {

namespace {

bool sameName(std::string_view a, std::string_view b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](unsigned char x, unsigned char y) {
               return std::tolower(x) == std::tolower(y);
           });
}

std::string_view firstWord(std::string_view line) {
    size_t start = 0;
    while (start < line.size() && (line[start] == ' ' || line[start] == '\t'))
        ++start;
    size_t end = start;
    while (end < line.size() && line[end] != ' ' && line[end] != '\t')
        ++end;
    return line.substr(start, end - start);
}

} // namespace

Visibility::Visibility(std::string_view text) {
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find_first_of("\r\n", at);
        if (end == std::string_view::npos)
            end = text.size();
        const std::string_view line = text.substr(at, end - at);
        at = end;
        while (at < text.size() && (text[at] == '\r' || text[at] == '\n'))
            ++at;
        const std::string_view name = firstWord(line);
        if (name.empty())
            continue;
        if (line[0] == ' ' || line[0] == '\t') {
            if (!rooms.empty())
                rooms.back().sees.emplace_back(name);
        } else {
            rooms.push_back({std::string(name), {}});
        }
    }
}

const std::vector<std::string> *Visibility::seenFrom(std::string_view room) const {
    for (const Room &r : rooms)
        if (sameName(r.name, room))
            return &r.sees;
    return nullptr;
}

} // namespace reluva::odyssey
