// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/kotor/names.h"

#include "common/fs.h"
#include "common/random.h"

#include <cctype>

namespace reluva::odyssey::kotor {

namespace {

using Place = LetterTable::Place;

// The program's rand() scaled to 0 to 1 (0x756a00 holds 1 / 32767).
float draw(std::mt19937 &random) {
    return float(random::below(random, 32768)) * (1.0f / 32767.0f);
}

// The first letter whose running total is above `r`, or -1 if none is.
int letterFor(const float *row, int n, float r) {
    for (int i = 0; i < n; ++i)
        if (r < row[i])
            return i;
    return -1;
}

// The last two of a letter's numbers are ' and -; the rest a to z
// (0x709db9).
char letterOf(int i) {
    return i == 26 ? '\'' : i == 27 ? '-' : char('a' + i);
}

int numberOf(char c) {
    return c == '\'' ? 26 : c == '-' ? 27 : c - 'a';
}

// One try at a name, or "" if it can't be ended.
std::string tryName(const LetterTable &t, std::mt19937 &random, int longest) {
    const int n = t.letters();
    int a = -1;
    int b = -1;
    int c = -1;
    // Any of the first three letters that can't be had starts them again;
    // the bound is Reluva's, for a table that never gives three.
    for (int tries = 0; tries < 10000 && c < 0; ++tries) {
        a = letterFor(t.single(Place::kStart), n, draw(random));
        if (a < 0)
            continue;
        b = letterFor(t.after(a, Place::kStart), n, draw(random));
        if (b < 0)
            continue;
        c = letterFor(t.after(a, b, Place::kStart), n, draw(random));
    }
    if (c < 0)
        return {};
    std::string name{letterOf(a), letterOf(b), letterOf(c)};
    // The last two letters, whose row gives the next.
    a = b;
    b = c;
    for (;;) {
        const float r = draw(random);
        const int len = int(name.size());
        // It may end once a draw of 0 to 11 is no more than its length, or
        // must at one short of the longest (0x709e3e to 0x709e64).
        if (int(random::below(random, 12)) <= len || (longest > 0 && len == longest - 1)) {
            const int last = letterFor(t.after(a, b, Place::kEnd), n, r);
            if (last < 0)
                return {};
            name += letterOf(last);
            return name;
        }
        const int next = letterFor(t.after(a, b, Place::kMiddle), n, r);
        if (next >= 0) {
            name += letterOf(next);
            a = b;
            b = next;
        } else if (len > 3) {
            // Nothing follows: the last letter is taken off, and the two
            // before it give the next (0x709f97 to 0x70a018).
            name.pop_back();
            a = numberOf(name[name.size() - 2]);
            b = numberOf(name.back());
        } else {
            return {};
        }
    }
}

} // namespace

std::string makeName(const LetterTable &letters, std::mt19937 &random, const std::vector<std::string> &filter,
                     int longest) {
    if (letters.letters() < 28)
        return {};
    for (;;) {
        std::string name;
        for (int tries = 0; tries < 5 && name.empty(); ++tries)
            name = tryName(letters, random, longest);
        if (name.empty())
            return name;
        name[0] = char(std::toupper(uint8_t(name[0])));
        bool filtered = false;
        for (const std::string &word : filter)
            filtered = filtered || fs::toLower(word) == fs::toLower(name);
        if (!filtered)
            return name;
    }
}

} // namespace reluva::odyssey::kotor
