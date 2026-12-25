// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace reluva::familyfeud {

/** What a player might type for an answer: each of its wordings in capitals, without the pattern's marks. */
inline std::vector<std::string> wordings(const std::string &pattern) {
    std::vector<std::string> all(1);
    for (const char c : pattern) {
        if (c == '~')
            all.emplace_back();
        else if (c >= 'a' && c <= 'z') // stands for any letter
            all.back() += 'E';
        else if (c != '+' && (c != ' ' || !all.back().empty()))
            all.back() += c;
    }
    return all;
}

/** Every way to slip once: a letter left out, typed twice, or changed over with the next. */
inline std::vector<std::string> misspellings(const std::string &text) {
    std::vector<std::string> all;
    for (size_t i = 0; i < text.size(); ++i) {
        all.push_back(text.substr(0, i) + text.substr(i + 1));
        all.push_back(text.substr(0, i) + text.substr(i, 1) + text.substr(i));
        if (i + 1 < text.size() && text[i] != text[i + 1]) {
            all.push_back(text);
            std::swap(all.back()[i], all.back()[i + 1]);
        }
    }
    return all;
}

} // namespace reluva::familyfeud
