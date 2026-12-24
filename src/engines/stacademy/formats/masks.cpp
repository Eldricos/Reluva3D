// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stacademy/formats/masks.h"

#include "common/bytes.h"

namespace reluva::stacademy {

Error readMask(const uint8_t *data, size_t size, FilmMask &out) {
    out = {};
    constexpr size_t kHeader = 16;
    constexpr int kMaxSide = 1024; // more than the screen
    if (size < kHeader || readBE32(data) != tagBE('M', 'R', 'A', '0'))
        return Error::fail("not a film's masks");
    // Between: how long the frames are together, and the longest, for the game's buffers.
    out.w = readBE16(data + 12);
    out.h = readBE16(data + 14);
    if (!out.w || !out.h || out.w > kMaxSide || out.h > kMaxSide)
        return Error::fail("a film's masks of an unusable size");
    const Error cutShort = Error::fail("a film's masks cut short");
    for (size_t at = kHeader; at + 4 <= size;) {
        const size_t length = readBE32(data + at);
        at += 4;
        if (length > size - at)
            return cutShort;
        const size_t end = at + length;
        std::vector<uint8_t> frame;
        frame.reserve(size_t(out.w) * size_t(out.h));
        // Runs, each row's to its end (0x536ce0).
        for (int row = 0; row < out.h; ++row) {
            for (int x = 0; x < out.w;) {
                if (at + 2 > end)
                    return cutShort;
                const int code = readBE16(data + at);
                const int count = code & 0x3fff;
                at += 2;
                if (!count || count > out.w - x)
                    return Error::fail("a film's masks with a row that doesn't fit");
                x += count;
                if (code & 0x8000) {
                    frame.insert(frame.end(), size_t(count), 0);
                } else if (code & 0x4000) {
                    frame.insert(frame.end(), size_t(count), 255);
                } else {
                    const size_t stored = size_t(count + count % 2);
                    if (stored > end - at)
                        return cutShort;
                    frame.insert(frame.end(), data + at, data + at + count);
                    at += stored;
                }
            }
        }
        at = end;
        out.frames.push_back(std::move(frame));
    }
    return Error::success();
}

} // namespace reluva::stacademy
