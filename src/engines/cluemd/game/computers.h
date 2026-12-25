// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/cluemd/game/chance.h"
#include "engines/cluemd/game/deductions.h"
#include "engines/cluemd/game/match.h"

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace reluva::cluemd {

/**
 * How far apart the computer players take two places to be: from a room by
 * any of its doors, and between squares as if nothing were in the way.
 */
int distance(const Board &board, int a, int b);

/** How well the computer players play. */
enum class Levels : uint8_t {
    kOne,   ///< All alike, as the original's do.
    kThree, ///< At the three levels it offers, by the numbers it has for them.
};

/**
 * The computer players of a match: what each of them knows, and what they do
 * when it's their turn (docs/engines/cluemd/systems/computers.md).
 */
class Computers {
public:
    /** All of them have to outlive it. */
    Computers(const Board &board, const Match &match, Chance &chance, Levels levels);

    /** Whether they say what they think of the game: Comments, in the menu. */
    bool comment = true;

    /** Has them all look at their own cards, before anyone begins. */
    void begin();
    /** What each of them knows, by suspect; for the others, nothing. */
    using Knowledge = std::array<Deductions, kSuspects>;
    const Knowledge &knowledge() const { return _known; }
    /** Begins with what they knew instead, when a saved game goes on. */
    void resume(const Knowledge &known) { _known = known; }

    /**
     * Lets them all learn from a suggestion and its answers. Whose turn it is
     * has yet to think().
     */
    void learn(const Theory &theory, const std::vector<Answer> &answers);

    /** For whose turn it is, who has to be one of them. */
    ///@{
    /** The solution, once they know it. */
    std::optional<Theory> accusation() const;
    /** The room they want to go to next. */
    uint8_t destination();
    /** The next step to there after the way's last, if there's any they can take. */
    std::optional<uint8_t> step(uint8_t destination) const;
    /** What they suggest in the room they're in, if it's of any use to them. */
    std::optional<Theory> suggestion();
    /** A card of another player's. */
    struct Secret {
        int whose = 0;
        uint8_t card = 0;
    };
    /** Chooses one to look at. */
    Secret snoop();
    /** Looks at it, and thinks. */
    void see(Secret secret);
    /** Works out what follows from what they've learned. */
    void think() { workOut(_match.current); }
    ///@}

    /** What one of them has to say, once. */
    struct Comment {
        int who = 0;
        int remark = 0; ///< Of GameText::remarks.
    };
    /** If anyone has; or, given who, only if they have. */
    std::optional<Comment> takeComment(int who = -1);

private:
    /** What a card is to whose turn it is; the higher, the more they know of it. */
    enum class Worth : uint8_t { kNothingKnown, kOpen, kAnothers, kOwn, kSolution };
    Worth worth(uint8_t card) const;

    const Deductions &mine() const { return _known[size_t(_match.current)]; }
    bool computerPlays(int who) const;
    void learnFromOthers(int who, const Theory &theory, const std::vector<Answer> &answers);
    void workOut(int who);
    void hear(int who, Deductions::News news);

    bool playsPlainly();
    std::vector<uint8_t> own(int first, int count) const;
    uint8_t oneOf(const std::vector<uint8_t> &cards);
    uint8_t leastKnown(int first, int count, int from) const;
    uint8_t mostOpen(int first, int count) const;
    uint8_t leastOpen(int first, int count) const;
    uint8_t openOrOwn(int first, int count);
    void chooseKnowingRooms(Theory &theory);
    void chooseKnowingNoRoom(Theory &theory);

    const Board &_board;
    const Match &_match;
    Chance &_chance;
    Levels _levels;
    Knowledge _known;
    Deductions::News _news = Deductions::News::kNone;
    int _newsFrom = 0;
};

} // namespace reluva::cluemd
