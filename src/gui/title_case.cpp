// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/title_case.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <vector>

namespace reluva::labels {

namespace {

constexpr std::array<std::string_view, 22> kSmall = {"a",  "an",  "the",  "and",  "but",  "or",  "nor", "for",
                                                     "so", "yet", "as",   "at",   "by",   "of",  "to",  "via",
                                                     "vs", "per", "from", "into", "onto", "with"};
// Particles that are also adverbs: "Back Up Saves", "Turn off".
constexpr std::array<std::string_view, 6> kEither = {"up", "off", "on", "in", "out", "over"};
// Names written in lowercase, kept as they are.
constexpr std::array<std::string_view, 2> kNames = {"ctest", "ctest's"};
// After these a hyphenated word goes on in lowercase ("Re-arm").
constexpr std::array<std::string_view, 9> kPrefixes = {"re", "pre", "non", "co", "anti", "multi", "sub", "un", "self"};

constexpr std::string_view kEdge = "()[]\"'.,:;!?";
constexpr std::string_view kTrailing = ")]\"'.,:;!?";
constexpr std::string_view kLeading = "(\"'";

bool isLetter(char c) {
    return std::isalpha(static_cast<unsigned char>(c)) != 0;
}

std::string lower(std::string_view s) {
    std::string out(s);
    for (char &c : out)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

std::string_view strip(std::string_view s, std::string_view chars) {
    while (!s.empty() && chars.find(s.front()) != std::string_view::npos)
        s.remove_prefix(1);
    while (!s.empty() && chars.find(s.back()) != std::string_view::npos)
        s.remove_suffix(1);
    return s;
}

// A word the rule is about, not a name with marks, a number or code.
bool checked(std::string_view word) {
    const std::string_view core = strip(word, kEdge);
    if (core.empty() || static_cast<unsigned char>(core[0]) >= 0x80 || !isLetter(core[0]))
        return false;
    return std::all_of(core.begin(), core.end(), [](char c) {
        return (static_cast<unsigned char>(c) < 0x80 && isLetter(c)) || c == '\'' || c == '-';
    });
}

template<size_t N>
bool among(const std::array<std::string_view, N> &list, const std::string &word) {
    return std::find(list.begin(), list.end(), word) != list.end();
}

std::string hyphenated(std::string word) {
    size_t from = 0;
    for (size_t at = word.find('-'); at != std::string::npos; from = at + 1, at = word.find('-', from))
        if (at + 1 < word.size() && isLetter(word[at + 1]) && !among(kPrefixes, lower(word.substr(from, at - from))))
            word[at + 1] = char(std::toupper(static_cast<unsigned char>(word[at + 1])));
    return word;
}

} // namespace

std::string titleCase(std::string_view label) {
    std::vector<std::string> words;
    size_t from = 0;
    for (size_t at = label.find(' ');; from = at + 1, at = label.find(' ', from)) {
        words.emplace_back(label.substr(from, at == std::string_view::npos ? std::string_view::npos : at - from));
        if (at == std::string_view::npos)
            break;
    }
    std::vector<size_t> real;
    for (size_t i = 0; i < words.size(); ++i)
        if (checked(words[i]))
            real.push_back(i);
    for (size_t n = 0; n < real.size(); ++n) {
        std::string &word = words[real[n]];
        size_t lead = 0;
        while (lead < word.size() && kLeading.find(word[lead]) != std::string_view::npos)
            ++lead;
        std::string_view core = std::string_view(word).substr(lead);
        while (!core.empty() && kTrailing.find(core.back()) != std::string_view::npos)
            core.remove_suffix(1);
        const std::string bare = lower(core);
        const bool starts = real[n] == 0 ||
                            (real[n] > 0 && !words[real[n] - 1].empty() && words[real[n] - 1].back() == ':') ||
                            lead > 0;
        const bool ends = n + 1 == real.size();
        if (among(kNames, bare))
            continue;
        if (among(kSmall, bare) && !starts && !ends) {
            word[lead] = char(std::tolower(static_cast<unsigned char>(word[lead])));
        } else if (among(kEither, bare) && !starts && !ends) {
            continue;
        } else {
            word[lead] = char(std::toupper(static_cast<unsigned char>(word[lead])));
            word = word.substr(0, lead) + hyphenated(word.substr(lead));
        }
    }
    std::string out;
    for (size_t i = 0; i < words.size(); ++i)
        out += (i ? " " : "") + words[i];
    return out;
}

} // namespace reluva::labels
