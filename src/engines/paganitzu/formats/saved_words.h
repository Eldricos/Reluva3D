// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::paganitzu {

/**
 * A saved game as a part's program writes it: its variables, two bytes
 * each, from the first on (docs/engines/paganitzu/formats/saves.md).
 */
class SavedWords {
public:
    /** So many words, all 0. */
    explicit SavedWords(size_t count) : _words(count) {}

    /** Fails, leaving the words as they were, unless the file holds as many. */
    Error read(std::span<const uint8_t> file);
    /** @param segment Where BASIC says the memory came from; the program puts it at its own address all the same. */
    std::vector<uint8_t> write(uint16_t segment) const;

    int get(size_t at) const { return _words.at(at); }
    void put(size_t at, int value) { _words.at(at) = int16_t(value); }

    /** A number as the programs keep it: a digit to a word, the ones first. */
    ///@{
    int digits(size_t at, int count) const;
    void putDigits(size_t at, int count, int number);
    ///@}
    /** A list, one word after another. */
    ///@{
    template<typename List>
    void getList(size_t at, List &out) const {
        for (auto &value : out)
            value = typename List::value_type(get(at++));
    }
    template<typename List>
    void putList(size_t at, const List &list) {
        for (const auto &value : list)
            put(at++, int(value));
    }
    ///@}

private:
    std::vector<int16_t> _words;
};

} // namespace reluva::paganitzu
