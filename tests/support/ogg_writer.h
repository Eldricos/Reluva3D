// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <vector>

namespace reluva::test {

using Packet = std::vector<uint8_t>;

/**
 * Adds packets to an Ogg file, on as many pages as they take: 255 lacing
 * values a page, the position -1 on one where no packet ends. The numbers
 * of the stream, the page and its check are left 0: no decoder here reads
 * them.
 * @param flags 2 for a stream's first page, 4 for its last.
 */
inline void addPages(std::vector<uint8_t> &ogg, const std::vector<Packet> &packets, int64_t position, int flags = 0) {
    std::vector<uint8_t> body;
    std::vector<uint8_t> lacing;
    for (const Packet &p : packets) {
        body.insert(body.end(), p.begin(), p.end());
        lacing.insert(lacing.end(), p.size() / 255, uint8_t(255));
        lacing.push_back(uint8_t(p.size() % 255));
    }
    long at = 0;
    for (size_t i = 0; i < lacing.size(); i += 255) {
        const auto from = lacing.begin() + long(i);
        const auto to = lacing.begin() + long(std::min(i + 255, lacing.size()));
        const bool ends = std::any_of(from, to, [](uint8_t v) { return v < 255; });
        const bool goesOn = i > 0 && lacing[i - 1] == 255;
        ogg.insert(ogg.end(), {'O', 'g', 'g', 'S', 0, uint8_t(flags | (goesOn ? 1 : 0))});
        for (int byte = 0; byte < 8; ++byte)
            ogg.push_back(uint8_t(uint64_t(ends ? position : -1) >> (8 * byte)));
        ogg.insert(ogg.end(), 12, uint8_t(0));
        ogg.push_back(uint8_t(to - from));
        ogg.insert(ogg.end(), from, to);
        const long size = std::accumulate(from, to, 0L);
        ogg.insert(ogg.end(), body.begin() + at, body.begin() + at + size);
        at += size;
    }
}

} // namespace reluva::test
