// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stacademy/formats/definitions.h"

#include <sstream>
#include <string_view>

namespace reluva::stacademy {

namespace {

constexpr std::string_view kBlank = " \t\r\n\x1a"; // DOS's end of file is after some

std::string trimmed(const std::string &text) {
    const size_t first = text.find_first_not_of(kBlank);
    if (first == std::string::npos)
        return {};
    return text.substr(first, text.find_last_not_of(kBlank) - first + 1);
}

template<typename Split>
std::vector<DefinitionLine> readLines(const uint8_t *data, size_t size, Split &&split) {
    std::vector<DefinitionLine> out;
    std::istringstream in(std::string(reinterpret_cast<const char *>(data), size));
    for (std::string line; std::getline(in, line);) {
        line = trimmed(line.substr(0, line.find('#')));
        if (line.empty())
            continue;
        std::vector<std::string> words = split(line);
        DefinitionLine definition;
        definition.key = words.front();
        definition.values.assign(words.begin() + 1, words.end());
        out.push_back(std::move(definition));
    }
    return out;
}

} // namespace

std::vector<DefinitionLine> readObjectDefinition(const uint8_t *data, size_t size) {
    return readLines(data, size, [](const std::string &line) {
        std::vector<std::string> words;
        for (size_t at = 0;;) {
            const size_t end = line.find(':', at);
            words.push_back(trimmed(line.substr(at, end - at)));
            if (end == std::string::npos)
                return words;
            at = end + 1;
        }
    });
}

std::vector<DefinitionLine> readScreenDefinition(const uint8_t *data, size_t size) {
    return readLines(data, size, [](const std::string &line) {
        std::vector<std::string> words;
        std::istringstream in(line);
        for (std::string word; in >> word;)
            words.push_back(word);
        return words;
    });
}

} // namespace reluva::stacademy
