// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/familyfeud/game_data.h"

#include <cstddef>
#include <cstdint>
#include <string>

namespace reluva::familyfeud {

/** The game's colours, by their index in kPalette. */
enum class Ink : uint8_t { kBlack, kGreen, kRed, kYellow };

/**
 * The game's screen, and all that's drawn on it, at the original's places
 * (docs/engines/familyfeud/systems/screens.md). Families, their members and
 * the places on the board are counted from 0. What's drawn off the screen's
 * edges is left out.
 */
class Screen {
public:
    /**
     * @param data Has to outlive it.
     * @param mono For a screen without colours, as the original's `mono`: other covers, and names in black.
     */
    Screen(const GameData &data, bool mono);

    /** What's on it: CLUT8, in kPalette. */
    const Surface &picture() const { return _picture; }

    void clear() { fill(0, 0, kScreenW - 1, kScreenH - 1, Ink::kBlack); }
    /** Fills a box, its last column and row in it. */
    void fill(int left, int top, int right, int bottom, Ink ink);
    /** Clears a line of text, standing at `y`, from `left` to `right`. */
    void clearLine(int left, int right, int y) { fill(left, y - 8, right, y, Ink::kBlack); }

    /** Text in the large letters, 9 pixels to each and 4 to a space; `y` is the row they stand on. */
    ///@{
    void write(const std::string &text, Ink ink, int x, int y);
    void letter(char c, Ink ink, int x, int y);
    ///@}
    /** Text in the small letters, each its own width. */
    void writeSmall(const std::string &text, Ink ink, int x, int y);
    /** The square that shows where the next letter goes, or black over it. */
    void cursor(int x, int y, Ink ink = Ink::kYellow) { fill(x, y - 7, x + 7, y, ink); }

    /** A picture, at the first place the game draws it. */
    void draw(PictureId id);

    /** The board with that many of its places covered, and the others unused; what's written over it stays. */
    void board(size_t answers);
    /** The same for Fast Money: five covered in either column. */
    void fastMoneyBoard();
    /** Keeps the board as it is now, with what's written on and over it, and puts it back. */
    ///@{
    void keepBoard() { copyBoard(_picture, _board); }
    void putBoardBack() { copyBoard(_board, _picture); }
    ///@}
    /** Opens a place on the board, and writes its answer there. */
    void openAnswer(size_t place, const Answer &answer);
    /**
     * Opens a place there, and writes a member's answer and its points in it.
     * @param wide Whether a single digit goes where the first of two would.
     */
    void openFastMoneyPlace(size_t place, const std::string &answer, int points, bool wide);
    /** What's in the pot, and each family's points, on the board's three windows. */
    ///@{
    void pot(int32_t points);
    void score(int family, int32_t points);
    ///@}
    /** Clears the three, and the line over the board. */
    void clearScores();
    /** Crosses over the board, for that many strikes. */
    void crosses(int strikes);
    /** The small mark beside the board for a strike, counted from 0; and all of them cleared. */
    ///@{
    void strikeMark(int strike);
    void clearStrikeMarks() { fill(250, 75, kScreenW - 1, 85, Ink::kBlack); }
    ///@}

    /** A family's desk with all five behind it, or the five alone. */
    ///@{
    void familyAtDesk(int family);
    void family(int family);
    ///@}
    /** One of the five as they stand. */
    void member(int family, int member);
    /** One of the frames the program counts through all ten people. */
    void frame(int number);
    /** Writes a family's name on its desk; or clears as much of the desk as another's takes. */
    ///@{
    void deskName(const std::string &name);
    void clearDeskName(const std::string &name);
    ///@}

    /** One of the family at Fast Money's desk: on the left the one who plays first, on the right the second. */
    void fastMoneyMember(int family, int member, int player);
    /** The banner over the winnings, for the big prize or without it, in place of the people. */
    void banner(bool bigPrize);

    /** The two who face off, of the member that does in this round; and one of them ringing. */
    ///@{
    void faceOff(int round);
    void ringing(int round, int family);
    ///@}

private:
    void blit(const Surface &from, int x, int y);
    int openPlace(size_t place);
    void smallNumber(int32_t number, int x, int y, int step);
    static void copyBoard(const Surface &from, Surface &to);

    const GameData &_data;
    const bool _mono;
    Surface _picture;
    Surface _board;
};

} // namespace reluva::familyfeud
