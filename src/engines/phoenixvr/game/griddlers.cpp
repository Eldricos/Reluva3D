// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/game/griddlers.h"

#include "common/bytes.h"
#include "common/pe.h"

#include <algorithm>
#include <cstring>

namespace reluva::phoenixvr {

namespace {

// The row pointers' table in game.exe, as an address in its image.
constexpr uint32_t kPatternTable = 0x47df14;

// A file offset for an address of the image, or -1.
int64_t offsetOf(const PeImage &pe, uint32_t address) {
    if (address < pe.imageBase)
        return -1;
    return pe.fileOffset(uint32_t(address - pe.imageBase));
}

} // namespace

Error Griddlers::readPattern(const std::vector<uint8_t> &exe) {
    PeImage pe;
    if (Error err = parsePe(exe, pe))
        return err;
    std::vector<std::string> rows;
    for (int r = 0; r < kRows; r++) {
        const int64_t at = offsetOf(pe, kPatternTable + uint32_t(4 * r));
        if (at < 0 || size_t(at) + 4 > exe.size())
            return Error::fail("no griddlers' table in game.exe");
        const int64_t text = offsetOf(pe, readLE32(exe.data() + at));
        if (text < 0 || size_t(text) + kColumns > exe.size())
            return Error::fail("a griddlers' row outside game.exe");
        std::string row(reinterpret_cast<const char *>(exe.data() + text), size_t(kColumns));
        // Another release would have something else there.
        if (row.find_first_not_of("# ") != std::string::npos || exe.size() <= size_t(text) + kColumns ||
            exe[size_t(text) + kColumns] != 0)
            return Error::fail("game.exe's griddlers' row " + std::to_string(r) + " isn't one");
        rows.push_back(std::move(row));
    }
    _pattern = std::move(rows);
    return Error::success();
}

void Griddlers::open() {
    _cells.fill(kEmpty);
    _before.fill(kEmpty);
    _dragMode = -1;
}

void Griddlers::set(int column, int row, int mode, uint8_t value, bool &changed) {
    // 0x41db20.
    if (column < 0 || column >= kColumns || row < 0 || row >= kRows)
        return;
    uint8_t &cell = _cells[size_t(row * kColumns + column)];
    uint8_t &before = _before[size_t(row * kColumns + column)];
    const uint8_t was = cell;
    if (mode == kUndo) {
        cell = before;
    } else if (cell != value) {
        before = cell;
        cell = value;
    }
    changed = changed || cell != was;
}

bool Griddlers::click(int mode, int x, int y, bool held, bool start) {
    const uint8_t value = mode == kMark ? kMarked : mode == kFill ? kFilled : kEmpty;
    _dragMode = mode;
    if (!held) {
        _dragMode = -1;
        return false;
    }
    // Divided as C divides, towards 0: the 9 pixels before the grid count as its first cells (0x41dc4c).
    const int column = (x - kLeft) / kCell;
    const int row = (y - kTop) / kCell;
    if (start) {
        _lastColumn = column;
        _lastRow = row;
    }
    bool changed = false;
    // The cells passed over since the last frame, along a row or a column; not on a slant (0x41dc8c).
    if (column == _lastColumn && row != _lastRow) {
        for (int r = _lastRow; r != row; r += row > _lastRow ? 1 : -1)
            set(column, r, mode, value, changed);
    } else if (row == _lastRow && column != _lastColumn) {
        for (int c = _lastColumn; c != column; c += column > _lastColumn ? 1 : -1)
            set(c, row, mode, value, changed);
    }
    set(column, row, mode, value, changed);
    _lastColumn = column;
    _lastRow = row;
    return changed;
}

bool Griddlers::solved() const {
    if (!hasPattern())
        return false;
    for (int r = 0; r < kRows; r++)
        for (int c = 0; c < kColumns; c++) {
            const uint8_t v = cell(c, r);
            if (v == kEmpty || (_pattern[size_t(r)][size_t(c)] == '#') != (v == kFilled))
                return false;
        }
    return true;
}

void Griddlers::cheat(const std::function<int()> &random) {
    if (!hasPattern())
        return;
    for (int r = 0; r < kRows; r++)
        for (int c = 0; c < kColumns; c++)
            if (random() % 100 > 60)
                _cells[size_t(r * kColumns + c)] = _pattern[size_t(r)][size_t(c)] == '#' ? kFilled : kMarked;
}

image::Image Griddlers::draw(const image::Image &marked, const image::Image &filled) const {
    image::Image out{kColumns * kCell, kRows * kCell,
                     std::vector<uint8_t>(size_t(kColumns * kCell) * size_t(kRows * kCell) * 4)};
    // A cell's last row reads past its piece: past the first, into the
    // second, made just after it and 16 bytes aligned; past the second,
    // into clear (pieces.tga, made by game.exe in the emulator).
    std::vector<uint8_t> heap = marked.rgba;
    heap.resize((heap.size() + 15) / 16 * 16);
    const size_t second = heap.size();
    heap.insert(heap.end(), filled.rgba.begin(), filled.rgba.end());
    heap.resize(heap.size() + size_t(kCell) * 4);
    for (int y = 0; y < out.h; y++)
        for (int x = 0; x < out.w; x++) {
            const uint8_t v = cell(x / kCell, y / kCell);
            if (v == kEmpty)
                continue;
            const image::Image &piece = v == kMarked ? marked : filled;
            // The game steps a piece's rows by its own width, but its cells by ten (0x41d8f0).
            const size_t at =
                (v == kMarked ? 0 : second) + (size_t(y % kCell) * size_t(piece.w) + size_t(x % kCell)) * 4;
            if (at + 4 <= heap.size())
                std::memcpy(out.pixel(x, y), heap.data() + at, 4);
        }
    return out;
}

} // namespace reluva::phoenixvr
