// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/game/solver.h"

#include "engines/tilepuzzle/game/solution.h"
#include "engines/tilepuzzle/game/world.h"

#include <algorithm>
#include <deque>
#include <functional>
#include <map>
#include <queue>
#include <unordered_set>
#include <utility>
#include <vector>

namespace reluva::tilepuzzle {

namespace {

// How long waiting takes, as a move: short enough to slip past a creature.
constexpr int kWaitTicks = 5;
// Two rollers can hand the player back and forth for ever.
constexpr int kLongestMove = 60 * kTicksPerSecond;

struct Step {
    size_t before;
    Direction held;
    int ticks;
};

// Plays one move, up to when the player can make another.
int play(World &world, Direction held) {
    const int start = world.ticks();
    world.tick(held);
    const auto waiting = [&] { return held == Direction::kNone && world.ticks() - start < kWaitTicks; };
    while (world.status() == Status::kPlaying && (!world.ready() || waiting()) && world.ticks() - start < kLongestMove)
        world.tick(held);
    return world.ticks() - start;
}

// How much of a level is still to do, in moves, roughly: which positions to
// try first. A guess that's too high costs only the shortest solution.
int stillToDo(const World &world) {
    constexpr int kFar = 1 << 20;
    constexpr int kEachGem = 12;
    constexpr int kEachKey = 8; // and thing to wear
    const int w = world.width();
    const auto cost = [&world](int x, int y, Direction d) {
        const Ground g = world.ground(x, y);
        if (g == Ground::kCrackedWall)
            return 40;
        if (isWall(g) || isBurrow(g) || (g == Ground::kExit && !world.exitOpen()))
            return kFar;
        if (const Direction way = oneWayDirection(g); way != Direction::kNone && way != d)
            return kFar;
        if (g == Ground::kPit || (g == Ground::kWater && !world.wears(ThingKind::kFlippers)))
            return 12;
        if (const int color = doorColor(g); color >= 0)
            return world.keys(color) > 0 ? 1 : 20;
        if (g == Ground::kGateShut || g == Ground::kGateOpen)
            return world.gateOpen(x, y) ? 1 : 12;
        return 1;
    };
    int errands = std::max(0, world.gemsLeft()) * kEachGem;
    for (int y = 0; y < world.height(); ++y)
        for (int x = 0; x < w; ++x)
            errands += keyColor(world.item(x, y)) >= 0 || isWorn(world.item(x, y)) ? kEachKey : 0;
    // Dijkstra's shortest way to the nearest gem, or to the exit once it's open.
    std::vector<int> best(size_t(w) * size_t(world.height()), kFar);
    using Place = std::pair<int, int>; // the way so far, and the cell's index
    std::priority_queue<Place, std::vector<Place>, std::greater<>> open;
    const auto start = world.player().y * w + world.player().x;
    best[size_t(start)] = 0;
    open.push({0, start});
    while (!open.empty()) {
        const auto [far, at] = open.top();
        open.pop();
        if (far > best[size_t(at)])
            continue;
        const int x = at % w;
        const int y = at / w;
        if (world.exitOpen() ? world.ground(x, y) == Ground::kExit : world.item(x, y) == ThingKind::kGem)
            return far + errands;
        int toX = 0;
        int toY = 0;
        if (world.leadsTo(x, y, toX, toY) && far < best[size_t(toY * w + toX)]) {
            best[size_t(toY * w + toX)] = far;
            open.push({far, toY * w + toX});
        }
        for (Direction d : kDirections) {
            const int nx = x + stepX(d);
            const int ny = y + stepY(d);
            if (!world.inside(nx, ny))
                continue;
            const int to = far + cost(nx, ny, d);
            if (to < kFar && to < best[size_t(ny * w + nx)]) {
                best[size_t(ny * w + nx)] = to;
                open.push({to, ny * w + nx});
            }
        }
    }
    return kFar;
}

} // namespace

SolverResult solve(const Level &level, size_t maxStates) {
    // Positions wait in lists by how good they look, each list oldest first.
    struct Position {
        World world;
        size_t step;
        int moves;
    };
    constexpr int kTrust = 3; // in stillToDo: more finds a solution sooner, less a shorter one
    std::vector<Step> steps{{0, Direction::kNone, 0}};
    std::unordered_set<uint64_t> seen;
    std::map<int, std::deque<Position>> open;
    const World first(level);
    open[0].push_back({first, 0, 0});
    seen.insert(first.hash());
    SolverResult result;
    while (!open.empty()) {
        const auto best = open.begin();
        const Position at = std::move(best->second.front());
        best->second.pop_front();
        if (best->second.empty())
            open.erase(best);
        for (Direction d : {Direction::kUp, Direction::kRight, Direction::kDown, Direction::kLeft, Direction::kNone}) {
            World world = at.world;
            const int ticks = play(world, d);
            if (world.status() == Status::kDied || (world.status() == Status::kPlaying && !world.ready()))
                continue;
            if (!seen.insert(world.hash()).second)
                continue;
            steps.push_back({at.step, d, ticks});
            result.states = seen.size();
            if (world.status() == Status::kWon) {
                std::vector<Step> way;
                for (size_t i = steps.size() - 1; i != 0; i = steps[i].before)
                    way.push_back(steps[i]);
                Recording recording;
                for (auto s = way.rbegin(); s != way.rend(); ++s)
                    for (int i = 0; i < s->ticks; ++i)
                        recording.add(s->held);
                result.outcome = SolverResult::Outcome::kSolved;
                result.solution = recording.text();
                result.moves = int(way.size());
                return result;
            }
            if (seen.size() >= maxStates)
                return result;
            const int moves = at.moves + 1;
            open[moves + kTrust * stillToDo(world)].push_back({std::move(world), steps.size() - 1, moves});
        }
    }
    result.outcome = SolverResult::Outcome::kUnsolvable;
    return result;
}

} // namespace reluva::tilepuzzle
