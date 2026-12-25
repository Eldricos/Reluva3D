// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Builds ucfb chunks for Zero's unit tests.

#include "common/stream.h"
#include "engines/zero/formats/ucfb.h"

#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace reluva::zero::testing {

using Data = std::vector<uint8_t>;

/** The parts one after another. */
inline Data join(std::initializer_list<Data> parts) {
    Data out;
    for (const Data &part : parts)
        out.insert(out.end(), part.begin(), part.end());
    return out;
}

/** A text and its 0. */
inline Data text(const std::string &s) {
    Data out(s.begin(), s.end());
    out.push_back(0);
    return out;
}

inline Data u16s(std::initializer_list<int> values) {
    Data out;
    for (const int v : values) {
        out.push_back(uint8_t(v));
        out.push_back(uint8_t(v >> 8));
    }
    return out;
}

inline Data u32s(std::initializer_list<uint32_t> values) {
    MemoryWriteStream out;
    for (const uint32_t v : values)
        out.writeUint32LE(v);
    return out.data();
}

inline Data floats(std::initializer_list<float> values) {
    Data out;
    for (const float v : values)
        out = join({out, u32s({std::bit_cast<uint32_t>(v)})});
    return out;
}

/** A chunk, padded to a multiple of 4. */
inline Data chunk(uint32_t kind, const Data &data) {
    Data out = join({u32s({kind, uint32_t(data.size())}), data});
    out.resize((out.size() + 3) & ~size_t(3));
    return out;
}

/** What a chunk built from `data` reads as; it lasts as long as `data`. */
inline UcfbChunk as(uint32_t kind, const Data &data) {
    return {kind, data.data(), data.size()};
}

using Settings = std::vector<std::pair<std::string, std::string>>;

/** A class's chunk, its properties given by name. */
inline Data classOf(uint32_t kind, const char *base, const char *name, const Settings &settings) {
    Data out = join({chunk(tag("BASE"), text(base)), chunk(tag("TYPE"), text(name))});
    for (const auto &[property, value] : settings)
        out = join({out, chunk(tag("PROP"), join({u32s({hashName(property)}), text(value)}))});
    return chunk(kind, out);
}

} // namespace reluva::zero::testing
