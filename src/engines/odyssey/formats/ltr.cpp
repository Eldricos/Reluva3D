// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/formats/ltr.h"

#include "common/bytes.h"

#include <cstring>

namespace reluva::odyssey {

Error LetterTable::read(const std::vector<uint8_t> &bytes) {
    _letters = 0;
    _values.clear();
    if (bytes.size() < 9 || std::memcmp(bytes.data(), "LTR V1.0", 8) != 0)
        return Error::fail("not an LTR V1.0 file");
    const size_t n = bytes[8];
    const size_t count = 3 * n + 3 * n * n + 3 * n * n * n;
    if (bytes.size() < 9 + 4 * count)
        return Error::fail("the LTR file is cut short");
    _values.resize(count);
    for (size_t i = 0; i < count; ++i) {
        const uint32_t bits = readLE32(bytes.data() + 9 + 4 * i);
        std::memcpy(&_values[i], &bits, 4);
    }
    _letters = int(n);
    return Error::success();
}

const float *LetterTable::single(Place p) const {
    return _values.data() + size_t(p) * size_t(_letters);
}

const float *LetterTable::after(int a, Place p) const {
    const size_t n = size_t(_letters);
    return _values.data() + 3 * n + (size_t(a) * 3 + size_t(p)) * n;
}

const float *LetterTable::after(int a, int b, Place p) const {
    const size_t n = size_t(_letters);
    return _values.data() + 3 * n + 3 * n * n + ((size_t(a) * n + size_t(b)) * 3 + size_t(p)) * n;
}

} // namespace reluva::odyssey
