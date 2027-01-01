// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/battlegammon/board.h"

#include <algorithm>

namespace reluva::director::battlegammon {

namespace {

constexpr size_t kMostHits = 4;
// The library has room for this many (0x10003db8).
constexpr size_t kMostPlays = 1599;

// What follow() says of a way.
constexpr int kNoWay = 0;
constexpr int kWay = 1;
constexpr int kHits = 2;      // times this for each piece hit
constexpr int kBearsOff = 10; // with a die that is more than enough

constexpr int reach(int from, int die) {
    return std::min(kBorneOff, from + die);
}

} // namespace

bool Side::isAllHome() const {
    return std::all_of(own.begin(), own.begin() + kFirstHome, [](int n) { return n == 0; });
}

void Board::setOpening() {
    Side side;
    for (const auto &[point, count] : {std::pair(1, 2), {12, 5}, {17, 3}, {19, 5}}) {
        side.own[size_t(point)] = count;
        side.others[size_t(kBorneOff - point)] = count;
    }
    _side = side;
}

Side Board::seenBy(int who) const {
    if (who == kBlack)
        return _side;
    Side side;
    std::reverse_copy(_side.others.begin(), _side.others.end(), side.own.begin());
    std::reverse_copy(_side.own.begin(), _side.own.end(), side.others.begin());
    return side;
}

void Board::set(int who, const Side &side) {
    _side = side;
    if (who == kWhite)
        _side = seenBy(kWhite);
}

void Board::add(int who, int point) {
    Side side = seenBy(who);
    ++side.own[size_t(point)];
    set(who, side);
}

void Board::move(int who, Step step) {
    Side side = seenBy(who);
    if (side.own[size_t(step.from)] == 0)
        return;
    --side.own[size_t(step.from)];
    ++side.own[size_t(step.to)];
    set(who, side);
}

bool Board::hit(int who, int point) {
    Side side = seenBy(who);
    if (point <= kBar || point >= kBorneOff || side.others[size_t(point)] != 1)
        return false;
    side.others[size_t(point)] = 0;
    ++side.others[kBorneOff]; // their bar
    set(who, side);
    return true;
}

int Board::piecesBefore(int who, int point) const {
    const Counts own = seenBy(who).own;
    int before = 0;
    for (int other = 1; other < kBorneOff; ++other)
        if (point == kBar || point == kBorneOff || (who == kBlack ? other < point : other > point))
            before += own[size_t(other)];
    if (point == kBar)
        before += own[kBorneOff];
    return before;
}

void Dice::put(int first, int second) {
    _left = {first, second, 0, 0};
    if (first == second)
        _left[2] = _left[3] = first;
}

bool Dice::has(int number) const {
    return std::find(_left.begin(), _left.end(), number) != _left.end();
}

bool Dice::areAllPlayed() const {
    return _left == std::array<int, 4>{};
}

int Dice::highestFrom(int number) const {
    const int highest = *std::max_element(_left.begin(), _left.end());
    return highest >= number ? highest : 0;
}

void Dice::play(int number) {
    const auto last = std::find(_left.rbegin(), _left.rend(), number);
    if (last != _left.rend())
        *last = 0;
}

/**
 * Whether a piece gets there with these dice, the first of them now and any after it: how good the way is, by
 * the pieces it hits (0x1000367e).
 */
int Turn::follow(int who, bool plays, Step step, const std::array<int, 4> &all) {
    const int distance = step.to - step.from;
    if (distance == 0)
        return kWay;
    const int die = all[0];
    if (die == 0)
        return kNoWay;
    const int next = reach(step.from, die);
    const Side side = board.seenBy(who);
    if (next == kBorneOff && step.to == kBorneOff && step.from >= kFirstHome && side.isAllHome() &&
        std::all_of(side.own.begin() + kFirstHome, side.own.begin() + step.from, [](int n) { return n == 0; })) {
        // The hindmost piece goes with any die that is enough, the highest first.
        const int enough = dice.highestFrom(distance);
        if (plays && enough != 0)
            dice.play(enough);
        return enough != 0 ? kBearsOff : kNoWay;
    }
    if (distance < die || (next == kBorneOff && !side.isAllHome()) ||
        (next < kBorneOff && side.others[size_t(next)] > 1) || !dice.has(die))
        return kNoWay;
    const int worth = next < kBorneOff && side.others[size_t(next)] == 1 ? kHits : kWay;
    if (plays) {
        if (board.hit(who, next) && hits.size() < kMostHits)
            hits.push_back(next);
        dice.play(die);
    }
    const Step rest = {next, step.to};
    const std::array<int, 4> orders[] = {
        {all[1], all[2], all[3], 0}, {all[2], all[3], all[1], 0}, {all[3], all[1], all[2], 0}};
    std::array<int, 3> ways = {};
    for (size_t i = 0; i < ways.size(); ++i)
        ways[i] = follow(who, false, rest, orders[i]);
    const auto way = std::max_element(ways.begin(), ways.end());
    if (plays)
        follow(who, true, rest, orders[way - ways.begin()]);
    return *way == kBearsOff ? kWay : worth * *way;
}

int Turn::best(int who, bool plays, Step step) {
    const Side side = board.seenBy(who);
    // A piece on the bar goes first.
    if (step.to <= step.from || step.from >= kBorneOff || (step.from != kBar && side.own[kBar] != 0) ||
        (step.to < kBorneOff && side.others[size_t(step.to)] > 1))
        return kNoWay;
    const std::array<int, 4> all = dice.left();
    std::array<int, 4> ways = {};
    std::array<std::array<int, 4>, 4> orders = {};
    for (size_t i = 0; i < ways.size(); ++i) {
        std::rotate_copy(all.begin(), all.begin() + ptrdiff_t(i), all.end(), orders[i].begin());
        ways[i] = follow(who, false, step, orders[i]);
    }
    const auto way = std::max_element(ways.begin(), ways.end());
    if (plays && *way != kNoWay)
        follow(who, true, step, orders[size_t(way - ways.begin())]);
    return *way;
}

bool Turn::canMove(int who, Step step) const {
    return Turn(*this).best(who, false, step) != kNoWay;
}

bool Turn::play(int who, Step step) {
    return best(who, true, step) != kNoWay;
}

void Turn::addPlays(int who, int first, int second, std::vector<Play> &out) const {
    if (first == 0)
        return;
    const Counts own = board.seenBy(who).own;
    for (int from = kBar; from < kBorneOff; ++from) {
        if (own[size_t(from)] == 0)
            continue;
        const Step step = {from, reach(from, first)};
        Turn after = *this;
        if (!after.play(who, step))
            continue;
        // The other die does this one too, and in its own turn.
        if (step.to - step.from != first && step.to - step.from == second)
            continue;
        after.board.move(who, step);
        const size_t before = out.size();
        const Counts then = after.board.seenBy(who).own;
        for (int point = kBar; point < kBorneOff && second != 0 && out.size() < kMostPlays; ++point) {
            const Step more = {point, reach(point, second)};
            if (then[size_t(point)] != 0 && after.canMove(who, more))
                out.push_back({step, more});
        }
        if (out.size() == before && out.size() < kMostPlays)
            out.push_back({step, {}});
    }
}

std::vector<Play> Turn::plays(int who) const {
    std::vector<Play> out;
    addPlays(who, dice.left()[0], dice.left()[1], out);
    addPlays(who, dice.left()[1], dice.left()[0], out);
    return out;
}

} // namespace reluva::director::battlegammon
