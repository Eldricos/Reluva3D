// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/huffman.h"

#include "common/bytes.h"

namespace reluva::keen::galaxy {

namespace {

constexpr size_t kTop = 254; // the node every byte's bits start from
constexpr uint16_t kNode = 256;

} // namespace

Error Dictionary::load(std::span<const uint8_t> data) {
    if (data.size() < kBytes)
        return Error::fail("a dictionary is cut short");
    for (size_t node = 0; node < _nodes.size(); ++node)
        for (size_t bit = 0; bit < 2; ++bit) {
            const uint16_t to = readLE16(&data[node * 4 + bit * 2]);
            // Each leads to one made before it, so that no spelling goes round.
            if (to >= kNode + node)
                return Error::fail("a dictionary isn't where it should be");
            _nodes[node][bit] = to;
        }
    return Error::success();
}

size_t Dictionary::unpack(std::span<const uint8_t> packed, size_t size, std::vector<uint8_t> &out) const {
    out.clear();
    size_t node = kTop;
    for (size_t at = 0; at < packed.size() * 8; ++at) {
        if (out.size() == size)
            return (at + 7) / 8;
        const uint16_t to = _nodes[node][packed[at / 8] >> at % 8 & 1];
        if (to < kNode) {
            out.push_back(uint8_t(to));
            node = kTop;
        } else {
            node = size_t(to - kNode);
        }
    }
    return out.size() == size ? packed.size() : 0;
}

} // namespace reluva::keen::galaxy
