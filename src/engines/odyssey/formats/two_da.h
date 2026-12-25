// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::odyssey {

/**
 * A 2DA table, binary (`2DA V2.b`) or text (`2DA V2.0`), read as the game's
 * program reads one: docs/engines/odyssey/games/kotor/formats/2da.md.
 *
 * Every cell is text, an empty one "": whoever wants a number reads it from
 * the text.
 */
class TwoDA {
public:
    /**
     * Reads a table from its bytes, or from a file.
     * @return An error naming what doesn't read; the table is then left empty.
     */
    ///@{
    Error parse(const std::vector<uint8_t> &data);
    Error open(const std::filesystem::path &path);
    ///@}

    /** Whether it was the binary form. */
    bool binary() const { return _binary; }
    /**
     * Whether a binary table ends a label with a NUL where the others have
     * a tab, as 13 tables in the global archives do.
     */
    bool partedByNuls() const { return _partedByNuls; }

    /** The column labels, in order: lower case in the text form, as the program makes them. */
    const std::vector<std::string> &columns() const { return _columns; }
    /** How many rows it has. */
    size_t rows() const { return _rowLabels.size(); }
    /** A row's label: its number in most tables, a word in some; lower case in the text form. */
    const std::string &rowLabel(size_t row) const { return _rowLabels[row]; }

    /**
     * A column's index by its label, or a row's, case ignored as the
     * program ignores it (0x412f60, 0x413710); the first of a label that's
     * repeated.
     * @return -1 if it has none.
     */
    ///@{
    int columnIndex(std::string_view label) const;
    int rowIndex(std::string_view label) const;
    ///@}

    /**
     * A cell's text, by its column's index or label: "" for an empty cell,
     * and the table's default for a row or column it doesn't have. It points
     * into the table, so is good until the table is read again or goes.
     */
    ///@{
    std::string_view cell(size_t row, size_t column) const;
    std::string_view cell(size_t row, std::string_view column) const;
    ///@}

    /**
     * The value of the text form's `DEFAULT:` line, "" if it has none: what a
     * row or column the table doesn't have gives, and the cells a row leaves
     * out. The program looks for the line in a binary table too, so one whose
     * first column label is `DEFAULT` has the next label for its default.
     */
    const std::string &defaultValue() const { return _default; }

    /**
     * For a binary table: its strings' size as their field gives it, and the
     * bytes from there to the end. They're the same in every table of the
     * game's, and the program reads only the bytes.
     */
    ///@{
    size_t stringsField() const { return _stringsField; }
    size_t stringsBytes() const { return _stringsBytes; }
    ///@}

    /**
     * The bytes it holds for its cells: their text once, and each one's place
     * in it. A text row cut short holds nothing for the cells it leaves out.
     */
    size_t cellBytes() const;

private:
    // Where a cell's text lies in _text.
    struct Span {
        size_t at = 0;
        size_t size = 0;
    };

    Error parseTables(const uint8_t *data, size_t size);
    Error parseBinary(const uint8_t *data, size_t size, size_t p, size_t columns);
    Error parseText(const uint8_t *data, size_t size, size_t at, size_t left, size_t columns);
    void clear();

    bool _binary = false;
    bool _partedByNuls = false;
    std::vector<std::string> _columns;
    std::vector<std::string> _rowLabels;
    std::string _text;              // the binary form's strings, or the text form's bytes
    std::vector<Span> _cells;       // row by row; a text row's to its last word
    std::vector<size_t> _rowStarts; // each row's first cell in _cells, and after them the end
    std::string _default;
    size_t _stringsField = 0;
    size_t _stringsBytes = 0;
};

} // namespace reluva::odyssey
