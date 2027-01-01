// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/battlegammon/computer.h"

#include "common/random.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdlib>

namespace reluva::director::battlegammon {

namespace {

// The ways of judging a board.
constexpr size_t kShape = 0;  // how well the pieces stand
constexpr size_t kSafety = 1; // 0, or below it for pieces that could be hit
constexpr size_t kThreat = 2; // the other player's safety, without its sign
constexpr size_t kWays = 3;

/** A play with what was made of the board it leaves. */
struct Judged {
    int play = 0;
    std::array<int, kWays> worth = {};
};

/**
 * Where the library keeps its lists of plays, number by number as they lie
 * on its stack. It keeps the best 20 of a list, but goes through as many as
 * came in, so with more it takes the numbers after for plays and their
 * worth: the list's own next column, or the next list. In one choice of four
 * there are more, and in some of those it plays otherwise for it, so they
 * are laid out the same here (rules.md#more-than-20-plays).
 */
class Lists {
public:
    // The lists, by where they start.
    static constexpr size_t kSpare = 0;
    static constexpr size_t kByThreat = 86;
    static constexpr size_t kBySafety = 169;
    static constexpr size_t kByShape = 254;
    static constexpr size_t kGood = 336;
    // What lies between them: whether the play looked at is the best by each way, and the share allowed.
    static constexpr size_t kIsBestByThreat = 85;
    static constexpr size_t kIsBestBySafety = 168;
    static constexpr size_t kIsBestByShape = 251;
    static constexpr size_t kShare = 252;

    void start(size_t list, size_t way) {
        std::fill_n(_numbers.begin() + ptrdiff_t(list), kListSize, 0);
        _numbers[list] = int(way);
    }
    size_t way(size_t list) const { return size_t(_numbers[list]); }
    void setWay(size_t list, size_t way) { _numbers[list] = int(way); }
    /** How many came in, those pushed out again too. */
    int added(size_t list) const { return _numbers[list + 1]; }

    /** Puts one in after those worth as much; past the twentieth it's left out (0x1000aca9). */
    void add(size_t list, const Judged &judged) {
        const size_t by = way(list);
        const int kept = std::min(added(list), kKept);
        int place = 0;
        while (place < kept && worth(list, by, place) >= judged.worth[by])
            ++place;
        if (place == kKept)
            return;
        for (size_t column = 0; column < kWays + 1; ++column) {
            const auto from = _numbers.begin() + ptrdiff_t(list + 2 + column * kKept);
            std::copy_backward(from + place, from + kKept - 1, from + kKept);
            from[place] = column == 0 ? judged.play : judged.worth[column - 1];
        }
        ++_numbers[list + 1];
    }

    int play(size_t list, int place) const { return number(list + 2 + size_t(place)); }
    int worth(size_t list, size_t way, int place) const { return number(list + 2 + (way + 1) * kKept + size_t(place)); }
    Judged at(size_t list, int place) const {
        return {play(list, place),
                {worth(list, kShape, place), worth(list, kSafety, place), worth(list, kThreat, place)}};
    }

    void note(size_t where, int number) { _numbers[where] = number; }

private:
    static constexpr int kKept = 20;
    static constexpr size_t kListSize = 2 + 4 * size_t(kKept);

    // After the last list are the numbers of whoever called; none is known to be reached.
    int number(size_t at) const { return at < _numbers.size() ? _numbers[at] : 0; }

    std::array<int, kGood + kListSize> _numbers = {};
};

// (0x1000b721)
int shapeOf(const Side &side) {
    const auto hindmost = std::find_if(side.own.begin(), side.own.end() - 1, [](int n) { return n != 0; });
    const bool isRace = std::all_of(side.others.begin() + (hindmost - side.own.begin()), side.others.end(),
                                    [](int n) { return n == 0; });
    const int borneOff = side.own[kBorneOff];
    if (isRace) {
        int all = borneOff * 20;
        for (const int n : side.own)
            all += n;
        return all;
    }
    int shape = borneOff;
    for (int point = 1; point < kPoints; ++point)
        if (side.own[size_t(point)] > 1)
            shape += point >= kFirstHome ? 8 : point > 12 ? 4 : 2;
    return shape;
}

// How many of the points from one to before another hold two pieces or more.
int madePoints(const Counts &counts, int from, int to) {
    return int(std::count_if(counts.begin() + from, counts.begin() + to, [](int n) { return n > 1; }));
}

// (0x1000b48e)
int safetyOf(const Side &side) {
    const int onBar = side.own[kBar];
    int danger = onBar * 50;
    if (onBar != 0) {
        const int blocked = madePoints(side.others, 1, 6);
        if (blocked == 5)
            danger += onBar * 125;
        else if (blocked > 2)
            danger += onBar * 75;
    }
    const int blocked = madePoints(side.others, 1, 11);
    if (blocked > 4)
        danger += 3 * int(std::count_if(side.own.begin(), side.own.begin() + 7, [](int n) { return n != 0; }));
    for (int point = 1; point < kBorneOff; ++point) {
        if (side.own[size_t(point)] != 1)
            continue;
        for (int from = point; from < kPoints; ++from) {
            if (side.others[size_t(from)] == 0)
                continue;
            danger += 2;
            if (from < point + 8)
                danger += blocked * 4 + 4;
        }
    }
    const int theirBar = side.others[kBorneOff];
    const int made = theirBar * madePoints(side.own, kFirstHome, kBorneOff);
    if (made != 0)
        danger /= made;
    // As the library has it: nothing counts unless the other player is on the bar and a piece at home is alone.
    danger *= theirBar;
    danger *= int(std::count(side.own.begin() + kFirstHome, side.own.begin() + kBorneOff, 1));
    return -danger;
}

Side turnedRound(const Side &side) {
    Side other;
    std::reverse_copy(side.others.begin(), side.others.end(), other.own.begin());
    std::reverse_copy(side.own.begin(), side.own.end(), other.others.begin());
    return other;
}

// (0x1000adf5)
Side after(Side side, const Play &play) {
    const auto hit = [&](int point) {
        --side.others[size_t(point)];
        ++side.others[kBorneOff];
    };
    if (play.first.any()) {
        --side.own[size_t(play.first.from)];
        ++side.own[size_t(play.first.to)];
        if (side.others[size_t(play.first.to)] == 1)
            hit(play.first.to);
    }
    if (play.second.any()) {
        --side.own[size_t(play.second.from)];
        ++side.own[size_t(play.second.to)];
        // The library looks at where the first piece went, not the second.
        if (side.others[size_t(play.first.to)] == 1)
            hit(play.second.to);
    }
    return side;
}

// Makes `both` of those in both, judged as the first is (0x1000b0e7).
void takeInBoth(Lists &lists, size_t one, size_t other, size_t both) {
    lists.start(both, lists.way(one));
    for (int i = 0; i < lists.added(one); ++i)
        for (int j = 0; j < lists.added(other); ++j)
            if (lists.play(one, i) == lists.play(other, j))
                lists.add(both, lists.at(one, i));
}

// Whether the one at a place in `list` is worth nearly as much as the best of `best`, by its way (0x1000b1aa).
bool isNear(const Lists &lists, size_t best, size_t list, int place, double share) {
    if (lists.added(best) < place || lists.added(list) < place)
        return false;
    const size_t way = lists.way(best);
    const int top = lists.worth(best, way, 0);
    double within = std::abs(top) * share;
    if (within == 0)
        within = 3;
    return std::abs(top - lists.worth(list, way, place)) <= within;
}

// Makes `near` of the upper halves of both, those near the best by both ways (0x1000b29d).
void takeNearBoth(Lists &lists, size_t one, size_t other, size_t near, double share) {
    lists.start(near, lists.way(one));
    const auto addFrom = [&](size_t from, size_t against) {
        for (int place = 0; place <= lists.added(from) / 2; ++place)
            if (isNear(lists, against, from, place, share) && isNear(lists, from, from, place, share))
                lists.add(near, lists.at(from, place));
    };
    addFrom(one, other);
    addFrom(other, one);
}

// Whether a play is in a list, worth as much as its best.
bool isBest(const Lists &lists, size_t list, int play) {
    const size_t way = lists.way(list);
    for (int place = 0; place < lists.added(list); ++place)
        if (lists.play(list, place) == play && lists.worth(list, way, place) == lists.worth(list, way, 0))
            return true;
    return false;
}

// How far a player's pieces are from being borne off, all together.
int pipsLeft(const Counts &own) {
    int pips = 0;
    for (int point = kBar; point < kPoints; ++point)
        pips += (kBorneOff - point) * own[size_t(point)];
    return pips;
}

// How much further one has to go than the other, in hundredths of the other's way.
int percentBehind(int own, int theirs) {
    return (own + 1) * 100 / (theirs + 1) - 100;
}

} // namespace

int drawBelow(uint32_t &seed, int n) {
    return random::msvcRand(seed) * n / 32767;
}

Step choosePlay(int level, const Side &side, const std::vector<Play> &plays, uint32_t &seed) {
    Lists lists;
    lists.start(Lists::kByShape, kShape);
    lists.start(Lists::kBySafety, kSafety);
    lists.start(Lists::kByThreat, kThreat);
    for (size_t i = 0; i < plays.size(); ++i) {
        const Side left = after(side, plays[i]);
        const Judged judged = {int(i), {shapeOf(left), safetyOf(left), std::abs(safetyOf(turnedRound(left)))}};
        for (const size_t list : {Lists::kByShape, Lists::kBySafety, Lists::kByThreat})
            lists.add(list, judged);
    }
    const auto isPlay = [&](int number) { return size_t(number) < plays.size(); };
    const auto drawn = [&](size_t from) {
        const int number = lists.play(Lists::kGood, drawBelow(seed, lists.added(from)));
        return isPlay(number) ? plays[size_t(number)].first : Step();
    };

    // One that is best by every way the level knows.
    const size_t second = level == 1 ? Lists::kByThreat : Lists::kBySafety;
    if (level == 3) {
        takeInBoth(lists, Lists::kByShape, second, Lists::kSpare);
        takeInBoth(lists, Lists::kSpare, Lists::kByThreat, Lists::kGood);
    } else {
        takeInBoth(lists, Lists::kByShape, second, Lists::kGood);
    }
    for (int place = 0; place < lists.added(Lists::kGood); ++place) {
        const int number = lists.play(Lists::kGood, place);
        // With nothing drawn it would be the same one, and no move, for ever.
        if (!isPlay(number))
            continue;
        const bool byShape = isBest(lists, Lists::kByShape, number);
        const bool bySafety = isBest(lists, Lists::kBySafety, number);
        const bool byThreat = isBest(lists, Lists::kByThreat, number);
        lists.note(Lists::kIsBestByShape, byShape);
        lists.note(Lists::kIsBestBySafety, bySafety);
        lists.note(Lists::kIsBestByThreat, byThreat);
        if (byShape && (level == 1 || bySafety) && (level == 2 || byThreat))
            return plays[size_t(number)].first;
    }

    // One that is nearly the best by two of them, the nearest there is.
    const double most = level == 1 ? 0.5 : 0.4;
    lists.start(Lists::kGood, kShape);
    for (double share = level == 3 ? 0.05 : 0.2; share < most && lists.added(Lists::kGood) == 0; share += 0.01) {
        const auto halves = std::bit_cast<std::array<int, 2>>(share);
        lists.note(Lists::kShare, halves[0]);
        lists.note(Lists::kShare + 1, halves[1]);
        takeNearBoth(lists, Lists::kByShape, second, Lists::kGood, share);
    }
    if (lists.added(Lists::kGood) != 0) {
        if (level < 3)
            return drawn(Lists::kGood);
        // The library counts those that stay near by the third way too, then draws from all the same.
        lists.setWay(Lists::kGood, kThreat);
        takeNearBoth(lists, Lists::kGood, Lists::kGood, Lists::kSpare, 0.1);
        return drawn(Lists::kSpare);
    }

    // Any of the first quarter by shape and by safety.
    lists.start(Lists::kGood, kShape);
    for (const size_t list : {Lists::kByShape, Lists::kBySafety})
        for (int place = 0; place <= lists.added(list) / 4; ++place)
            lists.add(Lists::kGood, lists.at(list, place));
    return drawn(Lists::kGood);
}

// Both at 0x1000ab74.
bool offersDouble(const Side &side) {
    const int own = pipsLeft(side.own);
    const Side other = turnedRound(side);
    const int theirs = pipsLeft(other.own);
    const int behind = percentBehind(own, theirs);
    const int safety = safetyOf(side);
    const int theirSafety = safetyOf(other);
    return (own < 50 && std::abs(behind) < 10 && 2 * safety + 2 > theirSafety) ||
           (own < 30 && safety == 0 && theirSafety == 0 && behind > 0 && behind < 8) ||
           (own < 40 && own < theirs && safety > theirSafety);
}

bool takesDouble(const Side &side) {
    return percentBehind(pipsLeft(side.own), pipsLeft(turnedRound(side).own)) > -60;
}

} // namespace reluva::director::battlegammon
