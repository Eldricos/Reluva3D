// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/game/matcher.h"

#include <algorithm>
#include <string_view>

namespace reluva::familyfeud {

namespace {

constexpr char kOr = '~';     // parts two wordings of an answer
constexpr char kEnough = '+'; // starts the words that are enough by themselves

/** A character, with 0s after the last as C's texts have one. */
char at(std::string_view text, size_t i) {
    return i < text.size() ? text[i] : '\0';
}

bool endsWording(char c) {
    return c == kOr || c == kEnough || c == '\0';
}

bool isSmall(char c) {
    return c >= 'a' && c <= 'z';
}

/**
 * Whether a pattern fits what's typed, from any of its words on (0x80f2).
 * @param whole It has to fit to the end of what's typed, not only to its own.
 */
bool fits(std::string_view pattern, std::string_view typed, bool whole) {
    size_t word = 0; // where the typed answer's word starts that it's held against
    size_t p = 0;
    size_t t = 0;
    while (at(pattern, p)) {
        // A small letter is any letter, or the end.
        if (isSmall(pattern[p]) || pattern[p] == at(typed, t)) {
            ++p;
            ++t;
            if (endsWording(at(pattern, p)) && (!whole || !at(typed, t)))
                return true;
            continue;
        }
        t = word;
        while (at(pattern, p) && pattern[p] != kOr)
            ++p;
        if (at(pattern, p)) {
            // The next wording: if it says what's enough of it, only that.
            size_t end = ++p;
            while (!endsWording(at(pattern, end)))
                ++end;
            if (at(pattern, end) == kEnough)
                p = end + 1;
            continue;
        }
        while (at(typed, t) && typed[t] != ' ')
            ++t;
        while (at(typed, t) == ' ')
            ++t;
        word = t;
        if (at(typed, t))
            p = 0;
    }
    return false;
}

/** Whether the whole of what's typed has to fit this answer. */
bool wantsWhole(std::string_view pattern) {
    return at(pattern, 0) == ' ' && pattern.find(kEnough) == std::string_view::npos;
}

/** How an answer is held against what's typed as long as only letters are exchanged (0x7b53). */
bool fitsClosely(const std::string &pattern, std::string_view typed) {
    const size_t enough = pattern.find(kEnough);
    if (enough == std::string::npos)
        return wantsWhole(pattern) ? fits(std::string_view(pattern).substr(1), typed, true)
                                   : fits(pattern, typed, false);
    for (size_t from = 0; from < pattern.size();) {
        const size_t end = std::min(pattern.find(kOr, from), pattern.size());
        std::string wording = pattern.substr(from, end - from);
        std::erase(wording, kEnough);
        if (fits(wording, typed, false))
            return true;
        from = end + 1;
    }
    const size_t from = std::min(pattern.find_first_not_of(' ', enough + 1), pattern.size());
    return fits(std::string_view(pattern).substr(from), typed, false);
}

/** Takes a character out of a text; what's past its end stays where it is. */
void takeOut(std::string &text, size_t i) {
    for (; at(text, i); ++i)
        text[i] = at(text, i + 1);
}

void exchangePairs(std::string &typed, const std::string &swap) {
    for (size_t i = 0; at(typed, i); ++i)
        if (typed[i] == swap[0] && at(typed, i + 1) == swap[1]) {
            typed[i] = swap[2];
            typed[++i] = swap[3];
        }
}

void exchangeLetters(std::string &typed, const std::string &swap) {
    for (size_t i = 0; at(typed, i); ++i)
        if (typed[i] == swap[0])
            typed[i] = swap[1];
}

// Goes on past the one left of a pair, so of three alike two stay (0x7e80).
void undouble(std::string &text) {
    for (size_t i = 0; at(text, i); ++i)
        if (text[i] == at(text, i + 1))
            takeOut(text, i);
}

// Goes on past what moves up, so of two together the second stays (0x7ff1).
void dropMarks(std::string &text) {
    for (size_t i = 0; at(text, i); ++i) {
        const char c = text[i];
        const bool kept = isSmall(c) || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == kEnough || c == kOr;
        if (!kept)
            takeOut(text, i);
    }
}

} // namespace

// (0x7b04)
std::optional<size_t> Matcher::find(std::span<const Answer> answers, TypedLine &line) const {
    constexpr std::string_view kGoTo = "GO TO ";
    const size_t from = line.kept().starts_with(kGoTo) ? kGoTo.size() : 0;
    std::string typed = line.kept().substr(from);
    // Only the text comes back before each try, not what's past its end.
    const std::string original(typed.c_str(), std::min(typed.find('\0') + 1, typed.size()));
    const auto restore = [&] { typed.replace(0, original.size(), original); };
    const auto finish = [&](std::optional<size_t> found) {
        line.setKept(line.kept().substr(0, from) + typed);
        return found;
    };
    const auto firstOf = [&](auto &&fitting) -> std::optional<size_t> {
        for (size_t i = 0; i < answers.size(); ++i)
            if (fitting(answers[i].pattern))
                return i;
        return std::nullopt;
    };

    const auto closely = [&](const std::string &pattern) { return fitsClosely(pattern, typed); };
    if (const auto found = firstOf(closely))
        return finish(found);
    // The original looks at the last answer alone to tell whether it may respell.
    if (answers.empty() || wantsWhole(answers.back().pattern))
        return finish(std::nullopt);
    for (const std::string &swap : _pairSwaps) {
        restore();
        exchangePairs(typed, swap);
        if (const auto found = firstOf(closely))
            return finish(found);
    }
    for (const std::string &swap : _letterSwaps) {
        restore();
        exchangeLetters(typed, swap);
        if (const auto found = firstOf(closely))
            return finish(found);
    }

    restore();
    undouble(typed);
    const auto undoubled = [&](std::string pattern) {
        undouble(pattern);
        return fits(pattern.c_str(), typed, false);
    };
    if (const auto found = firstOf(undoubled))
        return finish(found);

    // The last letter swaps with the end, which drops it; one more swap then
    // brings in what's past the end.
    const auto swapped = [&](const std::string &pattern) {
        for (size_t i = 0; at(typed, i) && i + 1 < typed.size(); ++i) {
            restore();
            std::swap(typed[i], typed[i + 1]);
            if (fits(pattern, typed, false))
                return true;
        }
        return false;
    };
    if (const auto found = firstOf(swapped))
        return finish(found);

    restore();
    dropMarks(typed);
    const auto unmarked = [&](std::string pattern) {
        dropMarks(pattern);
        return fits(pattern.c_str(), typed, false);
    };
    const auto found = firstOf(unmarked);
    restore();
    return finish(found);
}

} // namespace reluva::familyfeud
