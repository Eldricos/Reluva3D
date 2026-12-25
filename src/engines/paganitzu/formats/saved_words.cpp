// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/formats/saved_words.h"

#include "common/bytes.h"
#include "engines/paganitzu/formats/bsave.h"

namespace reluva::paganitzu {

Error SavedWords::read(std::span<const uint8_t> file) {
    std::vector<uint8_t> data;
    if (Error err = readBsave(file, data))
        return err;
    if (data.size() != _words.size() * 2)
        return Error::fail("isn't a saved game of this part");
    for (size_t i = 0; i < _words.size(); ++i)
        _words[i] = int16_t(readLE16(&data[i * 2]));
    return Error::success();
}

std::vector<uint8_t> SavedWords::write(uint16_t segment) const {
    constexpr uint8_t kBsaveMark = 0xfd;
    constexpr uint16_t kOffset = 0x3618; // every part's first variable
    std::vector<uint8_t> file{kBsaveMark};
    const auto add16 = [&](uint16_t value) {
        file.push_back(uint8_t(value));
        file.push_back(uint8_t(value >> 8));
    };
    add16(segment);
    add16(kOffset);
    add16(uint16_t(_words.size() * 2));
    for (const int16_t word : _words)
        add16(uint16_t(word));
    return file;
}

int SavedWords::digits(size_t at, int count) const {
    int number = 0;
    for (int i = count; i-- > 0;)
        number = number * 10 + get(at + size_t(i));
    return number;
}

void SavedWords::putDigits(size_t at, int count, int number) {
    for (int i = 0; i < count; ++i, number /= 10)
        put(at + size_t(i), number % 10);
}

} // namespace reluva::paganitzu
