// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <vector>

namespace reluva::gamepp {

/**
 * Where a font's characters are in its pictures (.fnt), as
 * docs/engines/gamepp/formats/fnt.md describes. The pictures are textures
 * named after it, `_0_<name>.bmp` on.
 */
struct GameFont {
    static constexpr uint32_t kFirst = 32; ///< The first character it has, a space.
    static constexpr uint32_t kCount = 224;
    struct Character {
        int32_t picture = -1; ///< -1 for none: a space.
        uint32_t width = 0;   ///< 0 for a character it doesn't have.
        uint32_t x = 0;
        uint32_t y = 0;
    };
    uint32_t height = 0; ///< Of every character, in pixels.
    std::array<Character, kCount> characters{};
};

/** A list of named texts (.gtx), as docs/engines/gamepp/formats/gtx.md describes. */
struct GameText {
    struct Entry {
        std::string name;
        std::string text; ///< In Windows-1252.
        uint32_t id = 0;
    };
    std::vector<Entry> entries;
};

/** An object's info.pro: values by name, as docs/engines/gamepp/formats/pro.md describes. */
struct Properties {
    std::map<std::string, std::vector<std::string>> values;

    /** A property's first value as a number, or `otherwise`. */
    int32_t number(const std::string &name, int32_t otherwise) const;
};

/** Read a file; they fail, saying how, on one that doesn't fit together. */
///@{
Error readFont(std::span<const uint8_t> data, GameFont &out);
Error readText(std::span<const uint8_t> data, GameText &out);
Error readProperties(std::span<const uint8_t> data, Properties &out);
/** An enumset.pro: an enumeration's names and their numbers. */
Error readEnumeration(std::span<const uint8_t> data, std::map<int32_t, std::string> &out);
///@}

} // namespace reluva::gamepp
