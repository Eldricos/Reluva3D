// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <string>
#include <string_view>
#include <vector>

namespace reluva::starfighter {

/**
 * The text of the missions (.wrl) and computer pilots (.ai): named blocks
 * of fields, which can hold lists and more blocks
 * (docs/engines/starfighter/formats/wrl.md).
 */
struct Block {
    struct Field {
        std::string name;
        std::vector<std::string> words; ///< its value or values, quotes taken off
        std::vector<Block> blocks;      ///< and the blocks in it
    };
    std::string type;
    std::vector<Field> fields;

    /** The field of that name, in any case; null for none. */
    const Field *field(std::string_view name) const;
    /** Its first word; empty for none. */
    std::string word(std::string_view name) const;
    /** Its words as numbers. */
    std::vector<float> numbers(std::string_view name) const;
};

/** The file's blocks, in order. Fails with the line that isn't right. */
Error readBlocks(std::string_view text, std::vector<Block> &out);

} // namespace reluva::starfighter
