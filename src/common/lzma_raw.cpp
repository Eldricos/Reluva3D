// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/lzma_raw.h"

#include <lzma.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <memory>
#include <string>

namespace reluva {

Error decodeLzma(LzmaKind kind, const uint8_t *data, size_t size, size_t limit, LzmaEnd end,
                 std::vector<uint8_t> &out) {
    const size_t properties = kind == LzmaKind::kLzma1 ? 5 : 1;
    if (size < properties)
        return Error::fail("Damaged LZMA data");
    lzma_filter filters[2] = {{kind == LzmaKind::kLzma1 ? LZMA_FILTER_LZMA1 : LZMA_FILTER_LZMA2, nullptr},
                              {LZMA_VLI_UNKNOWN, nullptr}};
    if (lzma_properties_decode(&filters[0], nullptr, data, properties) != LZMA_OK)
        return Error::fail("Damaged LZMA data");
    lzma_stream stream = LZMA_STREAM_INIT;
    const lzma_ret started = lzma_raw_decoder(&stream, filters);
    free(filters[0].options); // NOLINT(cppcoreguidelines-no-malloc): liblzma allocated it with malloc
    if (started != LZMA_OK)
        return Error::fail("Can't unpack LZMA data");
    std::unique_ptr<lzma_stream, void (*)(lzma_stream *)> ending(&stream, lzma_end);
    std::vector<uint8_t> result;
    std::array<uint8_t, 64 * 1024> chunk{};
    stream.next_in = data + properties;
    stream.avail_in = size - properties;
    for (;;) {
        size_t room = chunk.size();
        if (end == LzmaEnd::kLimit) {
            if (result.size() == limit)
                break;
            room = std::min(room, limit - result.size());
        }
        stream.next_out = chunk.data();
        stream.avail_out = room;
        const lzma_ret got = lzma_code(&stream, LZMA_RUN);
        result.insert(result.end(), chunk.data(), stream.next_out);
        if (end == LzmaEnd::kMarker && result.size() > limit)
            return Error::fail("LZMA data comes to more than " + std::to_string(limit) + " bytes");
        if (got == LZMA_STREAM_END)
            break;
        // Out of input, liblzma says so itself (LZMA_BUF_ERROR): the end
        // of the data, where there's no marker to wait for.
        if (got == LZMA_BUF_ERROR && end == LzmaEnd::kLimit && stream.avail_in == 0)
            break;
        if (got != LZMA_OK)
            return Error::fail("Damaged LZMA data");
    }
    out = std::move(result);
    return Error::success();
}

} // namespace reluva
