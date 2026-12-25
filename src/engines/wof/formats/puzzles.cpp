// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/formats/puzzles.h"

#include "common/bytes.h"

#include <algorithm>
#include <cstddef>

namespace reluva::wof {

namespace {

constexpr size_t kMarks = 2;
constexpr size_t kMarkBytes = 32;
constexpr size_t kFirst = 200;
constexpr size_t kPuzzleBytes = size_t(kBoardRows) * kBoardColumns;

bool onBoard(char c) {
    return (c >= 'A' && c <= 'Z') || c == ' ' || c == '-' || c == '\'';
}

} // namespace

Error Puzzles::parse(std::vector<uint8_t> file) {
    if (file.size() < kFirst || file.size() != kFirst + kPuzzleBytes * readLE16(file.data()))
        return Error::fail("It doesn't hold as many puzzles as it says (cut short or damaged)");
    const int count = readLE16(file.data());
    if (count < kInGame || size_t(count / kInGame) > kMarkBytes * 8)
        return Error::fail("It holds " + std::to_string(count) +
                           " puzzles, too few or more than the game has marks for");
    _count = count;
    _bytes = std::move(file);
    return Error::success();
}

bool Puzzles::read(int index, const std::array<uint8_t, kBoardRows> &keys, Puzzle &out) const {
    if (index < 0 || index >= _count)
        return false;
    const uint8_t *from = &_bytes[kFirst + size_t(index) * kPuzzleBytes];
    Puzzle puzzle;
    for (size_t row = 0; row < puzzle.rows.size(); ++row)
        for (int column = 0; column < kBoardColumns; ++column)
            puzzle.rows[row] += char(*from++ ^ keys[row]);
    // The category stands in the first square, which is always empty.
    char &first = puzzle.rows[0][0];
    puzzle.category = first - 'A';
    first = ' ';
    if (puzzle.category < 0 || puzzle.category >= kCategories)
        return false;
    for (const std::string &row : puzzle.rows)
        if (!std::all_of(row.begin(), row.end(), onBoard))
            return false;
    out = std::move(puzzle);
    return true;
}

int Puzzles::firstDamaged(const std::array<uint8_t, kBoardRows> &keys) const {
    Puzzle puzzle;
    for (int i = 0; i < _count; ++i)
        if (!read(i, keys, puzzle))
            return i;
    return -1;
}

bool Puzzles::used(int game) const {
    return game >= 0 && game < games() && (_bytes[kMarks + size_t(game) / 8] >> (game % 8) & 1) != 0;
}

void Puzzles::setUsed(int game, bool used) {
    if (game < 0 || game >= games())
        return;
    uint8_t &marks = _bytes[kMarks + size_t(game) / 8];
    const int bit = 1 << (game % 8);
    marks = uint8_t(used ? marks | bit : marks & ~bit);
}

std::vector<uint8_t> Puzzles::marks() const {
    return {_bytes.begin(), _bytes.begin() + std::ptrdiff_t(kMarks + kMarkBytes)};
}

Error Puzzles::takeMarks(std::span<const uint8_t> marks) {
    if (marks.size() != kMarks + kMarkBytes)
        return Error::fail("It isn't a whole record of the puzzles played (cut short or damaged)");
    if (std::equal(marks.begin(), marks.begin() + kMarks, _bytes.begin()))
        std::copy(marks.begin(), marks.end(), _bytes.begin());
    return Error::success();
}

} // namespace reluva::wof
