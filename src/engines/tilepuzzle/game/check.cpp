// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/game/check.h"

#include <algorithm>
#include <array>
#include <string>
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
    std::array<bool, kLinkColors> worked{}; // has something to work
    std::array<int, kLinkColors> teleporters{};
    const std::vector<bool> reach = reachable(level);
    const auto inReach = [&](int x, int y) { return reach[size_t(y) * size_t(level.width()) + size_t(x)]; };
    for (int y = 0; y < level.height(); ++y)
        for (int x = 0; x < level.width(); ++x) {
            const Ground g = level.ground(x, y);
            const size_t color = size_t(level.linkColor(x, y));
            ++grounds[size_t(g)];
            controls[color] |= g == Ground::kSwitch || g == Ground::kPlate;
            worked[color] |= g == Ground::kGateShut || g == Ground::kGateOpen || isBurrow(g);
            teleporters[color] += g == Ground::kTeleporter ? 1 : 0;
            if (const Thing t = level.thing(x, y); t.kind == ThingKind::kGolem)
                worked[t.linkColor] = true;
        }
    const auto has = [&grounds](Ground g) { return grounds[size_t(g)] > 0; };
    const auto add = [&problems](std::string text, std::vector<Cell> cells = {}, bool fatal = false) {
        problems.push_back({std::move(text), fatal, std::move(cells)});
    };
    const auto cellsWhere = [&level](const auto &picks) {
        std::vector<Cell> cells;
        for (int y = 0; y < level.height(); ++y)
            for (int x = 0; x < level.width(); ++x)
                if (picks(x, y))
                    cells.push_back({x, y});
        return cells;
    };
    const auto grounded = [&](Ground g) { return cellsWhere([&](int x, int y) { return level.ground(x, y) == g; }); };
    const auto holding = [&](ThingKind kind) {
        return cellsWhere([&](int x, int y) { return level.thing(x, y).kind == kind; });
    };

    const std::vector<Cell> players = holding(ThingKind::kPlayer);
    if (players.empty())
        add("There's no player.", {}, true);
    else if (players.size() > 1)
        add("There's more than one player.", players, true);
    const std::vector<Cell> exits = grounded(Ground::kExit);
    if (exits.empty())
        add("There's no exit.", {}, true);
    else if (players.size() == 1 &&
             std::none_of(exits.begin(), exits.end(), [&](const Cell &c) { return inReach(c.x, c.y); }))
        add("The exit is walled off from the player.", exits, true);
    const std::vector<Cell> gemsOut =
        cellsWhere([&](int x, int y) { return level.thing(x, y).kind == ThingKind::kGem && !inReach(x, y); });
    const int gemsInReach = level.count(ThingKind::kGem) - int(gemsOut.size());
    if (players.size() == 1 && level.gemsToOpen() > gemsInReach)
        add("The exit needs " + std::to_string(level.gemsToOpen()) + " gems, but the player can reach " +
                std::to_string(gemsInReach) + ".",
            gemsOut, true);
    else if (players.size() == 1 && !gemsOut.empty())
        add("Some gems are walled off from the player.", gemsOut);
    if (std::vector<Cell> buried = cellsWhere(
            [&](int x, int y) { return level.thing(x, y).kind != ThingKind::kNone && isWall(level.ground(x, y)); });
        !buried.empty())
        add("Something is inside a wall.", std::move(buried));
    for (int c = 0; c < kKeyColors; ++c) {
        const Ground door = Ground(int(Ground::kDoorRed) + c);
        const ThingKind key = ThingKind(int(ThingKind::kKeyRed) + c);
        const int keys = level.count(key);
        if (has(door) && keys == 0)
            add(std::string(info(door).name) + ": there's no key for it.", grounded(door));
        else if (keys > 0 && !has(door))
            add(std::string(info(key).name) + ": there's no door for it.", holding(key));
    }
    for (int c = 0; c < kLinkColors; ++c) {
        const std::string color = kLinkNames[size_t(c)];
        const auto linked = [&](const auto &picks) {
            return cellsWhere([&](int x, int y) { return level.linkColor(x, y) == c && picks(level.ground(x, y)); });
        };
        if (!controls[size_t(c)]) {
            // An open burrow does without: it only shuts when it's worked.
            const std::pair<std::vector<Cell>, const char *> idle[] = {
                {linked([](Ground g) { return g == Ground::kGateShut || g == Ground::kGateOpen; }), " gate"},
                {linked([](Ground g) { return g == Ground::kBurrowShut; }), " burrow"},
                {cellsWhere([&](int x, int y) {
                     const Thing t = level.thing(x, y);
                     return t.kind == ThingKind::kGolem && t.linkColor == c;
                 }),
                 " golem"}};
            for (const auto &[cells, what] : idle)
                if (!cells.empty())
                    add(color + what + ": no switch or plate has its colour.", cells);
        } else if (!worked[size_t(c)]) {
            add(color + " switch or plate: it works nothing, for want of its colour.",
                linked([](Ground g) { return g == Ground::kSwitch || g == Ground::kPlate; }));
        }
        if (teleporters[size_t(c)] == 1)
            add(color + " teleporter: there's no other of its colour to go to.",
                linked([](Ground g) { return g == Ground::kTeleporter; }));
    }
    if (has(Ground::kCrackedWall) && level.count(ThingKind::kKeg) == 0)
        add("There's a cracked wall, but no powder keg.", grounded(Ground::kCrackedWall));
    if (std::vector<Cell> silent = cellsWhere(
            [&](int x, int y) { return level.ground(x, y) == Ground::kSign && level.signText(x, y).empty(); });
        !silent.empty())
        add("A sign has no message, and the level has no hint.", std::move(silent));
    if (!has(Ground::kSign) && !level.hint.empty())
        add("The level has a hint, but no sign to read it on.");
    std::stable_sort(problems.begin(), problems.end(),
                     [](const Problem &a, const Problem &b) { return a.fatal && !b.fatal; });
    return problems;
}

} // namespace reluva::tilepuzzle
