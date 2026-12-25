// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Puzzles page: a game's four puzzles, and whether they're marked as
// played.
//   Left/Right: the game   PageUp/PageDown: ten games at a time
//   Home/End: the first and last

#include "engines/wof/pages/pages.h"

#include "common/events.h"
#include "graphics/draw.h"

#include <algorithm>

namespace reluva::wof {

namespace {

class PuzzlePage : public Page {
public:
    PuzzlePage(Surface &screen, const GameData &data) : _screen(screen), _data(data) {
        for (int game = 0; game < _data.puzzles.games(); ++game)
            _used += _data.puzzles.used(game);
    }

    void activate(uint64_t /*nowMs*/) override { draw(); }

    void handleKey(uint32_t key, uint64_t /*nowMs*/) override {
        const int last = _data.puzzles.games() - 1;
        switch (key) {
        case key::kLeft:
            _game = std::max(0, _game - 1);
            break;
        case key::kRight:
            _game = std::min(last, _game + 1);
            break;
        case key::kPageUp:
            _game = std::max(0, _game - 10);
            break;
        case key::kPageDown:
            _game = std::min(last, _game + 10);
            break;
        case key::kHome:
            _game = 0;
            break;
        case key::kEnd:
            _game = last;
            break;
        default:
            return;
        }
        draw();
    }

    std::string title() const override { return "Wheel of Fortune: Puzzles, Game " + std::to_string(_game); }

private:
    void draw() {
        draw::fill(_screen, kBlack);
        drawText(_screen, 0, 0, "Game " + std::to_string(_game), kYellow);
        drawText(_screen, 10, 0, _data.puzzles.used(_game) ? "played" : "not played");
        drawText(_screen, 0, 24,
                 std::to_string(_data.puzzles.games()) + " games, " + std::to_string(_used) + " played");
        for (int i = 0; i < Puzzles::kInGame; ++i) {
            Puzzle puzzle;
            _data.puzzles.read(_game * Puzzles::kInGame + i, _data.program.rowKeys, puzzle);
            const int column = i % 2 * 20 + 1;
            const int row = i / 2 * 11 + 3;
            drawText(_screen, column, row, i < kRounds ? "Round " + std::to_string(i + 1) : "Bonus Round");
            drawText(_screen, column, row + 1, _data.program.categories[size_t(puzzle.category)], kRed);
            for (int line = 0; line < kBoardRows; ++line)
                drawText(_screen, column, row + 3 + line, puzzle.rows[size_t(line)], kYellow);
        }
    }

    Surface &_screen;
    const GameData &_data;
    int _game = 0;
    int _used = 0;
};

} // namespace

std::unique_ptr<Page> makePuzzlePage(Surface &screen, const GameData &data) {
    return std::make_unique<PuzzlePage>(screen, data);
}

} // namespace reluva::wof
