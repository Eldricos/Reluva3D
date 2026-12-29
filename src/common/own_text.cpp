// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/own_text.h"

#include <algorithm>

namespace reluva {

std::string ownTextFile(const std::vector<std::string_view> &lines) {
    std::string out;
    for (const std::string_view line : lines)
        out += std::string(line) + "\r\n";
    return out;
}

std::map<std::string, std::string, std::less<>> readOwnText(std::string_view file) {
    std::map<std::string, std::string, std::less<>> out;
    while (!file.empty()) {
        const size_t end = std::min(file.find('\n'), file.size());
        std::string_view line = file.substr(0, end);
        file.remove_prefix(std::min(end + 1, file.size()));
        if (!line.empty() && line.back() == '\r')
            line.remove_suffix(1);
        if (const size_t tab = line.find('\t'); tab != std::string_view::npos)
            out[std::string(line.substr(0, tab))] = std::string(line.substr(tab + 1));
    }
    return out;
}

std::string fillOwnText(const std::vector<std::string_view> &lines,
                        const std::map<TranslationKey, std::string> &applied, size_t *filled) {
    std::string out;
    size_t count = 0;
    for (const std::string_view line : lines) {
        out += line;
        const auto found = applied.find({std::string(kOwnTextFile), std::string(line), ""});
        if (found != applied.end() && ownTextFits(found->second)) {
            out += "\t" + found->second;
            ++count;
        }
        out += "\r\n";
    }
    if (filled)
        *filled = count;
    return out;
}

bool ownTextFits(std::string_view words) {
    return words.find_first_of("\t\r\n") == std::string_view::npos;
}

} // namespace reluva
