// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// Galaxy Angel's tables (docs/engines/ikusa/games/galaxyangel/formats/tables.md).

namespace reluva::ikusa::galaxyangel {

/** A table: sections of values, each found by a number or a name. Its text is given as UTF-8. */
struct Table {
    struct Value {
        bool named = false;
        uint32_t number = 0; ///< if it isn't named
        std::string name;
        std::string text;

        /** Its name, or its number. */
        std::string key() const { return named ? name : std::to_string(number); }
    };
    struct Section {
        std::string name;
        std::vector<Value> values; ///< by number, then those named, in the file's order

        /** A value's text; empty if there's none, as for one that's empty. */
        ///@{
        std::string text(uint32_t number) const;
        std::string text(std::string_view name) const;
        ///@}
    };
    std::vector<Section> sections; ///< in the file's order

    /** Null if there's none of that name. */
    const Section *find(std::string_view name) const;
};

/** Reads a table whole; fails if a name in it hasn't the hash it's filed under. */
Error readTable(const std::vector<uint8_t> &data, Table &out);

} // namespace reluva::ikusa::galaxyangel
