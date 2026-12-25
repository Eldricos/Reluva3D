// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/familyfeud/formats/player_files.h"
#include "engines/familyfeud/formats/program.h"
#include "engines/familyfeud/game/fast_money.h"
#include "engines/familyfeud/game/matcher.h"
#include "engines/familyfeud/game/question_choice.h"
#include "engines/familyfeud/game/random.h"
#include "engines/familyfeud/game/round.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::familyfeud {

/** One of the two families that play. */
struct Family {
    std::string name;
    bool computer = false;
    int32_t score = 0;              // from this game's rounds
    int32_t wonBefore = 0;          // dollars, if it's a returning champion
    std::optional<size_t> champion; // and its place in the list
};

/** What's kept from one game to the next, in the files play writes. */
struct Records {
    std::vector<Champion> champions;
    QuestionFlags asked;
};

/**
 * Puts a game's winner in the list of champions, highest first, and takes
 * out the loser if that was a returning one.
 * @param returning The winner's place, if it's from the list: it keeps it, with the new winnings.
 * @param loser The loser's place, if it's from the list.
 * @return The winner's place now.
 */
size_t recordWinner(std::vector<Champion> &champions, const Champion &winner, std::optional<size_t> returning,
                    std::optional<size_t> loser);

/**
 * A whole game, from the families' names to the champions' list, by its
 * rules alone: what's shown and heard, and for how long, is up to who uses
 * it. Families are counted from 0.
 *
 * The steps, in order: start(), setPlayers(), the names; round() till it's
 * over, endRound() and nextRound(), four times; drawFastMoney() and
 * startFastMoney(), its fastMoney() or excuse(), and finish().
 */
class Game {
public:
    /** `program`, `random` and `records` have to outlive it. */
    Game(QuestionSource source, const Program &program, Random &random, Records &records);

    /** Draws the rounds' questions, which count as asked from now on: `records` has changed. */
    Error start();
    /** One family against the computer's, or two. */
    void setPlayers(int families);
    /**
     * Names a family: one that's new, or one from the list of champions. The
     * computer's then gets its name too.
     * @return False if there's no name, or if it's the other family's.
     */
    ///@{
    bool setName(int family, const std::string &name);
    bool setChampion(int family, size_t place);
    ///@}
    const Family &family(int index) const { return _families[size_t(index)]; }

    /** The round being played, and its number, from 0. */
    ///@{
    Round &round() { return *_round; }
    int roundNumber() const { return _number; }
    ///@}
    /** Pays the pot of a round that's over. It stays, for its other answers to be shown. */
    void endRound();
    /** Goes on to the next round; false after the last. */
    bool nextRound();

    /** Who has more points: the first family if they've the same. */
    int leader() const { return _families[0].score >= _families[1].score ? 0 : 1; }
    /** Draws Fast Money's questions, for whoever plays it: `records` has changed. */
    Error drawFastMoney();
    /** Draws who plays it; or which of its excuses the computer's family makes, if that's the leader. */
    void startFastMoney();
    /** Fast Money, if the leader is a player's family. */
    FastMoney &fastMoney() { return *_fastMoney; }
    /** The excuse, from 0. */
    int excuse() const { return _excuse; }

    /** What the leader wins in this game, in dollars; and with what it won before. */
    ///@{
    int32_t wonToday() const;
    int32_t winnings() const;
    ///@}
    /**
     * Puts the result in the records.
     * @return The winner's place among the champions; nothing for the computer's family, which has none.
     */
    std::optional<size_t> finish();

private:
    void nameComputer();

    const QuestionSource _source;
    const Program &_program;
    Random &_random;
    Records &_records;
    Matcher _matcher;
    std::array<Family, kFamilies> _families;
    QuestionSet _questions;
    std::optional<Round> _round;
    std::optional<FastMoney> _fastMoney;
    int _number = 0;
    int _excuse = 0;
};

} // namespace reluva::familyfeud
