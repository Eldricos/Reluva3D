// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/familyfeud/game/computer.h"
#include "engines/familyfeud/game/game.h"
#include "engines/familyfeud/game/matcher.h"
#include "engines/familyfeud/ui/stage.h"

#include <cstddef>
#include <optional>
#include <string>

namespace reluva::familyfeud {

/**
 * One round on the screen, from its number to the last answer shown
 * (docs/engines/familyfeud/systems/screens.md). What the players' keys and
 * the computer's draws come to is Round's affair.
 */
class RoundScreens {
public:
    /** All of them have to outlive it, and `game` has to stay in the same round. */
    RoundScreens(Stage &stage, Game &game, Random &random);

    /** Plays the round to its end, the pot paid; or till the player leaves. */
    void play();

private:
    void introduce();
    void podium();
    void askQuestion();
    void faceOff();
    int ringer();
    void answerAtPodium(bool first);
    void eitherFamily();
    void choose(bool afterFaceOff);
    void playBoard();
    void takeTurn();
    std::optional<size_t> typedAnswer(int *seconds);
    void openRest();

    void openAnswer(size_t place);
    void showAnswerOpened(size_t place);
    void showScores(int32_t pot);
    void writeWorth(int x);
    /** Says something of a family on a screen of its own, with the board back after it. */
    void announce(int family, Message what, bool keepBoard);
    void clearMember() { _stage.screen.clearLine(1, 65, 160); }

    const std::string &name(int family) const { return _game.family(family).name; }
    const std::string &memberName() const { return _stage.program().memberNames()[size_t(_round.member())]; }
    bool isComputers(int family) const { return _game.family(family).computer; }

    Stage &_stage;
    Screen &_screen;
    Game &_game;
    Round &_round;
    ComputerFamily _computer;
    Random &_random;
    Matcher _matcher;
    std::string _question; // as it's asked, its opening among it
};

} // namespace reluva::familyfeud
