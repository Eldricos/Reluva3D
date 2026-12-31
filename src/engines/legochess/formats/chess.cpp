// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The chess itself: docs/engines/legochess/formats/cdf.md, bok.md and lcs.md.

#include "engines/legochess/formats/chess.h"

#include "engines/legochess/formats/fields.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace reluva::legochess {

namespace {

// The program's own table (0x47c258), by number.
constexpr const char *kHints[] = {"Correct",
                                  "PM_Sideways",
                                  "PM_Back",
                                  "PM_Diag",
                                  "PM_2Squares",
                                  "PM_Crowded",
                                  "PM_BadMove",
                                  "PC_Forwards",
                                  "PC_ForwardsTake",
                                  "PC_DiagMove",
                                  "NM_TooNear",
                                  "NM_Nearly",
                                  "NM_Crowded",
                                  "NM_BadMove",
                                  "NC_Nearly",
                                  "NC_NoTake",
                                  "RM_Diag",
                                  "RM_Crowded",
                                  "RM_Blocked",
                                  "RM_BadMove",
                                  "RC_NoTake",
                                  "BM_Axial",
                                  "BM_Crowded",
                                  "BM_Blocked",
                                  "BM_BadMove",
                                  "BC_NoTake",
                                  "QM_Crowded",
                                  "QM_Blocked",
                                  "QM_BadMove",
                                  "QC_NoTake",
                                  "KM_Crowded",
                                  "KM_ToPCheck",
                                  "KM_ToRCheck",
                                  "KM_ToNCheck",
                                  "KM_ToBCheck",
                                  "KM_ToQCheck",
                                  "KM_BadMove",
                                  "KC_NoTake",
                                  "KC_ToCheck",
                                  "Esc_WrongSide",
                                  "Esc_NoPiece",
                                  "Esc_ToPCheck",
                                  "Esc_ToNCheck",
                                  "Esc_ToBCheck",
                                  "Esc_ToQCheck",
                                  "Esc_ToKCheck",
                                  "Esc_StillCheck",
                                  "Esc_BadMove",
                                  "Chk_WrongSide",
                                  "Chk_NoPiece",
                                  "Chk_NoCheck",
                                  "Chk_BadMove",
                                  "Mate_WrongSide",
                                  "Mate_NoPiece",
                                  "Mate_NoMate",
                                  "Mate_BadMove",
                                  "Mate_PCheck",
                                  "Mate_RCheck",
                                  "Mate_NCheck",
                                  "Mate_BCheck",
                                  "Mate_QCheck",
                                  "Mate_KCheck",
                                  "Place_Wrong",
                                  "Place_WrongSide",
                                  "Place_Crowded",
                                  "EP_NotJustDoubleMove",
                                  "EP_NormTake",
                                  "Promote_NoPromote",
                                  "Castle_BadMove",
                                  "Castle_NoCastle",
                                  "Castle_Queenside",
                                  "Castle_KingSide",
                                  "Fork_NoFork",
                                  "Fork_BadMove",
                                  "Pin_NoPin",
                                  "Pin_BadMove",
                                  "Pos_WrongFile",
                                  "Pos_WrongRank",
                                  "Pos_AllWrong",
                                  "Move_WrongPiece",
                                  "Move_WrongMove",
                                  "KCheck_NoCheck",
                                  "KCheck_BadMove",
                                  "Stalemate1_NoStalemate",
                                  "Stalemate1_BadMove",
                                  "Stalemate2_BadMove",
                                  "Gain1_QxN_",
                                  "Gain1_RxB_",
                                  "Gain1_QxB_",
                                  "Gain1_NoCapture",
                                  "Gain1_NoMove",
                                  "Gain2_QxN_",
                                  "Gain2_NxP_",
                                  "Gain2_BxP_",
                                  "Gain1_NoMove",
                                  "Gain2_NoMove",
                                  "Gain1_RxN_",
                                  "Gain2_QxR_",
                                  "Gain1_NoCapture",
                                  "Gain1_BadMove",
                                  "Gain2_NoCapture",
                                  "Gain2_BadMove",
                                  "PG_Lost",
                                  "PG_Won",
                                  "PG_Offer",
                                  "Correction",
                                  "Esc_ToRCheck"};

} // namespace

std::string squareName(size_t square) {
    return {char('a' + square % 8), char('8' - square / 8 % 8)};
}

size_t Puzzle::Answers::right() const {
    return size_t(std::count(squares.begin(), squares.end(), uint8_t(0)));
}

char Puzzle::pieceLetter(uint8_t piece) {
    constexpr char kLetters[] = ".PRNBKQ?.prnbkq?";
    return kLetters[piece & 15];
}

const char *puzzleHint(uint8_t number) {
    return number < std::size(kHints) ? kHints[number] : nullptr;
}

Error parsePuzzles(const std::vector<uint8_t> &data, std::vector<Puzzle> &out) {
    constexpr size_t kCount = 128;
    constexpr size_t kBoardSize = 32;
    out.clear();
    Fields f(data);
    size_t at = 0;
    for (size_t i = 0; i < kCount; i++) {
        Puzzle puzzle;
        for (size_t square = 0; square < puzzle.board.size(); square++)
            puzzle.board[square] = uint8_t(f.u8(at + square / 2) >> (square % 2 ? 0 : 4) & 15);
        at += kBoardSize;
        const uint8_t kind = f.u8(at);
        puzzle.black = f.u8(at + 1) != 0;
        puzzle.x = f.u8(at + 2);
        puzzle.y = f.u8(at + 3);
        const uint8_t count = f.u8(at + 4);
        at += 5;
        if (kind > uint8_t(Puzzle::Kind::kAnyPiece))
            return Error::fail("puzzle " + std::to_string(i) + " is of a kind that isn't known");
        puzzle.kind = Puzzle::Kind(kind);
        for (size_t a = 0; a < count; a++) {
            Puzzle::Answers answers;
            answers.x = f.u8(at);
            answers.y = f.u8(at + 1);
            for (size_t square = 0; square < answers.squares.size(); square++)
                answers.squares[square] = f.u8(at + 2 + square);
            at += 2 + answers.squares.size();
            puzzle.answers.push_back(answers);
        }
        if (f.failed())
            return Error::fail("the .cdf is cut short");
        out.push_back(std::move(puzzle));
    }
    return at == data.size() ? Error{} : Error::fail("the .cdf goes on after its last puzzle");
}

Error OpeningBook::parse(const std::vector<uint8_t> &data) {
    constexpr size_t kMoveSize = 10;
    moves.clear();
    if (data.size() % kMoveSize != 0 || data.size() / kMoveSize >= kNone)
        return Error::fail("not an opening book: its size isn't a number of moves");
    Fields f(data);
    for (size_t at = 0; at < data.size(); at += kMoveSize) {
        const Move move = {f.u8(at), f.u8(at + 1), int16_t(f.u16(at + 2)), f.u16(at + 4), f.u16(at + 6), f.u16(at + 8)};
        if (move.from >= 64 || move.to >= 64)
            return Error::fail("a move of the opening book is off the board");
        moves.push_back(move);
    }
    // Each move's reply and next come after it and are pointed to once: so
    // following either always ends.
    std::vector<bool> met(moves.size(), false);
    for (size_t i = 0; i < moves.size(); i++)
        for (const uint16_t to : {moves[i].reply, moves[i].next}) {
            if (to == kNone)
                continue;
            if (to <= i || to >= moves.size() || met[to])
                return Error::fail("the opening book's moves aren't a tree");
            met[to] = true;
        }
    return {};
}

Error parseSavedGames(const std::vector<uint8_t> &data, std::vector<SavedGame> &out) {
    constexpr size_t kPlaces = 10;
    constexpr size_t kPlaceSize = 0x4a94;
    constexpr size_t kNameSize = 40;
    constexpr size_t kMovesAt = 0x2a;
    constexpr size_t kMoveSize = 8;
    constexpr size_t kMostMoves = 2048;
    constexpr size_t kCountAt = 0x402c;
    constexpr size_t kUsedAt = 0x4030;
    out.clear();
    if (data.size() != kPlaces * kPlaceSize)
        return Error::fail("not a file of saved games: its size isn't ten games'");
    Fields f(data);
    for (size_t place = 0; place < kPlaces; place++) {
        const size_t at = place * kPlaceSize;
        SavedGame game;
        game.name = f.text(at, kNameSize);
        const uint32_t count = f.u32(at + kCountAt);
        game.used = f.u32(at + kUsedAt) != 0xffffffff && count > 0;
        if (game.used && count > kMostMoves)
            return Error::fail("saved game " + std::to_string(place + 1) + " has more moves than it can hold");
        for (size_t i = 0; game.used && i < count; i++) {
            const size_t move = at + kMovesAt + i * kMoveSize;
            game.moves.push_back({f.u8(move), f.u8(move + 1), f.u8(move + 2)});
            if (game.moves.back().from >= 64 || game.moves.back().to >= 64)
                return Error::fail("saved game " + std::to_string(place + 1) + " has a move off the board");
        }
        out.push_back(std::move(game));
    }
    return {};
}

} // namespace reluva::legochess
