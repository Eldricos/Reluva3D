// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "video/qtrle.h"

#include "common/bytes.h"

namespace reluva::qtrle {

Decoder::Decoder(int width, int height, int depth) : _bytes(depth == 32 ? 4 : 3) {
    _picture.create(width, height, PixelFormat::kRGBA32);
    if (_bytes == 3)
        for (size_t i = 3; i < _picture.pixels.size(); i += 4)
            _picture.pixels[i] = 255;
}

bool Decoder::decode(const uint8_t *data, uint32_t size) {
    if (size < 8)
        return true;
    const uint8_t *p = data + 6;
    const uint8_t *end = data + size;
    int line = 0;
    int last = _picture.h;
    if (readBE16(data + 4) & 8) {
        // Only some lines change: the first, and how many.
        if (size < 14)
            return false;
        line = readBE16(p);
        last = line + readBE16(p + 4);
        p += 8;
    }
    if (last > _picture.h)
        return false;
    const auto put = [&](uint8_t *out, const uint8_t *from) {
        if (_bytes == 4)
            out[3] = *from++;
        out[0] = from[0];
        out[1] = from[1];
        out[2] = from[2];
    };
    for (; line < last; ++line) {
        if (p >= end)
            return false;
        if (*p == 0)
            return true;
        int x = *p++ - 1; // the pixels to skip, and one
        for (;;) {
            if (p >= end)
                return false;
            const int code = int8_t(*p++);
            if (code == -1)
                break;
            if (code == 0) {
                if (p >= end)
                    return false;
                x += *p++ - 1;
                continue;
            }
            const int count = code < 0 ? -code : code;
            const int stored = code < 0 ? 1 : count;
            if (x < 0 || x + count > _picture.w || end - p < stored * _bytes)
                return false;
            uint8_t *out = _picture.row(line) + x * 4;
            for (int i = 0; i < count; ++i, out += 4)
                put(out, code < 0 ? p : p + i * _bytes);
            p += stored * _bytes;
            x += count;
        }
    }
    return true;
}

} // namespace reluva::qtrle
