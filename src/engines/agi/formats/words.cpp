// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Reading the word list (docs/engines/agi/games/mumg/formats/words.md).

#include "engines/agi/formats/words.h"

#include "common/bytes.h"

#include <algorithm>

namespace reluva::agi {

namespace {

constexpr size_t kLetters = 26;
constexpr uint8_t kLastLetter = 0x80; // set in a word's last byte

Error readWord(std::span<const uint8_t> file, size_t &at, const std::string &previous, Word &out) {
    const Error cutShort = Error::fail("the word list is cut short");
    const size_t kept = file[at++];
    if (kept > previous.size())
        return Error::fail("a word begins with more letters than the one before it has");
    out.text = previous.substr(0, kept);
    uint8_t letter = 0;
    do {
        if (at >= file.size())
            return cutShort;
        letter = file[at++];
        // Every letter is stored upside down, bit by bit (0x1b56).
        out.text += char((letter & 0x7f) ^ 0x7f);
    } while (!(letter & kLastLetter));
    if (file.size() - at < 2)
        return cutShort;
    out.group = readBE16(&file[at]);
    at += 2;
    return Error::success();
}

} // namespace

Error parseWords(std::span<const uint8_t> file, std::vector<Word> &out, size_t *size) {
    out.clear();
    if (file.size() < kLetters * 2)
        return Error::fail("the word list is cut short");
    size_t end = kLetters * 2;
    for (size_t i = 0; i < kLetters; ++i) {
        size_t at = readBE16(&file[i * 2]);
        if (at == 0)
            continue;
        if (at >= file.size())
            return Error::fail("the word list is cut short");
        // A letter's words go on until one that keeps nothing of the one before.
        std::string previous;
        do {
            Word word;
            if (Error err = readWord(file, at, previous, word))
                return err;
            previous = word.text;
            out.push_back(std::move(word));
        } while (at < file.size() && file[at] != 0);
        end = std::max(end, std::min(at + 1, file.size()));
    }
    if (size)
        *size = end;
    return Error::success();
}

} // namespace reluva::agi
