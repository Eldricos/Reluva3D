// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/terraglyph/formats/strings.h"

#include "common/text.h"

#include <cstdlib>
#include <vector>

namespace reluva::terraglyph {

namespace {

// A message's lines, each trimmed, without the empty ones at either end.
std::string finish(const std::string &body) {
    std::vector<std::string> lines;
    for (const std::string &line : text::split(body, '\n'))
        lines.push_back(text::trim(line));
    size_t first = 0;
    size_t last = lines.size();
    while (first < last && lines[first].empty())
        first++;
    while (last > first && lines[last - 1].empty())
        last--;
    std::string out;
    for (size_t i = first; i < last; i++) {
        if (i > first)
            out += '\n';
        out += lines[i];
    }
    return out;
}

} // namespace

std::map<int, std::string> parseLanguageFile(const std::string &text) {
    std::map<int, std::string> out;
    int number = -1; // before the first message, text belongs to none
    std::string body;
    std::string declaration;
    bool inDeclaration = false;
    bool inComment = false;
    for (char c : text) {
        if (c == '\r')
            continue;
        if (inComment) {
            if (c != '\n')
                continue;
            inComment = false;
        } else if (c == '^') {
            inComment = true;
            continue;
        }
        if (inDeclaration) {
            if (c == ']') {
                inDeclaration = false;
                number = std::atoi(text::trim(declaration).c_str());
                body.clear();
            } else {
                declaration += c;
            }
        } else if (c == '[') {
            if (number >= 0)
                out[number] = finish(body);
            inDeclaration = true;
            declaration.clear();
        } else {
            body += c;
        }
    }
    if (number >= 0 && !inDeclaration)
        out[number] = finish(body);
    return out;
}

} // namespace reluva::terraglyph
