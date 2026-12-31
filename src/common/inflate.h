// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva {

/**
 * Inflates one raw deflate stream (RFC 1951, no zlib or gzip header) from
 * the start of `data`, whatever size it comes to: for streams laid end to
 * end with nothing to say where each ends, as in a Wise installer.
 * (inflateRaw, in zip.h, is for a stream whose size is known.)
 * @param consumed The bytes of `data` it took, up to the end of the byte
 *        its last bit is in: where the next stream starts.
 * @return An error on damaged data, or past `maxSize` bytes out.
 */
Error inflateStream(const uint8_t *data, size_t dataSize, std::vector<uint8_t> &out, size_t &consumed,
                    size_t maxSize = size_t(1) << 31);

/**
 * The same, but adding to what `out` holds, which the stream may copy
 * from: for data cut into streams that go on from each other. `maxSize`
 * counts what was there.
 */
Error inflateMore(const uint8_t *data, size_t dataSize, std::vector<uint8_t> &out, size_t &consumed,
                  size_t maxSize = size_t(1) << 31);

/**
 * A gzip file (RFC 1952) read from start to end, unpacked only as far as
 * it's asked for: for one too large to unpack at once. Its checksum isn't
 * checked, nor a second file after the first read.
 */
class GzipReader {
public:
    /** Fails if it isn't one. */
    Error open(std::vector<uint8_t> data);
    /** The next `count` bytes; fails, with those there are, if it ends or is damaged before. */
    Error read(size_t count, std::vector<uint8_t> &out);

private:
    std::vector<uint8_t> _data;
    size_t _pos = 0;
    uint32_t _bits = 0; // the byte before _pos, and how many of its bits are left
    int _bitCount = 0;
    std::vector<uint8_t> _out;
    size_t _taken = 0; // of _out
    bool _ended = false;
};

} // namespace reluva
