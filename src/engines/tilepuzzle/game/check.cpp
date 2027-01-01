// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/game/check.h"

#include "common/text.h"

#include <algorithm>
#include <array>
#include <string>
#include <utility>

namespace reluva::tilepuzzle {

namespace {

struct Reach {
    std::vector<bool> cells;
    std::vector<Cell> shut; // gem gates that the gems before them don't open
};

// The cells the player could get to if every door, gate, fire and stretch of
// water were open, and every cracked wall blown up if there's a keg: what's
// outside is out of reach however the level is played. Gem gates only open
// for the gems that can be got before them.
Reach reachable(const Level &level) {
    std::vector<bool> seen(size_t(level.width()) * size_t(level.height()));
    std::vector<std::pair<int, int>> open;
    const bool kegs = level.count(ThingKind::kKeg) > 0;
    const auto visit = [&](int x, int y, Direction d) {
        if (!level.inside(x, y))
            return;
        const Ground g = level.ground(x, y);
        if (isBurrow(g) || (isWall(g) && g != Ground::kSecretDoor && !(g == Ground::kCrackedWall && kegs)))
            return;
        if (const Direction way = oneWayDirection(g); d != Direction::kNone && way != Direction::kNone && way != d)
            return;
        if (d != Direction::kNone && (level.hasThinWall(x, y, turned(d, 2)) || !isOpenTo(g, turned(d, 2)) ||
                                      !isOpenTo(level.ground(x - stepX(d), y - stepY(d)), d)))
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
    int gems = 0;
    std::vector<Cell> gates; // come to, but still shut
    while (true) {
        if (open.empty()) {
            const auto next = std::find_if(gates.begin(), gates.end(),
                                           [&](const Cell &c) { return level.gateGems(c.x, c.y) <= gems; });
            if (next == gates.end())
                break;
            open.emplace_back(next->x, next->y);
            gates.erase(next);
        }
        const auto [x, y] = open.back();
        open.pop_back();
        if (level.ground(x, y) == Ground::kGemGate && level.gateGems(x, y) > gems) {
            gates.push_back({x, y});
            continue;
        }
        gems += level.thing(x, y).kind == ThingKind::kGem ? 1 : 0;
        for (Direction d : kDirections)
            visit(x + stepX(d), y + stepY(d), d);
        int toX = 0;
        int toY = 0;
        if (level.ground(x, y) == Ground::kTeleporter && level.leadsTo(x, y, toX, toY))
            visit(toX, toY, Direction::kNone);
    }
    return {std::move(seen), std::move(gates)};
}

// What a hub belongs to.
struct Hub {
    const std::vector<std::string> &levels; // their files
    size_t chapters;
};

// Looks at where a hub's doors lead, and for levels that none does.
void checkDoors(const Level &level, const Hub &hub, const std::vector<bool> &reach, std::vector<Problem> &problems) {
    std::vector<Cell> unset;
    std::vector<Cell> gone;
    std::vector<Cell> walled;
    std::vector<bool> found(hub.levels.size());
    for (int y = 0; y < level.height(); ++y)
        for (int x = 0; x < level.width(); ++x) {
            if (level.ground(x, y) != Ground::kLevelDoor)
                continue;
            const std::string file = level.door(x, y);
            const auto at = std::find_if(hub.levels.begin(), hub.levels.end(), [&file](const std::string &known) {
                return text::equalsIgnoreCase(known, file);
            });
            if (at != hub.levels.end())
                found[size_t(at - hub.levels.begin())] = true;
            else
                (file.empty() ? unset : gone).push_back({x, y});
            if (!reach[size_t(y) * size_t(level.width()) + size_t(x)])
                walled.push_back({x, y});
        }
    if (!walled.empty() && level.count(ThingKind::kPlayer) == 1)
        problems.push_back({"A level door is walled off from the player.", false, std::move(walled)});
    if (!unset.empty())
        problems.push_back({"A level door has no level: click it with its tile to pick one.", false, std::move(unset)});
    if (!gone.empty())
        problems.push_back({"A door's level isn't in the game.", false, std::move(gone)});
    const auto without = std::count(found.begin(), found.end(), false);
    if (without > 0)
        problems.push_back({"No door leads to " +
                                hub.levels[size_t(std::find(found.begin(), found.end(), false) - found.begin())] +
                                (without > 1 ? ", nor to " + std::to_string(without - 1) + " more." : "."),
                            false});
}

// `hub` is null for a level that's played to be won.
std::vector<Problem> check(const Level &level, const Hub *hub) {
    std::vector<Problem> problems;
    std::array<int, size_t(Ground::kCount)> grounds{};
    std::array<bool, kLinkColors> controls{};
    std::array<bool, kLinkColors> worked{}; // has something to work
    std::array<int, kLinkColors> teleporters{};
    const Reach reach = reachable(level);
    const auto inReach = [&](int x, int y) { return reach.cells[size_t(y) * size_t(level.width()) + size_t(x)]; };
    for (int y = 0; y < level.height(); ++y)
        for (int x = 0; x < level.width(); ++x) {
            const Ground g = level.ground(x, y);
            const size_t color = size_t(level.linkColor(x, y));
            ++grounds[size_t(g)];
            controls[color] |= isControl(g);
            worked[color] |= g == Ground::kGateShut || g == Ground::kGateOpen || isBurrow(g) || isJets(g) ||
                             isTrap(g) || makerDirection(g) != Direction::kNone ||
                             spearDirection(g) != Direction::kNone;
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
    if (hub != nullptr)
        checkDoors(level, *hub, reach.cells, problems);
    else if (has(Ground::kLevelDoor))
        add("A level door leads nowhere here: only those in the game's hub do.", grounded(Ground::kLevelDoor));
    if (exits.empty() && hub == nullptr)
        add("There's no exit.", {}, true);
    else if (!exits.empty() && players.size() == 1 &&
             std::none_of(exits.begin(), exits.end(), [&](const Cell &c) { return inReach(c.x, c.y); }))
        add("The exit is walled off from the player.", exits, true);
    const std::vector<Cell> gemsOut =
        cellsWhere([&](int x, int y) { return level.thing(x, y).kind == ThingKind::kGem && !inReach(x, y); });
    const bool wanted = hub == nullptr || !exits.empty();
    const int gemsInReach = level.count(ThingKind::kGem) - int(gemsOut.size());
    if (players.size() == 1 && wanted && level.gemsToOpen() > gemsInReach)
        add("The exit needs " + std::to_string(level.gemsToOpen()) + " gems, but the player can reach " +
                std::to_string(gemsInReach) + ".",
            gemsOut, true);
    else if (players.size() == 1 && !gemsOut.empty())
        add("Some gems are walled off from the player.", gemsOut);
    const std::vector<Cell> makers =
        cellsWhere([&](int x, int y) { return makerDirection(level.ground(x, y)) != Direction::kNone; });
    if (const std::vector<Cell> goals = grounded(Ground::kGoal);
        wanted && makers.empty() && int(goals.size()) > level.count(ThingKind::kBoulder))
        add("There are more goal squares than boulders.", goals, true);
    if (std::vector<Cell> out = cellsWhere([&](int x, int y) {
            return level.ground(x, y) == Ground::kGoal && level.thing(x, y).kind != ThingKind::kBoulder &&
                   !inReach(x, y);
        });
        players.size() == 1 && !out.empty())
        add("Some goal squares are walled off from the player.", std::move(out));
    if (std::vector<Cell> out =
            cellsWhere([&](int x, int y) { return level.thing(x, y).kind == ThingKind::kTreasure && !inReach(x, y); });
        players.size() == 1 && !out.empty())
        add("Some treasures are walled off from the player.", std::move(out));
    if (players.size() == 1 && !reach.shut.empty())
        add("A gem gate takes more gems than there are to find before it.", reach.shut);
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
        // A chapter works its colour in the hub, as a switch would.
        const bool byChapter = hub != nullptr && size_t(c) < hub->chapters;
        if (!controls[size_t(c)] && !byChapter) {
            // An open burrow does without: it only shuts when it's worked.
            const std::pair<std::vector<Cell>, const char *> idle[] = {
                {linked([](Ground g) { return g == Ground::kGateShut || g == Ground::kGateOpen; }), " gate"},
                {linked([](Ground g) { return g == Ground::kBurrowShut; }), " burrow"},
                {linked(isJets), " fire jet"},
                {linked(isTrap), " trap"},
                {cellsWhere([&](int x, int y) {
                     const Thing t = level.thing(x, y);
                     return t.kind == ThingKind::kGolem && t.linkColor == c;
                 }),
                 " golem"}};
            for (const auto &[cells, what] : idle)
                if (!cells.empty())
                    add(color + what + ": no switch, plate, lever or crystal has its colour.", cells);
        } else if (controls[size_t(c)] && !worked[size_t(c)]) {
            add(color + " switch, plate, lever or crystal: it works nothing, for want of its colour.",
                linked(isControl));
        }
        if (teleporters[size_t(c)] == 1)
            add(color + " teleporter: there's no other of its colour to go to.",
                linked([](Ground g) { return g == Ground::kTeleporter; }));
    }
    if (std::vector<Cell> burned = cellsWhere([&](int x, int y) {
            const ThingKind kind = level.thing(x, y).kind;
            const Ground g = level.ground(x, y);
            return (kind == ThingKind::kPlayer || isCreature(kind)) && (g == Ground::kFire || g == Ground::kJetsOn);
        });
        !burned.empty())
        add("What starts in a fire burns at once.", std::move(burned));
    if (!level.dark && level.count(ThingKind::kLantern) > 0)
        add("There's a lantern, but the level isn't dark.", holding(ThingKind::kLantern));
    if (has(Ground::kThief) && cellsWhere([&](int x, int y) { return isWorn(level.thing(x, y).kind); }).empty())
        add("There's a thief, but nothing to wear that he could take.", grounded(Ground::kThief));
    const std::vector<Cell> lamps =
        cellsWhere([&](int x, int y) { return lampDirection(level.ground(x, y)) != Direction::kNone; });
    if (has(Ground::kCrystal) && lamps.empty())
        add("There's a crystal, but no lamp to light it.", grounded(Ground::kCrystal));
    else if (!has(Ground::kCrystal) && !lamps.empty())
        add("There's a lamp, but no crystal for its light.", lamps);
    const auto facingWalls = [&](Direction (*wayOf)(Ground)) {
        return cellsWhere([&](int x, int y) {
            const Direction d = wayOf(level.ground(x, y));
            const int toX = x + stepX(d);
            const int toY = y + stepY(d);
            return d != Direction::kNone &&
                   (!level.inside(toX, toY) || level.hasThinWall(x, y, d) || isWall(level.ground(toX, toY)));
        });
    };
    if (std::vector<Cell> blocked = facingWalls(makerDirection); !blocked.empty())
        add("A boulder maker has a wall in front of it.", std::move(blocked));
    if (std::vector<Cell> blocked = facingWalls(spearDirection); !blocked.empty())
        add("A spear has a wall in front of it.", std::move(blocked));
    if (std::vector<Cell> away = cellsWhere([&](int x, int y) {
            return level.ground(x, y) == Ground::kLever &&
                   std::none_of(kDirections.begin(), kDirections.end(), [&](Direction d) {
                       const int nx = x + stepX(d);
                       const int ny = y + stepY(d);
                       return level.inside(nx, ny) && !level.hasThinWall(x, y, d) && inReach(nx, ny);
                   });
        });
        players.size() == 1 && !away.empty())
        add("A lever is where the player can't get to it.", std::move(away));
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

} // namespace

std::vector<Problem> checkLevel(const Level &level) {
    return check(level, nullptr);
}

std::vector<Problem> checkHub(const Level &hub, const std::vector<std::string> &levels, size_t chapters) {
    const Hub of{levels, chapters};
    return check(hub, &of);
}

} // namespace reluva::tilepuzzle
