// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/cluemd/formats/pictures.h"
#include "engines/cluemd/formats/program_data.h"
#include "engines/cluemd/game/chance.h"
#include "engines/cluemd/game/players.h"
#include "engines/cluemd/game/walk.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

// One game's state and its rules (docs/engines/cluemd/systems/playing.md).
// A card is its number among CARDS' pictures (formats/pictures.h).

namespace reluva::cluemd {

/** Who, where and with what: the solution, a suggestion or an accusation. Three cards. */
struct Theory {
    uint8_t room = 0;
    uint8_t suspect = 0;
    uint8_t weapon = 0;
    bool operator==(const Theory &) const = default;
    std::array<uint8_t, 3> cards() const { return {room, suspect, weapon}; }
    bool names(uint8_t card) const { return card == room || card == suspect || card == weapon; }
};

/** What a player's notes have beside a card. */
///@{
constexpr char kNoMark = ' ';
constexpr char kUnsureMark = '?';
constexpr char kSeenMark = 'X';
constexpr char kGuiltyMark = 'Y';
constexpr char kOwnMark = 'C'; ///< Theirs, which can't be changed.
///@}

/** A suspect in the game, and who plays them, if anyone does. */
struct Seat {
    PlayerKind kind = PlayerKind::kNeutral;
    std::string name;
    uint8_t place = Board::kCloakRoom;
    std::vector<uint8_t> cards;
    std::array<char, kCards - 1> notes = {}; ///< For each card from kFirstRoomCard.
    bool out = false;                        ///< Takes no turns: nobody plays them, or they accused wrongly.
    bool called = false;                     ///< Another's suggestion moved them, so they may suggest there.
    bool autoReply = true;                   ///< Their cards are shown for them.

    void mark(uint8_t card, char mark) { notes.at(size_t(card - kFirstRoomCard)) = mark; }
};

/** A player who can answer a suggestion. */
struct Answer {
    int who = 0;
    std::vector<uint8_t> cards; ///< Those of theirs that would.
    uint8_t shown = 0;          ///< The one they do it with: the first, unless they choose another.
};

/** Something said, for the game's history: a suggestion, or an accusation. */
struct Said {
    uint8_t who = 0;
    Theory theory;
    bool accusation = false;
    std::array<bool, kSuspects> answered = {};
};

/** One game, from the deal until someone knows. */
class Match {
public:
    /** Deals. `board` has to outlive it; someone has to play. */
    Match(const Board &board, const Players &players, Chance &chance);
    /** One already dealt, whose public part is still to be filled in. */
    Match(const Board &board, const Theory &solution) : _board(&board), _solution(solution) {}
    /** Chooses who begins. */
    void begin(Chance &chance);

    std::array<Seat, kSuspects> seats;
    int current = 0; ///< Whose turn it is.
    Walk walk;       ///< Theirs, this turn.
    std::vector<Said> history;

    Seat &seat() { return seats[size_t(current)]; }
    const Seat &seat() const { return seats[size_t(current)]; }
    const Theory &solution() const { return _solution; }

    /** What choosing a place does to the way. */
    enum class Choice : uint8_t {
        kStep,     ///< It's the next step.
        kBack,     ///< The last step is taken back.
        kNothing,  ///< The dice have nothing left.
        kNotThere, ///< They can't go there.
    };
    Choice choice(int place) const;
    /** Whether whose turn it is has nowhere to go from where they are. */
    bool stuck() const;
    /** With one step left, whoever is on a square it could be to; -1 for nobody. */
    int inTheWay() const;
    /** Whether nobody else is where they are. */
    bool alone() const;
    /** Whether the way can end where it does: nobody is on that square, themselves included. */
    bool canStop() const;

    /** Everyone else who has a card a theory names. */
    std::vector<Answer> answers(const Theory &theory) const;
    /** Brings the suspect of a suggestion to its room. */
    void call(const Theory &theory);

    /** Whether nobody is left to play. */
    bool over() const;
    /** Goes on to the next player's turn, round to the same one if they're the last. */
    void next();

private:
    void deal(Chance &chance);
    /** The suspect on a square; -1 for nobody. */
    int standingAt(int place) const;
    /** Whether the next step could be to a place, if that's next to them. */
    bool open(int place) const;

    const Board *_board;
    Theory _solution;
};

/** A suspect as the game names them: with the name of who plays them, if they typed one. */
std::string nameOf(const GameText &text, const Match &match, int who);

} // namespace reluva::cluemd
