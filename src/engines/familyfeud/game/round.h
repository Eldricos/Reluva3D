// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/familyfeud/formats/program.h"
#include "engines/familyfeud/formats/questions.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace reluva::familyfeud {

constexpr int kRounds = 4;
constexpr int kStrikes = 3;        // that end a family's go at the board
constexpr int kAnswerSeconds = 30; // for an answer on the board or to steal

/** What an answer came to. */
enum class Verdict {
    kRight,
    kWrong,
    kUsed // it's open already: the same one answers again
};

/**
 * One of a game's four rounds: whose turn it is, for what, and what it comes
 * to (docs/engines/familyfeud/systems/rounds.md). Families and members are
 * counted from 0, and answers by their place on the board.
 */
class Round {
public:
    /** What the round waits for. */
    enum class Stage {
        kRing,    // one of the two who face off to ring
        kFaceOff, // one of them to answer
        kEither,  // the families in turn, each as a whole, as both of those were wrong
        kChoice,  // family() to play or pass
        kBoard,   // member() to answer
        kSteal,   // the other family's one answer, after the last strike
        kOver
    };

    /** @param number From 0. It says who faces off and what an answer is worth. */
    Round(const Question &question, int number);

    /** What it waits for, and whose turn it is. */
    ///@{
    Stage stage() const { return _stage; }
    int family() const { return _family; }
    int member() const { return _member; }
    ///@}

    /** Who rang first. */
    void ring(int family);
    /** An answer given, or nothing for a wrong one or none in time. */
    Verdict answer(std::optional<size_t> given);
    /** What family() chose: to play, or to pass to the other one. */
    void choose(bool play);

    /** The board. */
    ///@{
    const Question &question() const { return _question; }
    bool isOpen(size_t answer) const { return _open[answer]; }
    size_t openCount() const;
    bool cleared() const { return openCount() == _question.answers.size(); }
    ///@}
    int strikes() const { return _strikes; }
    /** Points won so far, for the one family that gets them all. */
    int32_t pot() const { return _pot; }
    /** Who gets the pot, once it's over. */
    int winner() const { return _family; }

private:
    void goOn();

    Question _question;
    std::vector<bool> _open;
    std::array<std::optional<size_t>, kFamilies> _faceOff; // their answers there
    int _worth;                                            // an answer's points, times this
    Stage _stage = Stage::kRing;
    int _family = 0;
    int _member;
    int _first = 0; // who rang
    int _strikes = 0;
    int32_t _pot = 0;
};

} // namespace reluva::familyfeud
