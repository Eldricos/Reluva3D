// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// How episodes 4 and 5's graphics and audio files are packed. See
// docs/engines/keen/formats/galaxy-graphics.md.

#include "common/types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::keen::galaxy {

/** A file's dictionary, which the program holds: how each byte is spelt in bits. */
class Dictionary {
public:
    /** The bytes it takes. */
    static constexpr size_t kBytes = size_t(255) * 4;

    /** Reads one; fails if it could spell something endless. */
    Error load(std::span<const uint8_t> data);
    /**
     * Unpacks `size` bytes.
     * @return How many bytes of `packed` they took, or 0 if it ends first.
     */
    size_t unpack(std::span<const uint8_t> packed, size_t size, std::vector<uint8_t> &out) const;

private:
    /** Where a 0 and a 1 lead: under 256 to that byte, else to the node 256 less. */
    std::array<std::array<uint16_t, 2>, 255> _nodes{};
};

} // namespace reluva::keen::galaxy
