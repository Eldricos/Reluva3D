// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/game/solver.h"

#include "engines/tilepuzzle/game/solution.h"

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <queue>
#include <utility>
#include <vector>

namespace reluva::tilepuzzle {

namespace {

// How long waiting takes, as a move: short enough to slip past a creature.
constexpr int kWaitTicks = 5;
// Two rollers can hand the player back and forth for ever.
constexpr int kLongestMove = 60 * kTicksPerSecond;
constexpr int kTrust = 3; // in stillToDo: more finds a solution sooner, less a shorter one

// Plays one move, up to when the player can make another.
int play(World &world, Direction held) {
    const int start = world.ticks();
    world.tick(held);
    const auto waiting = [&] { return held == Direction::kNone && world.ticks() - start < kWaitTicks; };
    while (world.status() == Status::kPlaying && (!world.ready() || waiting()) && world.ticks() - start < kLongestMove)
        world.tick(held);
    return world.ticks() - start;
}

// Whether it's a boulder that a goal square could do with.
bool isLooseBoulder(const World &world, const Mover &m) {
    return !m.gone && m.kind == ThingKind::kBoulder && world.ground(m.x, m.y) != Ground::kGoal;
}

// How far the boulders are from the goal squares without one, in pushes, as if nothing were in the way.
int goalsToDo(const World &world) {
    constexpr int kEachGoal = 6;
    constexpr int kNoBoulder = 1000;
    if (world.goalsLeft() == 0)
        return 0;
    int all = 0;
    for (int y = 0; y < world.height(); ++y)
        for (int x = 0; x < world.width(); ++x) {
            if (world.ground(x, y) != Ground::kGoal)
                continue;
            int nearest = kNoBoulder;
            for (const Mover &m : world.movers()) {
                const int far = std::abs(m.x - x) + std::abs(m.y - y);
                if (!m.gone && m.kind == ThingKind::kBoulder && (far == 0 || isLooseBoulder(world, m)))
                    nearest = std::min(nearest, far);
            }
            all += nearest == 0 ? 0 : nearest + kEachGoal;
        }
    return all;
}

// How much of a level is still to do, in moves, roughly: which positions to
// try first. A guess that's too high costs only the shortest solution.
int stillToDo(const World &world) {
    constexpr int kFar = 1 << 20;
    constexpr int kEachGem = 12;
    constexpr int kEachKey = 8; // and thing to wear
    constexpr int kEachLever = 8;
    const int w = world.width();
    const auto cost = [&world](int x, int y, Direction d) {
        const Ground g = world.ground(x, y);
        if (g == Ground::kCrackedWall)
            return 40;
        if (g == Ground::kSecretDoor)
            return 1;
        if (isWall(g) || isBurrow(g) || (g == Ground::kExit && !world.exitOpen()))
            return kFar;
        if (!isOpenTo(g, turned(d, 2)) || !isOpenTo(world.ground(x - stepX(d), y - stepY(d)), d))
            return kFar;
        if (const Direction way = oneWayDirection(g); way != Direction::kNone && way != d)
            return kFar;
        if (g == Ground::kPit || g == Ground::kMine || world.holds(x, y) ||
            ((g == Ground::kWater || world.flow(x, y) != Direction::kNone) && !world.wears(ThingKind::kFlippers)) ||
            (world.burning(x, y) && !world.wears(ThingKind::kFireproofBoots)))
            return 12;
        if (const int color = doorColor(g); color >= 0)
            return world.keys(color) > 0 ? 1 : 20;
        if (isGate(g))
            return world.gateOpen(x, y) ? 1 : 12;
        return 1;
    };
    int errands = std::max(0, world.gemsLeft()) * kEachGem;
    for (int y = 0; y < world.height(); ++y)
        for (int x = 0; x < w; ++x)
            errands += keyColor(world.item(x, y)) >= 0 || isWorn(world.item(x, y)) ? kEachKey : 0;
    errands += goalsToDo(world);
    for (int y = 0; y < world.height(); ++y)
        for (int x = 0; x < w; ++x)
            errands += world.ground(x, y) == Ground::kLever && !world.pulled(x, y) ? kEachLever : 0;
    // Dijkstra's shortest way to the nearest gem, then to a boulder that's wanted, or to the exit once it's open.
    std::vector<bool> isLoose(size_t(w) * size_t(world.height()));
    for (const Mover &m : world.movers())
        if (isLooseBoulder(world, m))
            isLoose[size_t(m.y * w + m.x)] = true;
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
        if (world.exitOpen()       ? world.ground(x, y) == Ground::kExit
            : world.gemsLeft() > 0 ? world.item(x, y) == ThingKind::kGem
                                   : isLoose[size_t(at)])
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

Solver::Solver(const Level &level) : _steps{{0, Direction::kNone, 0}} {
    // The dark changes nothing but what's seen, and remembering that would only take room.
    Level lit = level;
    lit.dark = false;
    World world(lit);
    _worldSize = world.size();
    _seen.insert(world.hash());
    _open[0].push_back({std::move(world), 0, 0});
    _waiting = 1;
}

bool Solver::step() {
    if (_result.outcome != SolverResult::Outcome::kUnfinished)
        return false;
    if (_open.empty()) {
        _result.outcome = SolverResult::Outcome::kUnsolvable;
        return false;
    }
    const auto best = _open.begin();
    const Position at = std::move(best->second.front());
    best->second.pop_front();
    --_waiting;
    if (best->second.empty())
        _open.erase(best);
    for (Direction d : {Direction::kUp, Direction::kRight, Direction::kDown, Direction::kLeft, Direction::kNone}) {
        World world = at.world;
        const int ticks = play(world, d);
        if (world.status() == Status::kDied || (world.status() == Status::kPlaying && !world.ready()))
            continue;
        if (!_seen.insert(world.hash()).second)
            continue;
        _steps.push_back({at.step, d, ticks});
        _result.states = _seen.size();
        if (world.status() == Status::kWon) {
            finish();
            return false;
        }
        const int moves = at.moves + 1;
        _open[moves + kTrust * stillToDo(world)].push_back({std::move(world), _steps.size() - 1, moves});
        ++_waiting;
    }
    return true;
}

// The last step has won: writes down the way there.
void Solver::finish() {
    std::vector<Step> way;
    for (size_t i = _steps.size() - 1; i != 0; i = _steps[i].before)
        way.push_back(_steps[i]);
    Recording recording;
    for (auto s = way.rbegin(); s != way.rend(); ++s)
        for (int i = 0; i < s->ticks; ++i)
            recording.add(s->held);
    _result.outcome = SolverResult::Outcome::kSolved;
    _result.solution = recording.text();
}

size_t Solver::memory() const {
    constexpr size_t kEachSeen = 48; // a hash with its place in the set
    return _waiting * _worldSize + _seen.size() * kEachSeen + _steps.size() * sizeof(Step);
}

SolverResult solve(const Level &level, size_t maxStates) {
    Solver solver(level);
    while (solver.result().states < maxStates && solver.step()) {}
    return solver.result();
}

} // namespace reluva::tilepuzzle
