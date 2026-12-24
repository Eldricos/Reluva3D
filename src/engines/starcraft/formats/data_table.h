// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::starcraft {

/**
 * One of the game's tables, a .dat file: one column after another, each a
 * number, or a few, for each row (docs/engines/starcraft/formats/dat.md).
 * The file doesn't say what columns it has; those here are the 1.05
 * patch's.
 */
class DataTable {
public:
    /** One of a table's columns. */
    struct Column {
        const char *name = nullptr; ///< None: what it holds isn't known.
        uint8_t bytes = 1;          ///< A number's.
        uint16_t rows = 0;
        uint16_t first = 0; ///< The first row it has: some columns are only for part of the table.
        uint8_t each = 1;   ///< Numbers to a row.
    };

    /** The tables there are: "units", "weapons" and so on. */
    static std::vector<std::string> kinds();

    /** Reads a table of that kind; fails if its size isn't the 1.05 patch's. */
    Error open(std::string_view kind, std::span<const uint8_t> data);

    size_t rows() const;
    std::span<const Column> columns() const { return _columns; }
    /** A number: 0 where the column doesn't have the row. */
    uint32_t value(size_t column, size_t row, size_t which = 0) const;
    /** The same for a column by its name; 0 if there's none. */
    uint32_t value(std::string_view column, size_t row) const;

private:
    std::span<const Column> _columns;
    std::vector<uint8_t> _data;
};

} // namespace reluva::starcraft
