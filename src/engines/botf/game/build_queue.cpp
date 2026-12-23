// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/botf/game/build_queue.h"

namespace reluva::botf {

namespace {

bool sameBuild(const QueuedBuild &a, const QueuedBuild &b) {
    if (a.buildOrder != b.buildOrder)
        return false;
    if (a.buildOrder == 1)
        return a.building == b.building;
    return a.buildOrder != 3 || a.ship == b.ship;
}

bool tradeGoodsOnly(const SavedSystem &s) {
    return s.queue.empty() || (s.queue.size() == 1 && s.queue[0].buildOrder == kBuildTradeGoods);
}

// What the system builds now is the queue's first item, in its own
// fields and in the empire's economy order for it, as the tutorials keep
// them. A new first item isn't bought yet.
void firstChanged(SavedGame &game, int system) {
    SavedSystem &s = game.galaxy.systems[size_t(system)];
    const QueuedBuild first = s.queue.empty() ? QueuedBuild{kBuildTradeGoods} : s.queue[0];
    s.buildOrder = first.buildOrder;
    if (first.buildOrder == 1)
        s.building = first.building;
    else if (first.buildOrder == 3)
        s.ship = first.ship;
    s.buying = false;
    for (SavedOrder &o : game.orders)
        if (o.type == int(SavedOrder::Type::kEconomy) && o.system == system && o.race == game.summary.empire) {
            o.buy = 0;
            o.buildOrder = first.buildOrder;
            o.building = first.buildOrder == 1 ? first.building : -1;
            o.ship = first.buildOrder == 3 ? first.ship : -1;
        }
}

} // namespace

bool queueBuild(SavedGame &game, int system, const QueuedBuild &item) {
    if (system < 0 || size_t(system) >= game.galaxy.systems.size())
        return false;
    SavedSystem &s = game.galaxy.systems[size_t(system)];
    QueuedBuild one = item;
    one.count = 1;
    if (tradeGoodsOnly(s) && item.buildOrder != kBuildTradeGoods) {
        s.queue = {one};
        firstChanged(game, system);
        return true;
    }
    if (!s.queue.empty() && sameBuild(s.queue.back(), one)) {
        // Trade goods aren't counted.
        if (one.buildOrder != kBuildTradeGoods)
            ++s.queue.back().count;
        return one.buildOrder != kBuildTradeGoods;
    }
    if (s.queue.size() >= size_t(kQueueItems))
        return false;
    s.queue.push_back(one);
    if (s.queue.size() == 1)
        firstChanged(game, system);
    return true;
}

bool unqueueBuild(SavedGame &game, int system, int index) {
    if (system < 0 || size_t(system) >= game.galaxy.systems.size())
        return false;
    SavedSystem &s = game.galaxy.systems[size_t(system)];
    if (index < 0 || size_t(index) >= s.queue.size() || tradeGoodsOnly(s))
        return false;
    s.queue.erase(s.queue.begin() + index);
    if (s.queue.empty())
        s.queue.push_back({kBuildTradeGoods});
    if (index == 0)
        firstChanged(game, system);
    return true;
}

} // namespace reluva::botf
