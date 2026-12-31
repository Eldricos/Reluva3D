// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::legochess {

/** A square's name from its number, which counts along the ranks from a8: "e4" for 36. */
std::string squareName(size_t square);

/** One of the tutorial's puzzles (docs/engines/legochess/formats/cdf.md). */
struct Puzzle {
    static constexpr uint8_t kNoSquare = 0xff;

    /** What the player is asked. */
    enum class Kind : uint8_t {
        kUnused,   // an empty place in the file, but for one
        kOnePiece, // to click squares, for the piece on `x`, `y`
        kAnyPiece, // to choose a piece, then its square
    };
    /** For one piece, what clicking each square does. */
    struct Answers {
        uint8_t x = 0; // the piece's file, from a
        uint8_t y = 0; // its rank, from the top (8)
        /** By square: 0 is right; anything else is the number of what's said (puzzleHint()). */
        std::array<uint8_t, 64> squares{};

        /** How many squares are right. */
        size_t right() const;
    };

    std::array<uint8_t, 64> board{}; // by square: 0, or a piece as pieceLetter() has it
    Kind kind = Kind::kUnused;
    bool black = false; // the piece to move is red's or black's
    uint8_t x = kNoSquare;
    uint8_t y = kNoSquare;
    std::vector<Answers> answers;

    /** A piece's letter as chess has it, capital for white, or '.' for none. */
    static char pieceLetter(uint8_t piece);
};

/** Reads a .cdf's 128 puzzles, which must take the whole file. */
Error parsePuzzles(const std::vector<uint8_t> &data, std::vector<Puzzle> &out);

/** What a wrong answer has said: the start of its sounds' names ("PM_Back"), or null for a number without one. */
const char *puzzleHint(uint8_t number);

/** RCBOOK.BOK: the opening moves the computer knows, as a tree (docs/engines/legochess/formats/bok.md). */
struct OpeningBook {
    static constexpr uint16_t kNone = 0xffff;

    struct Move {
        uint8_t from = 0;
        uint8_t to = 0;
        int16_t score = 0;
        uint16_t replies = 0; // how many moves come after it, at any depth
        uint16_t reply = kNone;
        uint16_t next = kNone; // the next move to choose from instead of it

        /** "e2e4". */
        std::string name() const { return squareName(from) + squareName(to); }
    };
    std::vector<Move> moves; // the first is the first of white's

    /** Reads the file, checking that its moves are one tree. */
    Error parse(const std::vector<uint8_t> &data);
};

/** One game of a .lcs file: ten places, in the last two of which the program keeps none (docs/engines/legochess/formats/lcs.md). */
struct SavedGame {
    /** One move played. */
    struct Move {
        uint8_t from = 0;
        uint8_t to = 0;
        uint8_t taken = 0; // 12 for none
    };

    bool used = false;
    std::string name;
    std::vector<Move> moves;
};

/** Reads a .lcs's places; those never used are there, with `used` false. */
Error parseSavedGames(const std::vector<uint8_t> &data, std::vector<SavedGame> &out);

} // namespace reluva::legochess
