// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A round's course and points, and what the computer's family does in it
// (docs/engines/familyfeud/systems/rounds.md).

#include "engines/familyfeud/game/computer.h"
#include "engines/familyfeud/game/round.h"
#include "tests/engines/familyfeud/chance.h"
#include "tests/support/test.h"

#include <optional>

using namespace reluva;
using namespace reluva::familyfeud;

namespace {

using Stage = Round::Stage;

constexpr std::optional<size_t> kNone = std::nullopt;

/** A question whose answers are worth 40, 20, 10 and 10, or the first so many of those. */
Question question(size_t answers = 4) {
    const std::vector<Answer> all = {{"ONE", 40}, {"TWO", 20}, {"THREE", 10}, {"FOUR", 10}};
    Question q;
    q.answers.assign(all.begin(), all.begin() + std::ptrdiff_t(answers));
    return q;
}

/** Whose turn it is, and for what. */
bool waits(const Round &round, Stage stage, int family, int member) {
    return round.stage() == stage && round.family() == family && round.member() == member;
}

void testFaceOff(const std::filesystem::path & /*tmp*/) {
    // The top answer leaves the other nothing to say.
    Round top(question(), 1);
    CHECK(waits(top, Stage::kRing, 0, 1));
    top.ring(1);
    CHECK(waits(top, Stage::kFaceOff, 1, 1) && top.answer(0) == Verdict::kRight);
    CHECK(waits(top, Stage::kChoice, 1, 1) && top.pot() == 40);

    // The higher on the board wins, though both score the same.
    Round higher(question(), 0);
    higher.ring(0);
    CHECK(higher.answer(3) == Verdict::kRight && waits(higher, Stage::kFaceOff, 1, 0));
    CHECK(higher.answer(3) == Verdict::kUsed && waits(higher, Stage::kFaceOff, 1, 0));
    CHECK(higher.answer(2) == Verdict::kRight && waits(higher, Stage::kChoice, 1, 0) && higher.pot() == 20);

    Round oneWrong(question(), 0);
    oneWrong.ring(1);
    CHECK(oneWrong.answer(3) == Verdict::kRight && oneWrong.answer(kNone) == Verdict::kWrong);
    CHECK(waits(oneWrong, Stage::kChoice, 1, 0) && oneWrong.strikes() == 0);
}

void testBothWrong(const std::filesystem::path & /*tmp*/) {
    Round round(question(), 2);
    round.ring(1);
    round.answer(kNone);
    round.answer(kNone);
    // They take turns from the one that rang, till one is right.
    CHECK(waits(round, Stage::kEither, 1, 2));
    round.answer(kNone);
    CHECK(waits(round, Stage::kEither, 0, 2));
    round.answer(kNone);
    round.answer(kNone);
    CHECK(round.answer(1) == Verdict::kRight && waits(round, Stage::kChoice, 0, 2));
    CHECK(round.strikes() == 0 && round.pot() == 40); // double, in the third round
}

void testBoard(const std::filesystem::path & /*tmp*/) {
    Round round(question(), 3);
    round.ring(0);
    round.answer(0);
    round.choose(false);
    // The sister faced off, so the boy starts, and then the father.
    CHECK(waits(round, Stage::kBoard, 1, 4));
    CHECK(round.answer(0) == Verdict::kUsed && waits(round, Stage::kBoard, 1, 4));
    CHECK(round.answer(kNone) == Verdict::kWrong && waits(round, Stage::kBoard, 1, 0) && round.strikes() == 1);
    round.answer(1);
    round.answer(2);
    CHECK(waits(round, Stage::kBoard, 1, 2) && !round.cleared() && round.isOpen(2) && !round.isOpen(3));
    round.answer(3);
    CHECK(round.stage() == Stage::kOver && round.winner() == 1 && round.pot() == 240); // triple
}

void testSteal(const std::filesystem::path & /*tmp*/) {
    const auto struckOut = [] {
        Round round(question(), 0);
        round.ring(0);
        round.answer(0);
        round.choose(true);
        for (int i = 0; i < kStrikes; ++i)
            round.answer(kNone);
        // The same member of the other family as gave the last wrong one.
        CHECK(waits(round, Stage::kSteal, 1, 3) && round.strikes() == 3);
        CHECK(round.answer(0) == Verdict::kUsed && round.stage() == Stage::kSteal);
        return round;
    };
    Round stolen = struckOut();
    CHECK(stolen.answer(1) == Verdict::kRight && stolen.stage() == Stage::kOver);
    CHECK(stolen.winner() == 1 && stolen.pot() == 60);
    Round kept = struckOut();
    CHECK(kept.answer(kNone) == Verdict::kWrong && kept.stage() == Stage::kOver);
    CHECK(kept.winner() == 0 && kept.pot() == 40);
}

void testClearedAtOnce(const std::filesystem::path & /*tmp*/) {
    Round round(question(2), 0);
    round.ring(0);
    round.answer(1);
    round.answer(0);
    CHECK(waits(round, Stage::kChoice, 1, 0));
    round.choose(false);
    CHECK(round.stage() == Stage::kOver && round.winner() == 0 && round.pot() == 60);
}

void testComputer(const std::filesystem::path & /*tmp*/) {
    test::Chance chance;
    ComputerFamily computer(chance.random);
    for (int i = 0; i < 5; ++i) {
        chance.next({{i, 5}});
        CHECK(computer.knows() == (i < 3));
        chance.next({{i, 5}});
        CHECK(computer.plays() == (i > 2));
    }
    // The next covered answer for one that's open, round the end.
    Round round(question(), 0);
    round.ring(0);
    round.answer(3);
    chance.next({{3, 4}});
    CHECK(computer.pick(round) == 0);
    chance.next({{2, 4}});
    CHECK(computer.pick(round) == 2 && chance.spent());
}

void testRinging(const std::filesystem::path & /*tmp*/) {
    using Key = RingRace::Key;
    // Rings at look `at`, when the player does as told and then nothing: who, and at which look.
    const auto race = [](int at, std::vector<Key> keys) {
        test::Chance chance;
        chance.next({{5 - at, 5}});
        RingRace race(chance.random);
        keys.resize(10);
        for (int look = 1; look <= 10; ++look)
            if (const auto family = race.look(keys[size_t(look - 1)]))
                return std::pair(*family, look);
        return std::pair(-1, 0);
    };
    CHECK(race(1, {}) == std::pair(1, 1) && race(5, {}) == std::pair(1, 5));
    CHECK(race(3, {Key::kNone, Key::kNone, Key::kRing}) == std::pair(0, 3));
    CHECK(race(3, {Key::kOther, Key::kRing}) == std::pair(0, 2) && race(3, {Key::kOther}) == std::pair(1, 3));
    // Another key as it would ring makes it miss that, and it rings at the end.
    CHECK(race(3, {Key::kNone, Key::kNone, Key::kOther}) == std::pair(1, 6));
    CHECK(race(2, std::vector(6, Key::kOther)) == std::pair(1, 6));
}

} // namespace

static const test::Suite kSuite("familyfeud.unit.rounds", {{"face-off", testFaceOff},
                                                           {"both wrong", testBothWrong},
                                                           {"board", testBoard},
                                                           {"steal", testSteal},
                                                           {"cleared at once", testClearedAtOnce},
                                                           {"computer", testComputer},
                                                           {"ringing", testRinging}});
