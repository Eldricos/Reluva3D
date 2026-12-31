// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's boards: the tutorial's puzzles, and the opening book.

#include "common/log.h"
#include "engines/legochess/pages/viewers.h"
#include "graphics/font.h"

#include <algorithm>
#include <array>

namespace reluva::legochess {

using namespace page;

namespace {

constexpr int kSquare = 60;
constexpr int kBoardX = kListW + 30;
constexpr int kBoardY = 40;
constexpr Color kRight = {90, 170, 90};

// A board of piece letters, capitals white's, with the squares marked in `marks` coloured.
void drawBoard(Surface &s, const std::array<char, 64> &pieces, const std::array<bool, 64> &marks) {
    for (int i = 0; i < 64; i++) {
        const int x = kBoardX + i % 8 * kSquare;
        const int y = kBoardY + i / 8 * kSquare;
        const Color shade = (i % 8 + i / 8) % 2 ? Color{110, 95, 80} : Color{170, 155, 130};
        fillRect(s, x, y, kSquare, kSquare, marks[size_t(i)] ? kRight : shade);
        const char piece = pieces[size_t(i)];
        if (piece == '.')
            continue;
        const bool white = piece >= 'A' && piece <= 'Z';
        const std::string letter(1, white ? piece : char(piece - 'a' + 'A'));
        font::drawText(s, x + 18, y + 16, letter, white ? Color{255, 255, 255} : Color{20, 20, 20}, 4);
    }
    for (int i = 0; i < 8; i++) {
        font::drawText(s, kBoardX - 14, kBoardY + i * kSquare + 26, std::string(1, char('8' - i)), kDim);
        font::drawText(s, kBoardX + i * kSquare + 27, kBoardY + 8 * kSquare + 4, std::string(1, char('a' + i)), kDim);
    }
}

} // namespace

PuzzlePage::PuzzlePage(Surface &screen, const GameData &data) : _screen(screen) {
    for (const std::string &name : data.names()) {
        if (endingOf(name) != ".cdf")
            continue;
        std::vector<uint8_t> bytes;
        std::vector<Puzzle> puzzles;
        Error e = data.read(name, bytes);
        if (!e)
            e = parsePuzzles(bytes, puzzles);
        log::warnIfFailed(e, "a file of puzzles isn't shown");
        for (size_t i = 0; !e && i < puzzles.size(); i++)
            if (puzzles[i].kind != Puzzle::Kind::kUnused) {
                _puzzles.push_back(puzzles[i]);
                _labels.push_back(name + "  " + std::to_string(i));
            }
    }
}

void PuzzlePage::handleEvent(const Event &ev) {
    if (ev.type != EventType::kKeyDown)
        return;
    const size_t next = step(_current, _puzzles.size(), ev.key);
    const size_t answers = _puzzles[_current].answers.size();
    if (next != _current) {
        _current = next;
        _answers = 0;
    } else if (answers && ev.key == key::kRight) {
        _answers = (_answers + 1) % answers;
    } else if (answers && ev.key == key::kLeft) {
        _answers = (_answers + answers - 1) % answers;
    }
    redraw();
}

void PuzzlePage::redraw() {
    fillRect(_screen, 0, 0, _screen.w, _screen.h, kBackground);
    const Puzzle &puzzle = _puzzles[_current];
    std::array<char, 64> pieces{};
    std::array<bool, 64> marks{};
    for (size_t i = 0; i < 64; i++)
        pieces[i] = Puzzle::pieceLetter(puzzle.board[i]);
    std::string title = _labels[_current];
    std::string text;
    if (_answers < puzzle.answers.size()) {
        const Puzzle::Answers &answers = puzzle.answers[_answers];
        title += puzzle.kind == Puzzle::Kind::kOnePiece ? ": the piece on " : ": any piece; for the one on ";
        title += squareName(size_t(answers.y) * 8 + answers.x) + ", " + std::to_string(answers.right()) + " right";
        std::array<bool, 256> met{};
        for (const uint8_t number : answers.squares)
            if (number && !met[number]) {
                met[number] = true;
                if (const char *hint = puzzleHint(number))
                    text += std::string(text.empty() ? "" : ", ") + hint;
            }
        for (size_t i = 0; i < 64; i++)
            marks[i] = answers.squares[i] == 0;
    }
    font::drawText(_screen, 4, 3, title, kText);
    drawList(_screen, _labels, _current);
    drawBoard(_screen, pieces, marks);
    font::drawText(_screen, kBoardX, kBoardY + 8 * kSquare + 24, text.empty() ? "" : "Wrong: " + text, kDim);
    drawKeys(_screen, "Up/Down: puzzle  Left/Right: the piece moved");
}

BookPage::BookPage(Surface &screen, const GameData &data) : _screen(screen) {
    std::vector<uint8_t> bytes;
    Error e = data.read("RCBOOK.BOK", bytes);
    if (!e)
        e = _book.parse(bytes);
    if (e)
        _book.moves.clear();
    log::warnIfFailed(e, "the opening book isn't shown");
}

std::vector<uint16_t> BookPage::choices() const {
    std::vector<uint16_t> out;
    uint16_t at = _made.empty() ? uint16_t(0) : _book.moves[_made.back()].reply;
    for (; at != OpeningBook::kNone; at = _book.moves[at].next)
        out.push_back(at);
    return out;
}

void BookPage::handleEvent(const Event &ev) {
    if (ev.type != EventType::kKeyDown)
        return;
    const std::vector<uint16_t> from = choices();
    if (ev.key == key::kRight && _current < from.size()) {
        _made.push_back(from[_current]);
        _current = 0;
    } else if (ev.key == key::kLeft && !_made.empty()) {
        const uint16_t last = _made.back();
        _made.pop_back();
        const std::vector<uint16_t> before = choices();
        _current = size_t(std::find(before.begin(), before.end(), last) - before.begin());
    } else {
        _current = step(_current, from.size(), ev.key);
    }
    redraw();
}

void BookPage::redraw() {
    fillRect(_screen, 0, 0, _screen.w, _screen.h, kBackground);
    std::array<char, 64> pieces{};
    pieces.fill('.');
    const std::string back = "rnbqkbnr";
    for (size_t file = 0; file < 8; file++) {
        pieces[file] = back[file];
        pieces[8 + file] = 'p';
        pieces[48 + file] = 'P';
        pieces[56 + file] = char(back[file] - 'a' + 'A');
    }
    std::string title = "RCBOOK.BOK: " + std::to_string(_book.moves.size()) + " moves. ";
    const auto move = [&](size_t from, size_t to) {
        pieces[to] = pieces[from];
        pieces[from] = '.';
    };
    for (const uint16_t index : _made) {
        const OpeningBook::Move &m = _book.moves[index];
        title += " " + m.name();
        const bool pawn = pieces[m.from] == 'P' || pieces[m.from] == 'p';
        const bool king = pieces[m.from] == 'K' || pieces[m.from] == 'k';
        // The pawn taken in passing, and castling's rook, aren't in the move.
        if (pawn && m.from % 8 != m.to % 8 && pieces[m.to] == '.')
            pieces[size_t(m.from / 8 * 8 + m.to % 8)] = '.';
        if (king && m.to == m.from + 2)
            move(size_t(m.to) + 1, size_t(m.to) - 1);
        if (king && m.to + 2 == m.from)
            move(size_t(m.to) - 2, size_t(m.to) + 1);
        move(m.from, m.to);
    }
    const std::vector<uint16_t> from = choices();
    std::vector<std::string> rows;
    std::array<bool, 64> marks{};
    for (const uint16_t index : from) {
        const OpeningBook::Move &m = _book.moves[index];
        rows.push_back(m.name() + "  score " + std::to_string(m.score) + ", " + std::to_string(m.replies) +
                       " moves after it");
    }
    if (_current < from.size()) {
        marks[_book.moves[from[_current]].from] = true;
        marks[_book.moves[from[_current]].to] = true;
    }
    font::drawText(_screen, 4, 3, title, kText);
    drawList(_screen, rows, _current);
    drawBoard(_screen, pieces, marks);
    drawKeys(_screen, "Up/Down: move  Right: make it  Left: take the last back");
}

} // namespace reluva::legochess
