// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/starfighter/formats/geometry.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace reluva::starfighter {

/**
 * How one part of a model moves (.ani, "ANI 2.0", or 1.1 in text;
 * docs/engines/starfighter/formats/ani.md). Times are in seconds.
 */
struct Animation {
    /** A stretch of it played by name. */
    struct Range {
        std::string name;
        float start = 0;
        float end = 0;
        bool startsItself = false;
        bool loops = false;
        bool linear = false;
    };
    struct VectorKey {
        float time = 0;
        Vector value;
    };
    struct TurnKey {
        float time = 0;
        /** From the key before to this one, by `angle` radians about `axis` (the parent's). */
        ///@{
        Vector axis;
        float angle = 0;
        ///@}
        Matrix turn; ///< at this key, from how the .mdl has the part
    };
    /** Lines of the game's script language, run at a time. */
    struct Script {
        float time = 0;
        std::string text;
    };

    std::vector<Range> ranges;
    std::vector<VectorKey> positions;
    std::vector<TurnKey> turns;
    std::vector<VectorKey> scales;
    std::vector<Script> scripts;

    /** The last key's time. */
    float length() const;
    /** The part's placement in its parent at `time`; `rest` is the .mdl's. */
    Placement at(float time, const Placement &rest) const;
};

/** Fails if it isn't one, is damaged, or has more after its end. */
Error readAnimation(std::span<const uint8_t> data, Animation &out);

} // namespace reluva::starfighter
