// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/ucfb.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::zero {

/**
 * A setting, from a chunk of them (sky_, fx__, prp_, load...): a name,
 * hashed, its values, and the settings within it
 * (docs/engines/zero/games/swbf/formats/config.md).
 */
struct ConfigItem {
    uint32_t name = 0;
    std::vector<uint32_t> values; ///< Floats' bits, or where texts are.
    UcfbChunk texts;              ///< What the texts' places count from.
    std::vector<ConfigItem> items;

    /** A value as a number; 0 without it. */
    float number(size_t i) const { return i < values.size() ? std::bit_cast<float>(values[i]) : 0; }
    /** A value as a text; empty without it. */
    std::string text(size_t i) const { return i < values.size() ? texts.text(values[i]) : std::string(); }
    /** The first setting within it with this name; null without one. */
    const ConfigItem *find(std::string_view wanted) const;
};

/** Reads the settings in a chunk of them; `out`'s own name is the chunk's, hashed. */
Error readConfig(const UcfbChunk &chunk, ConfigItem &out);

} // namespace reluva::zero
