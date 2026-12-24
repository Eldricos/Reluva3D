// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/xwing/formats/rows.h"

#include "common/bytes.h"

namespace reluva::xwing {

bool readCodedRows(const uint8_t *data, size_t size, int w, int h, CodedRows &out, size_t &used) {
    constexpr uint8_t kEnd = 0x80;
    out.values.assign(size_t(w) * size_t(h), 0);
    out.drawn.assign(out.values.size(), false);
    size_t at = 0;
    for (size_t y = 0; y < size_t(h); ++y) {
        if (size - at < 4)
            return false;
        const size_t end = at + readLE32(data + at);
        if (end > size || end < at + 5)
            return false;
        at += 4;
        size_t x = 0;
        while (at < end && data[at] != kEnd) {
            const uint8_t code = data[at++];
            const bool literal = code > kEnd;
            const bool skip = !literal && code >= 0x40;
            const size_t n = literal ? code & 0x7f : code & 0x3f;
            if (x + n > size_t(w) || end - at < (literal ? n : skip ? 0U : 1U))
                return false;
            for (size_t i = 0; i < n && !skip; ++i) {
                const size_t to = y * size_t(w) + x + i;
                out.values[to] = data[literal ? at + i : at];
                out.drawn[to] = true;
            }
            at += literal ? n : skip ? 0U : 1U;
            x += n;
        }
        if (x != size_t(w) || at + 1 != end)
            return false;
        ++at;
    }
    used = at;
    return true;
}

} // namespace reluva::xwing
