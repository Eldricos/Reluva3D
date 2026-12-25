// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/game/check.h"

#include <algorithm>
#include <array>
#include <utility>

namespace reluva::tilepuzzle {

namespace {

// The cells the player could get to if every door, gate and stretch of
// water were open, and every cracked wall blown up if there's a keg: what's
// outside is out of reach however the level is played.
std::vector<bool> reachable(const Level &level) {
    std::vector<bool> seen(size_t(level.width()) * size_t(level.height()));
    std::vector<std::pair<int, int>> open;
    const bool kegs = level.count(ThingKind::kKeg) > 0;
    const auto visit = [&](int x, int y, Direction d) {
        if (!level.inside(x, y))
            return;
        const Ground g = level.ground(x, y);
        if (isBurrow(g) || (isWall(g) && !(g == Ground::kCrackedWall && kegs)))
            return;
        if (const Direction way = oneWayDirection(g); d != Direction::kNone && way != Direction::kNone && way != d)
            return;
        const size_t i = size_t(y) * size_t(level.width()) + size_t(x);
        if (seen[i])
            return;
        seen[i] = true;
        open.emplace_back(x, y);
    };
    for (int y = 0; y < level.height(); ++y)
        for (int x = 0; x < level.width(); ++x)
            if (level.thing(x, y).kind == ThingKind::kPlayer)
                visit(x, y, Direction::kNone);
    while (!open.empty()) {
        const auto [x, y] = open.back();
        open.pop_back();
        for (Direction d : kDirections)
            visit(x + stepX(d), y + stepY(d), d);
        int toX = 0;
        int toY = 0;
        if (level.ground(x, y) == Ground::kTeleporter && level.leadsTo(x, y, toX, toY))
            visit(toX, toY, Direction::kNone);
    }
    return seen;
}

} // namespace

std::vector<Problem> checkLevel(const Level &level) {
    std::vector<Problem> problems;
    std::array<int, size_t(Ground::kCount)> grounds{};
    std::array<bool, kLinkColors> controls{};
    // What does nothing, or does nothing else, until it's worked.
    std::array<bool, kLinkColors> gates{};
    std::array<bool, kLinkColors> burrows{};
    std::array<bool, kLinkColors> golems{};
    std::array<bool, kLinkColors> openBurrows{};
    std::array<int, kLinkColors> teleporters{};
    bool silent = false; // a sign with nothing to say
    const std::vector<bool> reach = reachable(level);
    int gemsInReach = 0;
    int gemsOut = 0;
    bool exitInReach = false;
    bool buried = false;
    for (int y = 0; y < level.height(); ++y)
        for (int x = 0; x < level.width(); ++x) {
            const Ground g = level.ground(x, y);
            const ThingKind kind = level.thing(x, y).kind;
            const bool in = reach[size_t(y) * size_t(level.width()) + size_t(x)];
            ++grounds[size_t(g)];
            if (g == Ground::kGateShut || g == Ground::kGateOpen)
                gates[size_t(level.linkColor(x, y))] = true;
            else if (g == Ground::kSwitch || g == Ground::kPlate)
                controls[size_t(level.linkColor(x, y))] = true;
            else if (g == Ground::kBurrowShut)
                burrows[size_t(level.linkColor(x, y))] = true;
            else if (g == Ground::kBurrowOpen)
                openBurrows[size_t(level.linkColor(x, y))] = true;
            else if (g == Ground::kTeleporter)
                ++teleporters[size_t(level.linkColor(x, y))];
            if (kind == ThingKind::kGolem)
                golems[level.thing(x, y).linkColor] = true;
            silent |= g == Ground::kSign && level.signText(x, y).empty();
            exitInReach |= in && g == Ground::kExit;
            if (kind == ThingKind::kGem)
                ++(in ? gemsInReach : gemsOut);
            buried |= kind != ThingKind::kNone && isWall(g);
        }
    const auto has = [&grounds](Ground g) { return grounds[size_t(g)] > 0; };

    const int players = level.count(ThingKind::kPlayer);
    if (players == 0)
        problems.push_back({"There's no player.", true});
    else if (players > 1)
        problems.push_back({"There's more than one player.", true});
    if (!has(Ground::kExit))
        problems.push_back({"There's no exit.", true});
    else if (players == 1 && !exitInReach)
        problems.push_back({"The exit is walled off from the player.", true});
    if (players == 1 && level.gemsToOpen() > gemsInReach)
        problems.push_back({"The exit needs " + std::to_string(level.gemsToOpen()) +
                                " gems, but the player can reach " + std::to_string(gemsInReach) + ".",
                            true});
    else if (players == 1 && gemsOut > 0)
        problems.push_back({"Some gems are walled off from the player."});
    if (buried)
        problems.push_back({"Something is inside a wall."});
    for (int c = 0; c < kKeyColors; ++c) {
        const Ground door = Ground(int(Ground::kDoorRed) + c);
        const ThingKind key = ThingKind(int(ThingKind::kKeyRed) + c);
        const int keys = level.count(key);
        if (has(door) && keys == 0)
            problems.push_back({std::string(info(door).name) + ": there's no key for it."});
        else if (keys > 0 && !has(door))
            problems.push_back({std::string(info(key).name) + ": there's no door for it."});
    }
    for (size_t c = 0; c < size_t(kLinkColors); ++c) {
        const std::string color = kLinkNames[c];
        for (const auto &[there, what] :
             {std::pair(gates[c], " gate"), std::pair(burrows[c], " burrow"), std::pair(golems[c], " golem")})
            if (there && !controls[c])
                problems.push_back({color + what + ": no switch or plate has its colour."});
        if (controls[c] && !gates[c] && !burrows[c] && !golems[c] && !openBurrows[c])
            problems.push_back({color + " switch or plate: it works nothing, for want of its colour."});
        if (teleporters[c] == 1)
            problems.push_back({color + " teleporter: there's no other of its colour to go to."});
    }
    if (has(Ground::kCrackedWall) && level.count(ThingKind::kKeg) == 0)
        problems.push_back({"There's a cracked wall, but no powder keg."});
    if (silent)
        problems.push_back({"A sign has no message, and the level has no hint."});
    if (!has(Ground::kSign) && !level.hint.empty())
        problems.push_back({"The level has a hint, but no sign to read it on."});
    std::stable_sort(problems.begin(), problems.end(),
                     [](const Problem &a, const Problem &b) { return a.fatal && !b.fatal; });
    return problems;
}

} // namespace reluva::tilepuzzle
