// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The checks every native binding adapter must pass (the rules in
// docs/gameplay-integration.md, "Stage 4 native controls: groups, rules and
// decisions"), run by each engine's tests against its own adapter, so an
// engine built alone still runs them.

#pragma once

#include "common/config.h"
#include "common/input_actions.h"
#include "common/native_binding_sync.h"
#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace reluva::test {

/** An engine's native adapter, over a store of its own for the test. */
struct NativeBindingFixture {
    std::string name; ///< for the files the checks make
    std::vector<input::Action> actions;
    /** A fresh adapter over the store, as a session opens one. */
    std::function<std::unique_ptr<input::NativeBindingAdapter>()> open;
    /** The store as it is, to see that a refused write left it alone. */
    std::function<std::string()> stored;
    /** Gives `action` these keys in the store, as the game's own menu would. */
    std::function<void(const std::vector<std::string> &)> setBehind;
    std::string action; ///< a binding key the adapter reads
    /** Keys nothing holds, as launcher lists. */
    std::vector<std::string> freeKeys;
    /** Another set of keys nothing holds, different from freeKeys. */
    std::vector<std::string> otherFreeKeys;
    /** Keys a command no action owns holds. */
    std::vector<std::string> takenKeys;
    /** False where the game has no empty binding: `spareKeys`, free too, stand in for one. */
    bool unbinds = true;
    std::vector<std::string> spareKeys;
};

inline bool sameBindingKeys(std::vector<std::string> a, std::vector<std::string> b) {
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    return a == b;
}

/** The adapter alone: what it reads, what it refuses, what it writes and takes back. */
inline void checkNativeAdapter(const NativeBindingFixture &f) {
    const auto adapter = f.open();
    const auto before = adapter->readBindings();
    CHECK(before.count(f.action));
    std::set<std::string> known;
    for (const auto &action : f.actions)
        known.insert(input::bindingKey(action));
    for (const auto &[key, tokens] : before)
        CHECK(known.count(key) && input::validBindingList(tokens));
    CHECK(adapter->storageUnchanged());

    // Every refusal leaves the store as it was.
    const auto store = f.stored();
    auto refused = [&](const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) {
        CHECK(!adapter->canApplyBindings(expected, changes));
        CHECK(!adapter->applyBindings(expected, changes));
        CHECK(f.stored() == store);
    };
    auto stale = before;
    stale[f.action] = f.otherFreeKeys;
    refused(stale, {{f.action, f.freeKeys}});
    refused(before, {{f.action, f.takenKeys}});
    refused(before, {{"binding.none.none", f.freeKeys}});
    refused(before, {{f.action, {f.freeKeys.front(), f.freeKeys.front()}}});
    CHECK(adapter->readBindings() == before);

    // Explicitly unbound is written as unbound, the other actions untouched;
    // where there's no such thing, refused.
    if (!f.unbinds)
        refused(before, {{f.action, {}}});
    const auto cleared = f.unbinds ? std::vector<std::string>{} : f.spareKeys;
    CHECK(adapter->canApplyBindings(before, {{f.action, cleared}}));
    CHECK(adapter->applyBindings(before, {{f.action, cleared}}));
    adapter->finishTransaction();
    auto unbound = before;
    unbound[f.action] = cleared;
    CHECK(adapter->readBindings() == unbound);
    CHECK(f.open()->readBindings() == unbound);

    // Moved, then taken back within the transaction.
    CHECK(adapter->applyBindings(unbound, {{f.action, f.freeKeys}}));
    const auto moved = adapter->readBindings();
    CHECK(sameBindingKeys(moved.at(f.action), f.freeKeys));
    CHECK(adapter->rollbackBindings(moved, unbound));
    adapter->finishTransaction();
    CHECK(adapter->readBindings() == unbound);
    CHECK(f.open()->readBindings() == unbound);

    // Changed behind its back: what it read is stale, and nothing is written.
    f.setBehind(f.otherFreeKeys);
    const auto edited = f.stored();
    const auto fresh = f.open();
    CHECK(sameBindingKeys(fresh->readBindings().at(f.action), f.otherFreeKeys));
    CHECK(!fresh->applyBindings(unbound, {{f.action, f.freeKeys}}));
    CHECK(f.stored() == edited);
    f.setBehind(before.at(f.action));
}

/** The session policy over the adapter and a launcher store in `tmp`. */
inline void checkNativeSynchronization(const std::filesystem::path &tmp, const NativeBindingFixture &f) {
    const auto path = tmp / (f.name + "-sync.ini");
    std::filesystem::remove(path);
    Config config;
    CHECK(!config.load(path));
    const std::string game = "game";
    const std::string other = "other";
    for (const auto &target : {game, other})
        config.set(target, "engine", "test");
    config.set(other, f.action, "key:F9");
    CHECK(!config.save());
    const auto otherBefore = config.values(other);
    input::ConfigBindingAdapter launcher(config, game, f.actions);
    std::set<std::string> invalid;
    bool blocked = false;
    auto sync = [&](bool entering) {
        return input::synchronizeNativeBindings(config, game, f.actions, *f.open(), entering, blocked);
    };

    // Nothing enrolled: nothing happens.
    const auto store = f.stored();
    CHECK(!sync(true) && !blocked);
    CHECK(f.stored() == store && launcher.readBaseline(invalid).empty());

    // Imported: the launcher and the baseline take the game's keys, and the
    // launcher's copy no longer drives them in play.
    config.queueBindingAuthority(game, "native");
    CHECK(sync(true) && !blocked);
    const auto native = f.open()->readBindings();
    const auto baseline = launcher.readBaseline(invalid);
    CHECK(invalid.empty() && baseline.count(f.action));
    for (const auto &[key, tokens] : baseline)
        CHECK(native.at(key) == tokens && launcher.readBindings().at(key) == tokens);
    auto settings = config.settingsFor(game);
    input::useAcknowledgedNativeBindings(settings, baseline, native);
    for (const auto &[key, tokens] : baseline)
        CHECK(!settings.count(key));
    CHECK(config.values(other) == otherBefore);

    // One side changed: the other follows, both ways.
    config.set(game, f.action, input::encodeBindings(f.freeKeys));
    CHECK(!config.save());
    CHECK(sync(false) && !blocked);
    CHECK(sameBindingKeys(f.open()->readBindings().at(f.action), f.freeKeys));
    f.setBehind(f.otherFreeKeys);
    CHECK(sync(true) && !blocked);
    CHECK(sameBindingKeys(launcher.readBindings().at(f.action), f.otherFreeKeys));
    CHECK(sameBindingKeys(launcher.readBaseline(invalid).at(f.action), f.otherFreeKeys));

    // Both changed: neither is written, and the conflict waits for review.
    config.set(game, f.action, "");
    CHECK(!config.save());
    f.setBehind(f.freeKeys);
    const auto diverged = f.stored();
    CHECK(!sync(true) && !blocked);
    CHECK(f.stored() == diverged && config.get(game, f.action).empty());
    CHECK(config.bindingConflictReviews.count(game));

    // An export the game can't take is refused once, and not tried again.
    config.set(game, f.action, input::encodeBindings(f.takenKeys));
    CHECK(!config.save());
    config.queueBindingAuthority(game, "launcher");
    CHECK(!sync(true) && blocked);
    CHECK(f.stored() == diverged && config.bindingAuthority(game).empty());
    CHECK(!sync(false));
    CHECK(f.stored() == diverged && config.values(other) == otherBefore);
}

} // namespace reluva::test
