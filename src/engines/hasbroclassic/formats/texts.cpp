// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/hasbroclassic/formats/texts.h"

#include "common/text.h"

#include <cstdio>

namespace reluva::hasbroclassic {

namespace {

// The program's own limits (0x55d3a7 to 0x55d3d5).
constexpr int kCharacters = 10;
constexpr int kExpressions = 12;

} // namespace

std::vector<std::string> readTextLines(std::string_view text) {
    std::vector<std::string> lines;
    for (std::string &line : text::split(text, '\n')) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.starts_with('~'))
            break;
        lines.push_back(std::move(line));
    }
    return lines;
}

std::vector<CharacterSound> readCharacterSounds(std::string_view text) {
    std::vector<CharacterSound> out;
    for (const std::string &line : readTextLines(text)) {
        CharacterSound s;
        if (std::sscanf(line.c_str(), "%d,%d,%d", &s.character, &s.expression, &s.sound) == 3 && s.character >= 1 &&
            s.character <= kCharacters && s.expression >= 1 && s.expression <= kExpressions && s.sound >= 1)
            out.push_back(s);
    }
    return out;
}

} // namespace reluva::hasbroclassic
