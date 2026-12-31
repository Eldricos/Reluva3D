// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Lip-sync, a LIP file (docs/engines/odyssey/games/kotor/formats/lip.md):
// a voice line's length and the mouth shapes through it.

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::odyssey {

/** A mouth shape from a time on: visemes.2da's, 0 to 15. */
struct LipKey {
    float time = 0; ///< Seconds from the line's start
    uint8_t shape = 0;
};

/** A voice line's mouth shapes. */
class LipSync {
public:
    /** Reads a LIP file; Error, and none kept, for a bad signature, size or shape. */
    Error read(const uint8_t *data, size_t size);

    float length() const { return _length; }
    const std::vector<LipKey> &keys() const { return _keys; }

    /** Where the mouth is at a time: between two shapes, `blend` of the way from the first to the second. */
    struct Mouth {
        uint8_t from = 0;
        uint8_t to = 0;
        float blend = 0; ///< 0 to 1
    };
    /** The mouth `seconds` into the line; shape 0, silence, before and after its keys and with none. */
    Mouth at(float seconds) const;

private:
    float _length = 0;
    std::vector<LipKey> _keys;
};

} // namespace reluva::odyssey
