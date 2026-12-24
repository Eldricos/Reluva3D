// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/bytes.h"
#include "common/types.h"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::zero {

/**
 * The hash the files keep names as: FNV-1a with bit 0x20 set in each
 * character, so that capitals don't matter.
 */
constexpr uint32_t hashName(std::string_view name) {
    uint32_t hash = 0x811c9dc5;
    for (const char c : name)
        hash = (hash ^ uint32_t(uint8_t(c) | 0x20)) * 0x01000193;
    return hash;
}

/**
 * A chunk of a ucfb file (docs/engines/zero/games/swbf/formats/ucfb.md):
 * its bytes are the file's, and last as long as they do.
 */
struct UcfbChunk {
    uint32_t tag = 0; ///< Four letters, as tagLE() gives them, or a hashed name.
    const uint8_t *data = nullptr;
    size_t size = 0;

    /** The 32-bit value at `at`; 0 if it runs past the chunk's end. */
    uint32_t u32(size_t at) const { return at + 4 <= size ? readLE32(data + at) : 0; }
    /** The 32-bit float at `at`; 0 if it runs past the chunk's end. */
    float f32(size_t at) const { return std::bit_cast<float>(u32(at)); }
    /** The text from `at` to a NUL or the chunk's end. */
    std::string text(size_t at = 0) const;
};

/** A tag from its four letters. */
constexpr uint32_t tag(const char (&text)[5]) {
    return tagLE(text[0], text[1], text[2], text[3]);
}

/** A nested level's name, hashed: the first field of a "lvl_" chunk. */
inline uint32_t levelName(const UcfbChunk &level) {
    return level.u32(0);
}

/**
 * Whether a chunk's data is more chunks. That goes by its tag, and for a
 * few by what's around it.
 * @param parent The tag of the chunk it's in; 0 at a file's top level.
 */
bool holdsChunks(const UcfbChunk &chunk, uint32_t parent);

/**
 * A tag as text: the name whose hash it is, its four letters, or "0x" and
 * its number.
 */
std::string tagText(uint32_t tag);

/** The chunks of a file, or of a chunk that holds others, in order. */
class UcfbReader {
public:
    /** Of nothing. */
    UcfbReader() = default;
    /**
     * The chunks in `parent`: for a nested level, after its name and size;
     * for an animation's "BIN_", up to its two last bytes.
     */
    explicit UcfbReader(const UcfbChunk &parent);

    /**
     * The next chunk; false at the end, or where what's left isn't a whole
     * chunk (see err()).
     */
    bool next(UcfbChunk &out);
    /** The next chunk with this tag, skipping the others; false without one. */
    bool find(uint32_t tag, UcfbChunk &out);
    /** Whether it stopped before the end, at a chunk cut short or running past it. */
    bool err() const { return _err; }

private:
    const uint8_t *_data = nullptr;
    size_t _size = 0;
    size_t _pos = 0;
    bool _err = false;
};

/** The first chunk with this tag in `parent`; false without one. */
bool findChunk(const UcfbChunk &parent, uint32_t tag, UcfbChunk &out);

/**
 * The top-level chunks of a file.
 * @param data The whole file, which must outlive what's read from it.
 */
Error openUcfb(const std::vector<uint8_t> &data, UcfbReader &out);

} // namespace reluva::zero
