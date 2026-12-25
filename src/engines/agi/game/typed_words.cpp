// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/agi/game/typed_words.h"

#include <cctype>

namespace reluva::agi {

namespace {

constexpr uint16_t kAnyWord = 1;
constexpr uint16_t kAnyToEnd = 9999;
constexpr size_t kMostWords = 10;

// In lower case, with one space between words and none around them
// (0x199b; the characters at 0xc5f and 0xc6d in agidata.ovl).
std::string tidied(std::string_view line) {
    constexpr std::string_view kBetweenWords = " ,.?!();:[]{}";
    constexpr std::string_view kLeftOut = "'`-\"";
    std::string out;
    for (const char character : line) {
        if (kLeftOut.find(character) != std::string_view::npos)
            continue;
        if (kBetweenWords.find(character) == std::string_view::npos)
            out += char(std::tolower(uint8_t(character)));
        else if (!out.empty() && out.back() != ' ')
            out += ' ';
    }
    if (!out.empty() && out.back() == ' ')
        out.pop_back();
    return out;
}

// The longest of the words known that the line has next; some are of more than one word.
const Word *longestAt(std::string_view line, const std::vector<Word> &known) {
    const Word *found = nullptr;
    for (const Word &word : known) {
        const size_t length = word.text.size();
        if (line.substr(0, length) == word.text && (line.size() == length || line[length] == ' ') &&
            (!found || length > found->text.size()))
            found = &word;
    }
    return found;
}

} // namespace

TypedWords findWords(std::string_view line, const std::vector<Word> &known) {
    TypedWords out;
    const std::string text = tidied(line);
    std::string_view left = text;
    while (!left.empty() && out.texts.size() < kMostWords) {
        const Word *const word = longestAt(left, known);
        const std::string_view next = left.substr(0, word ? word->text.size() : left.find(' '));
        // Words of group 0 say nothing, nor these two where they aren't known.
        const bool counts = word ? word->group != 0 : next != "a" && next != "i";
        if (counts) {
            out.texts.emplace_back(next);
            out.groups.push_back(word ? word->group : uint16_t(0));
        }
        if (counts && !word) {
            out.unknown = int(out.texts.size());
            break;
        }
        left.remove_prefix(next.size() < left.size() ? next.size() + 1 : next.size());
    }
    return out;
}

// 0x95c
bool said(const TypedWords &typed, const std::vector<uint16_t> &groups) {
    size_t at = 0;
    for (const uint16_t group : groups) {
        if (group == kAnyToEnd)
            return true;
        if (at == typed.groups.size() || (group != kAnyWord && group != typed.groups[at]))
            return false;
        ++at;
    }
    return at == typed.groups.size();
}

} // namespace reluva::agi
