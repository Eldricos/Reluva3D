// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/input_actions.h"
#include "common/config.h"
#include "engines/unreal/render/gameplay_input.h"
#include "common/settings.h"
#include "tests/support/test.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>

namespace {
using namespace reluva;

bool near(float a, float b) {
    return std::abs(a - b) < .001f;
}

class TestSyncStore : public input::LauncherBindingAdapter {
public:
    input::BindingSnapshot values;
    input::BindingSnapshot saved;
    bool reject = false;
    bool staleStorage = false;
    bool storageUnchanged() const override { return !staleStorage; }
    bool failWrite = false;
    bool failBaseline = false;
    bool failFinish = false;
    int finishCalls = 0;
    void finishTransaction() override {
        ++finishCalls;
        if (failFinish)
            staleStorage = true;
    }

    input::BindingSnapshot readBindings() const override { return values; }
    bool canApplyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &) const override {
        return !reject && values == expected;
    }
    bool applyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) override {
        if (failWrite || !canApplyBindings(expected, changes))
            return false;
        for (const auto &[key, tokens] : changes)
            values[key] = tokens;
        return true;
    }
    bool saveBaseline(const input::BindingSnapshot &baseline) override {
        if (failBaseline)
            return false;
        saved = baseline;
        return true;
    }
};

void testConfigExternalChanges(const std::filesystem::path &dir) {
    const auto path = dir / "external.ini";
    Config config;
    CHECK(!config.load(path));
    config.set("game", "engine", "test");
    CHECK(!config.save());
    Config stale = config;
    Config next = config;
    next.set("game", "name", "new");
    CHECK(!next.save());
    CHECK(next.fileUnchanged() && !stale.fileUnchanged());
    CHECK(stale.save());
    config = std::move(next);
    CHECK(config.fileUnchanged());
    const std::vector<input::Action> actions = {{"move", "Move", "game", {"key:W"}, false}};
    const auto key = input::bindingKey(actions[0]);
    input::ConfigBindingAdapter adapter(config, "game", actions);
    const auto before = adapter.readBindings();
    CHECK(adapter.applyBindings(before, {{key, {"key:A"}}}));
    {
        std::ofstream out(path, std::ios::app);
        out << "# external edit\n";
    }
    CHECK(!config.fileUnchanged());
    CHECK(!adapter.rollbackBindings(adapter.readBindings(), before));
    CHECK(!adapter.saveBaseline(before));
    CHECK(!config.load(path));
    CHECK(config.fileUnchanged());
    std::filesystem::remove(path);
    CHECK(config.save());
    CHECK(!std::filesystem::exists(path));
    CHECK(!config.load(path));
    {
        std::ofstream out(path);
        out << "[external]\nname=keep\n";
    }
    CHECK(config.save());
    Config reopened;
    CHECK(!reopened.load(path));
    CHECK(reopened.get("external", "name") == "keep");

    // Frozen, nothing is written and the reason is the error; thawed, it saves.
    reopened.set("external", "name", "changed");
    reopened.freeze("being copied");
    const auto refused = reopened.save();
    CHECK(refused && refused.message == "being copied");
    Config unchanged;
    CHECK(!unchanged.load(path) && unchanged.get("external", "name") == "keep");
    reopened.thaw();
    CHECK(!reopened.save());
}

void testConfigBindingAdapter(const std::filesystem::path &dir) {
    const std::vector<input::Action> actions = {{"move", "Move", "game", {"key:W"}, false}};
    const auto move = input::bindingKey(actions[0]);
    const auto path = dir / "binding-sync.ini";
    Config config;
    CHECK(!config.load(path));
    config.set("game", "engine", "test");
    config.set(Config::kGlobalSection, move, "key:A");
    config.set("other", move, "key:B");
    CHECK(!config.save());
    input::ConfigBindingAdapter launcher(config, "game", actions);
    const auto original = launcher.readBindings();
    CHECK(original.at(move) == std::vector<std::string>({"key:A"}));
    CHECK(launcher.applyBindings(original, {{move, {}}}));
    CHECK(config.has("game", move) && config.get("game", move).empty());
    CHECK(launcher.rollbackBindings(launcher.readBindings(), original));
    CHECK(!config.has("game", move));
    CHECK(config.get("other", move) == "key:B");
    CHECK(launcher.saveBaseline(original));
    Config reopened;
    CHECK(!reopened.load(path));
    input::ConfigBindingAdapter reader(reopened, "game", actions);
    std::set<std::string> invalid;
    CHECK(reader.readBaseline(invalid) == original && invalid.empty());
    CHECK(!reopened.has("game", move));
    input::ConfigBindingAdapter global(reopened, Config::kGlobalSection, actions);
    CHECK(!global.canApplyBindings({}, {}));
    config.queueBindingAuthority("game", "native");
    CHECK(config.bindingAuthority("other").empty());
    CHECK(!config.save());
    CHECK(!reopened.load(path));
    CHECK(reopened.bindingAuthority("game").empty());
    CHECK(!config.load(path));
    config.set("game", "launch_count", "1");
    CHECK(!config.save());
    CHECK(config.takeBindingAuthority("game") == "native");
    CHECK(config.takeBindingAuthority("game").empty());
    config.queueBindingAuthority("game", "launcher");
    config.set(Config::kGlobalSection, move, "key:C");
    CHECK(config.takeBindingAuthority("game").empty());
    config.set(Config::kGlobalSection, move, "key:A");
    config.queueBindingAuthority("game", "launcher");
    config.set("game", "description", "changed");
    CHECK(config.takeBindingAuthority("game").empty());
    config.queueBindingAuthority("game", "launcher");
    config.removeSection("game");
    CHECK(config.bindingAuthority("game").empty());
    CHECK(!config.load(path));
    input::BindingConflictResolution review;
    config.bindingConflictReviews["game"] = review;
    CHECK(!config.takeBindingConflictReview("game", review));
    CHECK(config.bindingConflictReviews.count("game") == 1);
    config.bindingConflictReviews["game"].confirmed = true;
    CHECK(!config.takeBindingConflictReview("other", review));
    CHECK(config.takeBindingConflictReview("game", review));
    CHECK(review.confirmed);
    CHECK(!config.takeBindingConflictReview("game", review));
    config.bindingConflictReviews["game"] = review;
    CHECK(!config.save());
    CHECK(!config.load(path));
    CHECK(config.bindingConflictReviews.count("game") == 1);
    CHECK(!reopened.load(path));
    CHECK(reopened.bindingConflictReviews.empty());
    config.bindingConflictReviews.erase("game");
    config.setBindingSyncOutcome("game", "Conflict");
    CHECK(config.bindingSyncOutcome("game") == "Conflict");
    CHECK(config.bindingSyncOutcome("other").empty());
    CHECK(!config.save());
    CHECK(!config.load(path));
    CHECK(config.bindingSyncOutcome("game") == "Conflict");
    CHECK(!reopened.load(path));
    CHECK(reopened.bindingSyncOutcome("game").empty());
    reopened.setBindingSyncOutcome("game", "Conflict");
    reopened.removeSection("game");
    CHECK(reopened.bindingSyncOutcome("game").empty());
    config.setBindingSyncOutcome("game", "Conflict");
    CHECK(!config.load(dir / "missing-binding-sync.ini"));
    CHECK(config.bindingSyncOutcome("game").empty());
    std::filesystem::remove(path);
}

void testBindingAuthority() {
    const std::vector<input::Action> actions = {{"move", "Move", "game", {}, false}};
    const auto key = input::bindingKey(actions[0]);
    TestSyncStore launcher;
    TestSyncStore native;
    launcher.values[key] = {"key:A"};
    native.values[key] = {"key:B"};
    const auto comparison =
        input::bindingAuthorityBaseline(actions, launcher.values, native.values, input::BindingSyncAuthority::kNative);
    input::BindingSyncCoordinator sync;
    CHECK(sync.synchronize(actions, comparison, launcher, native, {}, true).status ==
          input::BindingSyncStatus::kApplied);
    CHECK(launcher.values == native.values && launcher.saved == native.values);
    const auto equal = input::bindingAuthorityBaseline(actions, launcher.values, native.values,
                                                       input::BindingSyncAuthority::kLauncher);
    launcher.saved.clear();
    CHECK(sync.synchronize(actions, equal, launcher, native, {}, true).status == input::BindingSyncStatus::kApplied);
    CHECK(launcher.saved == native.values);
    CHECK(input::bindingAuthorityBaseline(actions, {}, native.values, input::BindingSyncAuthority::kNative).empty());
}

void testBindingStoragePreflight() {
    const std::vector<input::Action> actions = {{"move", "Move", "game", {}, false}};
    const auto key = input::bindingKey(actions[0]);
    const input::BindingSnapshot baseline = {{key, {"key:W"}}};
    TestSyncStore launcher;
    TestSyncStore native;
    launcher.values = {{key, {"key:A"}}};
    native.values = baseline;
    input::BindingSyncCoordinator sync;
    launcher.staleStorage = true;
    CHECK(sync.synchronize(actions, baseline, launcher, native, {}).status == input::BindingSyncStatus::kRejected);
    CHECK(native.values == baseline && launcher.saved.empty());
    launcher.staleStorage = false;
    native.staleStorage = true;
    CHECK(sync.synchronize(actions, baseline, launcher, native, {}).status == input::BindingSyncStatus::kRejected);
    CHECK(native.values == baseline && launcher.saved.empty());
    launcher.values = baseline;
    CHECK(sync.synchronize(actions, baseline, launcher, native, {}, true).status ==
          input::BindingSyncStatus::kRejected);
    CHECK(launcher.saved.empty());
}

void testBindingResolution() {
    const std::vector<input::Action> actions = {{"move", "Move", "game", {}, false},
                                                {"fire", "Fire", "game", {}, false}};
    const auto move = input::bindingKey(actions[0]);
    const auto fire = input::bindingKey(actions[1]);
    const input::BindingSnapshot baseline = {{move, {"key:W"}}, {fire, {"key:F"}}};
    TestSyncStore launcher;
    TestSyncStore native;
    launcher.values = {{move, {"key:A"}}, {fire, {"key:B"}}};
    native.values = {{move, {"key:C"}}, {fire, {}}};
    input::BindingConflictResolution resolution{
        baseline,
        launcher.values,
        native.values,
        {{move, input::BindingSyncAuthority::kLauncher}, {fire, input::BindingSyncAuthority::kNative}}};
    input::BindingSnapshot comparison = baseline;
    auto incomplete = resolution;
    incomplete.choices.erase(fire);
    CHECK(!input::bindingResolutionBaseline(actions, baseline, launcher.values, native.values, incomplete, comparison));
    CHECK(comparison == baseline);
    auto stale = native.values;
    stale[fire] = {"key:D"};
    CHECK(!input::bindingResolutionBaseline(actions, baseline, launcher.values, stale, resolution, comparison));
    CHECK(comparison == baseline);
    CHECK(input::bindingResolutionBaseline(actions, baseline, launcher.values, native.values, resolution, comparison));
    input::BindingSyncCoordinator sync;
    CHECK(sync.synchronize(actions, comparison, launcher, native, {}, true).status ==
          input::BindingSyncStatus::kApplied);
    const input::BindingSnapshot expected = {{move, {"key:A"}}, {fire, {}}};
    CHECK(launcher.values == expected && native.values == expected && launcher.saved == expected);
}

void testBindingSyncTransaction() {
    const std::vector<input::Action> actions = {{"move", "Move", "game", {"key:W"}, false},
                                                {"fire", "Fire", "game", {"mouse:left"}, false}};
    const auto move = input::bindingKey(actions[0]);
    const auto fire = input::bindingKey(actions[1]);
    const input::BindingSnapshot baseline = {{move, {"key:W"}}, {fire, {"mouse:left"}}};
    TestSyncStore launcher;
    TestSyncStore native;
    launcher.values = baseline;
    native.values = baseline;
    launcher.values[move] = {"key:S"};
    native.values[fire] = {};
    const auto oldLauncher = launcher.values;
    const auto oldNative = native.values;
    input::BindingSyncCoordinator sync;
    launcher.reject = true;
    CHECK(sync.synchronize(actions, baseline, launcher, native, {}).status == input::BindingSyncStatus::kRejected);
    CHECK(native.values == oldNative && launcher.values == oldLauncher);
    launcher.reject = false;
    launcher.failWrite = true;
    CHECK(sync.synchronize(actions, baseline, launcher, native, {}).status == input::BindingSyncStatus::kFailed);
    CHECK(native.values == oldNative && launcher.values == oldLauncher);
    launcher.failWrite = false;
    launcher.failBaseline = true;
    CHECK(sync.synchronize(actions, baseline, launcher, native, {}).status == input::BindingSyncStatus::kFailed);
    CHECK(native.values == oldNative && launcher.values == oldLauncher);
    launcher.failBaseline = false;
    CHECK(sync.synchronize(actions, baseline, launcher, native, {}).status == input::BindingSyncStatus::kApplied);
    CHECK(native.values == launcher.values && launcher.saved == launcher.values);
    for (const bool failNative : {false, true}) {
        TestSyncStore lateLauncher;
        TestSyncStore lateNative;
        lateLauncher.values = oldLauncher;
        lateNative.values = oldNative;
        lateLauncher.failFinish = !failNative;
        lateNative.failFinish = failNative;
        CHECK(sync.synchronize(actions, baseline, lateLauncher, lateNative, {}).status ==
              input::BindingSyncStatus::kRecoveryRequired);
        CHECK(lateLauncher.finishCalls == 1 && lateNative.finishCalls == 1);
        CHECK(lateLauncher.saved == lateLauncher.values && lateNative.values == lateLauncher.values);
    }
    auto encoded = input::encodeBindingBaseline(launcher.saved);
    encoded[move] = "key:A";
    std::set<std::string> invalid;
    CHECK(input::decodeBindingBaseline(actions, encoded, invalid) == launcher.saved);
    CHECK(invalid.empty());
    encoded["sync." + fire] = "invalid";
    CHECK(input::decodeBindingBaseline(actions, encoded, invalid).count(fire) == 0);
    CHECK(invalid.count(fire) == 1);

    launcher.values = baseline;
    native.values = baseline;
    launcher.values[move] = {"key:A"};
    native.values[fire] = {"key:A"};
    launcher.saved.clear();
    const auto beforeLauncher = launcher.values;
    const auto beforeNative = native.values;
    const auto conflict = sync.synchronize(actions, baseline, launcher, native, {});
    CHECK(conflict.status == input::BindingSyncStatus::kConflict);
    CHECK(conflict.plan.conflicts.count(move) == 1 && conflict.plan.conflicts.count(fire) == 1);
    CHECK(launcher.values == beforeLauncher && native.values == beforeNative);
    CHECK(launcher.saved.empty());
}

void testBindingSyncSafety() {
    const std::vector<input::Action> actions = {{"move", "Move", "game", {"key:W"}, false},
                                                {"fire", "Fire", "game", {"mouse:left"}, false}};
    const auto move = input::bindingKey(actions[0]);
    const auto fire = input::bindingKey(actions[1]);
    auto binding = input::scopedBinding(actions[0], {}, {}, {});
    CHECK(binding.valid && binding.origin == input::BindingOrigin::kDefault);
    binding = input::scopedBinding(actions[0], {{move, "key:A"}}, {{move, "key:B"}}, {{move, ""}});
    CHECK(binding.valid && binding.tokens.empty() && binding.origin == input::BindingOrigin::kTarget);
    binding = input::scopedBinding(actions[0], {{move, "key:A"}}, {{move, "key:B"}}, {});
    CHECK(binding.valid && binding.origin == input::BindingOrigin::kEngine);
    binding = input::scopedBinding(actions[0], {{move, "key:A"}}, {}, {});
    CHECK(binding.valid && binding.origin == input::BindingOrigin::kGlobal);
    binding = input::scopedBinding(actions[0], {}, {}, {{move, "key:A;invalid"}});
    CHECK(!binding.valid);
    std::set<std::string> invalid;
    const auto decoded = input::decodeBindingSnapshot(actions, {{move, ""}, {fire, "key:A;"}}, invalid);
    CHECK(decoded.count(move) == 1 && decoded.at(move).empty());
    CHECK(decoded.count(fire) == 0 && invalid.count(fire) == 1);
    const input::BindingSnapshot base = {{move, {"key:W"}}, {fire, {"mouse:left"}}};
    auto changed = base;
    changed[fire] = {"key:w"};
    const auto conflicts = input::newBindingConflicts(actions, base, changed, {});
    CHECK(conflicts.count(move) == 1 && conflicts.count(fire) == 1);
    CHECK(input::newBindingConflicts(actions, changed, changed, {}).empty());
    const auto acknowledged = input::acknowledgedBindings(actions, base, changed);
    CHECK(acknowledged.count(move) == 1 && acknowledged.count(fire) == 0);
    changed[move] = {};
    CHECK(input::acknowledgedBindings(actions, changed, changed).at(move).empty());
    changed[fire] = {"invalid"};
    CHECK(input::acknowledgedBindings(actions, changed, changed).count(fire) == 0);
}

void testBindingReconciliation() {
    const std::vector<input::Action> actions = {{"move", "Move", "game", {"key:W"}, false},
                                                {"fire", "Fire", "game", {"mouse:left"}, false}};
    const auto move = input::bindingKey(actions[0]);
    const auto fire = input::bindingKey(actions[1]);
    const input::BindingSnapshot base = {{move, {"key:W"}}, {fire, {"mouse:left"}}};
    auto launcher = base;
    auto native = base;
    launcher[move] = {"key:UpArrow"};
    native[fire] = {};
    auto plan = input::reconcileBindings(actions, base, launcher, native);
    CHECK(plan.toNative == input::BindingSnapshot({{move, {"key:UpArrow"}}}));
    CHECK(plan.toLauncher == input::BindingSnapshot({{fire, {}}}));
    CHECK(plan.conflicts.empty() && plan.unavailable.empty());
    native[move] = {"key:S"};
    plan = input::reconcileBindings(actions, base, launcher, native);
    CHECK(plan.conflicts.count(move) == 1 && plan.toNative.empty());
    native.erase(fire);
    plan = input::reconcileBindings(actions, base, launcher, native);
    CHECK(plan.unavailable.count(fire) == 1 && plan.toLauncher.empty());
    native[move] = {"invalid"};
    plan = input::reconcileBindings(actions, base, launcher, native);
    CHECK(plan.unavailable.count(move) == 1 && plan.conflicts.empty());
    native = launcher;
    plan = input::reconcileBindings(actions, {}, launcher, native);
    CHECK(plan.conflicts.empty() && plan.toNative.empty() && plan.toLauncher.empty());
    native[move] = {"key:S"};
    plan = input::reconcileBindings(actions, {}, launcher, native);
    CHECK(plan.conflicts.count(move) == 1);
    CHECK(!input::validBindingList({"key:A", "key:A"}));
    CHECK(!input::validBindingList(std::vector<std::string>(33, "key:A")));
    CHECK(input::validBindingList({}));
    CHECK(input::validBinding("key:Keypad4") && !input::validBinding("key:Keypad"));
}

void testCameraNeutralGate() {
    // Action defaults are separate tokens; raw and polled axes are distinct.
    const std::vector<input::Action> cameraActions = {
        {"camera_left", "Left", "board", {"joyaxis:0-", "axis:0-"}, false},
        {"camera_right", "Right", "board", {"joyaxis:0+", "axis:0+"}, false}};
    input::Resolver raw;
    input::Resolver polled;
    raw.configure(cameraActions, {});
    polled.configure(cameraActions, {});
    raw.setContext("board");
    polled.setContext("board");
    input::ActionEdges eventGate;
    input::ActionEdges padGate;
    Event axis{};
    axis.type = EventType::kJoyAxis;
    axis.joyAxis = 0;
    axis.joyValue = 25000;
    raw.event(axis);
    GamepadState pad{};
    pad.axes[0] = -.8f;
    polled.controller(0, &pad);
    auto observe = [&] {
        eventGate.observe(raw, cameraActions);
        padGate.observe(polled, cameraActions);
        eventGate.rearmTogether(padGate);
    };
    observe();
    CHECK(!eventGate.armed() && !padGate.armed());
    axis.joyValue = 0;
    raw.event(axis);
    observe();
    CHECK(!eventGate.armed() && !padGate.armed());
    pad.axes[0] = 0;
    polled.controller(0, &pad);
    observe();
    CHECK(eventGate.armed() && padGate.armed());
    axis.joyValue = -25000;
    raw.event(axis);
    observe();
    CHECK(eventGate.armed() && raw.value("camera_left") != 0);
    eventGate.disarm();
    padGate.disarm();
    observe();
    CHECK(!eventGate.armed() && !padGate.armed());
    axis.joyValue = 0;
    raw.event(axis);
    observe();
    CHECK(eventGate.armed() && padGate.armed());
}

void testCrossSourceActionEdge() {
    const std::vector<input::Action> actions = {{"load", "Load", "adventure", {"key:A"}, false}};
    input::Resolver resolver;
    resolver.configure(actions, {});
    resolver.setContext("adventure");
    input::ActionEdges edges;
    edges.rearmIfNeutral();
    edges.markHeld("load");
    Event ev{};
    ev.type = EventType::kKeyDown;
    ev.key = 'a';
    resolver.event(ev);
    CHECK(edges.observe(resolver, actions).empty());
    ev.type = EventType::kKeyUp;
    resolver.event(ev);
    CHECK(edges.observe(resolver, actions).empty());
    ev.type = EventType::kKeyDown;
    resolver.event(ev);
    CHECK(edges.observe(resolver, actions).count("load") == 1);
}

// The keypad's digits are keys of their own, whatever NumLock says.
void testBoundTogether() {
    input::Action action{"gas", "Gas", "keyboard", {}, false};
    action.boundTogether = {{"key:UpArrow", "key:Keypad8"}};
    CHECK((input::boundWith(action, "key:Keypad8") == std::vector<std::string>{"key:Keypad8", "key:UpArrow"}));
    CHECK((input::boundWith(action, "key:UpArrow") == std::vector<std::string>{"key:UpArrow", "key:Keypad8"}));
    CHECK((input::boundWith(action, "key:W") == std::vector<std::string>{"key:W"}));
}

// The key a token names; `;`, which parts the tokens of a setting, by its name.
void testKeyNames() {
    uint16_t mods = 0;
    CHECK(input::boundKey("key:R", mods) == 'r' && mods == 0);
    CHECK(input::boundKey("key:Shift+Alt+Apostrophe", mods) == '\'' && mods == (keymod::kShift | keymod::kAlt));
    CHECK(input::boundKey("key:Backslash", mods) == '\\' && input::boundKey("key:GraveAccent", mods) == '`');
    CHECK(input::boundKey("key:ScrollLock", mods) == key::kScrollLock);
    CHECK(input::boundKey("mouse:left", mods) == 0 && input::boundKey("key:Nothing", mods) == 0);
    const std::vector<std::string> semicolon = {"key:Semicolon", "key:Shift+F9"};
    CHECK(input::bindings(input::encodeBindings(semicolon)) == semicolon);
    CHECK(input::boundKey(semicolon[0], mods) == ';');
}

void testKeypadKeys() {
    const std::vector<input::Action> actions = {{"gas", "Gas", "keyboard", {"key:Keypad8"}, true}};
    input::Resolver resolver;
    resolver.configure(actions, {});
    resolver.setContext("keyboard");
    Event ev{};
    ev.type = EventType::kKeyDown;
    ev.key = key::kKp0 + 8;
    resolver.event(ev);
    CHECK(resolver.value("gas") > 0);
    ev.key = '8';
    resolver.event(ev);
    ev.type = EventType::kKeyUp;
    ev.key = key::kKp0 + 8;
    resolver.event(ev);
    CHECK(resolver.value("gas") == 0);
    // The keys round the digits, by ImGui's names for them.
    const std::vector<input::Action> period = {{"duck", "Duck", "keyboard", {"key:KeypadDecimal"}, false}};
    resolver.configure(period, {});
    resolver.setContext("keyboard");
    ev.type = EventType::kKeyDown;
    ev.key = key::kKpPeriod;
    resolver.event(ev);
    CHECK(resolver.value("duck") > 0);
    CHECK(input::validBinding("key:KeypadAdd") && input::validBinding("key:KeypadSubtract") &&
          input::validBinding("key:KeypadMultiply") && input::validBinding("key:KeypadDivide") &&
          input::validBinding("key:KeypadEnter") && !input::validBinding("key:KeypadEqual"));
}

void testAdventureActionEdges() {
    const std::vector<input::Action> actions = {{"load", "Load", "adventure", {"joyaxis:0+"}, false}};
    input::Resolver resolver;
    resolver.configure(actions, {});
    resolver.setContext("adventure");
    input::ActionEdges edges;
    Event axis{};
    axis.type = EventType::kJoyAxis;
    axis.joyAxis = 0;
    axis.joyValue = 25000;
    resolver.event(axis);
    CHECK(edges.observe(resolver, actions).empty());
    edges.rearmIfNeutral();
    CHECK(edges.observe(resolver, actions).empty());
    axis.joyValue = 0;
    resolver.event(axis);
    CHECK(edges.observe(resolver, actions).empty());
    edges.rearmIfNeutral();
    axis.joyValue = 25000;
    resolver.event(axis);
    CHECK(edges.observe(resolver, actions).count("load") == 1);
    CHECK(edges.observe(resolver, actions).empty());
    edges.disarm();
    edges.rearmIfNeutral();
    CHECK(edges.observe(resolver, actions).empty());
    axis.type = EventType::kJoyRemoved;
    resolver.event(axis);
    CHECK(edges.observe(resolver, actions).empty());
    edges.rearmIfNeutral();
    axis.type = EventType::kJoyAxis;
    resolver.event(axis);
    CHECK(edges.observe(resolver, actions).count("load") == 1);
}

void testStablePosition() {
    settings::StablePosition samples;
    float x = 7;
    float y = 7;
    for (int i = 0; i < 7; ++i)
        samples.sample(.5f, -.5f);
    CHECK(!samples.average(.05f, x, y) && x == 7 && y == 7);
    samples.sample(.52f, -.48f);
    CHECK(samples.average(.05f, x, y));
    CHECK(near(x, .5025f) && near(y, -.4975f));
    samples.sample(-.5f, -.5f);
    CHECK(!samples.average(.05f, x, y));
    for (int i = 0; i < 8; ++i)
        samples.sample(-.5f, -.5f);
    CHECK(samples.average(.05f, x, y) && near(x, -.5f));
    CHECK(!samples.average(0, x, y));
    samples.sample(2, 0);
    CHECK(!samples.average(.05f, x, y));
    for (int i = 0; i < 8; ++i)
        samples.sample(0, 0);
    CHECK(samples.average(.05f, x, y));
    samples.reset();
    CHECK(!samples.average(.05f, x, y));
}

void testStableAxes() {
    settings::StableAxes samples;
    std::vector<float> result{9};
    for (int i = 0; i < 7; ++i)
        samples.sample({0, -1, 1});
    CHECK(!samples.average(.04f, result) && result.size() == 1 && result[0] == 9);
    samples.sample({.02f, -.98f, .98f});
    CHECK(samples.average(.04f, result) && result.size() == 3);
    CHECK(near(result[0], .0025f) && near(result[1], -.9975f));
    samples.sample({0, -.5f, 1});
    CHECK(!samples.average(.04f, result));
    for (int i = 0; i < 8; ++i)
        samples.sample({0, -.5f, 1});
    CHECK(samples.average(.04f, result) && near(result[1], -.5f));
    samples.sample({0, 1});
    CHECK(!samples.average(.04f, result));
    for (int i = 0; i < 7; ++i)
        samples.sample({0, 1});
    CHECK(samples.average(.04f, result) && result.size() == 2);
    samples.sample({0, 2});
    CHECK(!samples.average(.04f, result));
    samples.reset();
    CHECK(!samples.average(.04f, result));
}

void testAnalogueFilter() {
    settings::AnalogueFilter filter;
    GamepadState pad;
    pad.deviceInstance = 1;
    pad.inputReady = true;
    pad.axes[0] = .5f;
    filter.update(pad, .05f, 100, true);
    CHECK(near(pad.axes[0], .5f));
    pad.axes[0] = .53f;
    pad.physicalAxes[0] = .53f;
    pad.clutch = .8f;
    filter.update(pad, .05f, 106, true);
    CHECK(pad.axes[0] > .5f && pad.axes[0] < .53f);
    CHECK(near(pad.physicalAxes[0], .53f) && near(pad.clutch, .8f));
    pad.axes[0] = .8f;
    filter.update(pad, .05f, 107, true);
    CHECK(near(pad.axes[0], .8f));
    pad.axes[0] = .78f;
    filter.update(pad, .05f, 108, true);
    CHECK(near(pad.axes[0], .78f));
    pad.axes[0] = 0;
    filter.update(pad, .05f, 109, true);
    CHECK(pad.axes[0] == 0);
    pad.axes[0] = .02f;
    pad.deviceInstance = 2;
    filter.update(pad, .05f, 110, true);
    CHECK(near(pad.axes[0], .02f));
    pad.axes[0] = .04f;
    filter.update(pad, .05f, 111, false);
    CHECK(near(pad.axes[0], .04f));
    pad.axes[0] = .06f;
    filter.update(pad, .05f, 112, true);
    CHECK(near(pad.axes[0], .06f));
    pad.axes[0] = .08f;
    filter.update(pad, 0, 113, true);
    CHECK(near(pad.axes[0], .08f));
}

void testControllerSourceChange() {
    GamepadState a;
    GamepadState b;
    a.deviceInstance = b.deviceInstance = 1;
    CHECK(!settings::controllerSourceChanged(a, b));
    b.deviceInstance = 2;
    CHECK(settings::controllerSourceChanged(a, b));
    b = a;
    b.pedals.deviceInstance = 3;
    CHECK(settings::controllerSourceChanged(a, b));
    b = a;
    b.shifter.deviceInstance = 4;
    CHECK(settings::controllerSourceChanged(a, b));
    b = a;
    b.axes[0] = .5f;
    b.buttons = 1;
    CHECK(!settings::controllerSourceChanged(a, b));
}

void testForceRetry() {
    settings::ForceRetry retry;
    CHECK(retry.ready(100, true));
    retry.result(100, false);
    CHECK(retry.consecutiveFailures() == 1);
    CHECK(retry.remaining(100) == 100);
    CHECK(retry.remaining(199) == 1);
    CHECK(retry.remaining(200) == 0);
    CHECK(!retry.ready(199, true));
    CHECK(retry.ready(199, false));
    CHECK(retry.ready(200, true));
    retry.result(200, false);
    CHECK(!retry.ready(399, true));
    CHECK(retry.ready(400, true));
    retry.result(400, true);
    CHECK(retry.consecutiveFailures() == 0);
    CHECK(retry.remaining(400) == 0);
    CHECK(retry.ready(400, true));
    for (int i = 0; i < 10; ++i)
        retry.result(500, false);
    CHECK(retry.consecutiveFailures() == 5);
    CHECK(!retry.ready(2099, true));
    CHECK(retry.ready(2100, true));
    retry.reset();
    CHECK(retry.ready(500, true));
}

// Engines using one resolver for both input sources must arbitrate aliases
// in normalized mode, but must not assume a legacy raw mapping.
void testCombinedEventArbitration() {
    input::Resolver resolver;
    resolver.configure({{"polled", "Polled", "drive", {"pad:GamepadFaceDown"}, false, true},
                        {"event", "Event", "drive", {"joybutton:0"}, false, true},
                        {"second", "Second", "drive", {"joybutton2:0"}, false, true}},
                       {});
    resolver.setContext("drive");
    GamepadState pad;
    pad.buttons = 1u << kPadSouth;
    resolver.controller(0, &pad);
    Event event{};
    event.type = EventType::kJoyButtonDown;
    event.joyButton = 0;
    resolver.event(event);
    event.joyPlayer = 1;
    resolver.event(event);
    CHECK(resolver.value("polled") == 1 && resolver.value("event") == 1);
    input::BindingAliases aliases;
    input::addNormalizedEventAliases(aliases, 0);
    input::addNormalizedEventAliases(aliases, 1);
    resolver.setBindingAliases(aliases);
    CHECK(resolver.value("polled") == 1 && resolver.value("event") == 0);
    CHECK(resolver.value("second") == 1);
    resolver.controller(0, nullptr);
    CHECK(resolver.value("event") == 1);
    resolver.controller(0, &pad);
    resolver.setBindingAliases({});
    CHECK(resolver.value("event") == 1);
}

void testUnrealGameplayInput() {
    const std::vector<input::Action> actions = {{"forward", "Forward", "gameplay", {"key:W"}, true},
                                                {"jump", "Jump", "gameplay", {"key:Space"}, false},
                                                {"fire", "Fire", "gameplay", {"key:F"}, false}};
    unreal::GameplayInput mapped;
    mapped.configure(
        actions,
        {{"binding.gameplay.forward", "axis:0+"}, {"binding.gameplay.jump", "key:F"}, {"binding.gameplay.fire", ""}});
    CHECK(mapped.reservesKey('f') && !mapped.reservesKey('w'));
    CHECK(mapped.amount("fire", true) == 0);
    CHECK(mapped.amount("native", true) == 1);
    GamepadState pad{};
    pad.axes[0] = .8f;
    mapped.controller(0, &pad);
    mapped.rearm();
    CHECK(mapped.amount("forward", true) == 0);
    pad.axes[0] = 0;
    mapped.controller(0, &pad);
    mapped.rearm();
    pad.axes[0] = .8f;
    mapped.controller(0, &pad);
    CHECK(near(mapped.amount("forward", false), .8f));
    Event ev{};
    ev.type = EventType::kKeyDown;
    ev.key = 'f';
    mapped.event(ev);
    CHECK(mapped.amount("jump", false) == 1);
    CHECK(mapped.pressed("jump", true));
    CHECK(!mapped.pressed("jump", true));
    ev.type = EventType::kKeyUp;
    mapped.event(ev);
    CHECK(!mapped.pressed("jump", false));
    ev.type = EventType::kKeyDown;
    mapped.event(ev);
    CHECK(mapped.pressed("jump", mapped.amount("jump", false) != 0));
    mapped.clear();
    mapped.controller(0, &pad);
    mapped.rearm();
    CHECK(mapped.amount("forward", true) == 0);
    CHECK(mapped.amount("jump", true) == 0);
}

void testUnrealContextSuspension() {
    const std::vector<input::Action> actions = {{"jump", "Jump", "gameplay", {"key:A"}, false},
                                                {"fire", "Fire", "gameplay", {"key:B"}, false}};
    unreal::GameplayInput mapped;
    mapped.configure(actions, {{"binding.gameplay.jump", "key:A"}, {"binding.gameplay.fire", "key:B"}});
    mapped.rearm();
    int presses = 0;
    auto press = [&](const std::string &) { ++presses; };
    Event ev{};
    ev.type = EventType::kKeyDown;
    ev.key = 'a';
    mapped.event(ev);
    mapped.capture(press);
    CHECK(presses == 1 && mapped.digital("jump", false));
    mapped.suspend();
    CHECK(!mapped.digital("jump", false));
    ev.key = 'b';
    mapped.event(ev); // pressed while outside gameplay
    mapped.rearm();
    mapped.capture(press);
    CHECK(presses == 1 && !mapped.digital("fire", false));
    ev.type = EventType::kKeyUp;
    mapped.event(ev);
    ev.key = 'a';
    mapped.event(ev);
    mapped.rearm();
    ev.type = EventType::kKeyDown;
    mapped.event(ev);
    mapped.capture(press);
    CHECK(presses == 2 && mapped.digital("jump", false));
}

void testUnrealShortActions() {
    const std::vector<input::Action> actions = {{"jump", "Jump", "gameplay", {"key:Space"}, false},
                                                {"fire", "Fire", "gameplay", {"mouse:left"}, false},
                                                {"duck", "Duck", "gameplay", {"key:C"}, false}};
    unreal::GameplayInput mapped;
    mapped.configure(actions, {{"binding.gameplay.jump", "key:A"},
                               {"binding.gameplay.fire", "wheel:up"},
                               {"binding.gameplay.duck", "key:B"}});
    mapped.rearm();
    std::vector<std::string> presses;
    auto press = [&](const std::string &id) { presses.push_back(id); };
    auto tap = [&](uint32_t key) {
        Event ev{};
        ev.type = EventType::kKeyDown;
        ev.key = key;
        mapped.event(ev);
        mapped.capture(press);
        mapped.capture(press);
        ev.type = EventType::kKeyUp;
        mapped.event(ev);
        mapped.capture(press);
    };
    tap('a');
    tap('a');
    tap('b');
    CHECK(presses.size() == 2);
    CHECK(mapped.digital("jump", false) && mapped.digital("duck", false));
    CHECK(mapped.amount("jump", false) == 0);
    Event wheel{};
    wheel.type = EventType::kMouseWheel;
    wheel.wheelY = 1;
    for (int i = 0; i < 2; ++i) {
        mapped.event(wheel);
        mapped.capture(press);
        mapped.consumeWheel(press);
    }
    CHECK(presses.size() == 4);
    CHECK(mapped.digital("fire", false));
    mapped.beginFrame();
    CHECK(!mapped.digital("jump", false) && !mapped.digital("fire", false) && !mapped.digital("duck", false));
    tap('a');
    Event lost{};
    lost.type = EventType::kFocusLost;
    mapped.event(lost);
    CHECK(!mapped.digital("jump", false));
    mapped.rearm();
    mapped.event(wheel);
    mapped.capture(press);
    const auto count = presses.size();
    mapped.beginFrame();
    mapped.event(wheel);
    mapped.capture(press);
    CHECK(presses.size() == count + 1);
    mapped.clear();
    CHECK(!mapped.digital("jump", false) && !mapped.digital("fire", false));
}

void testNativeMouseReservation() {
    const std::vector<std::string> reserved = {"motion:x+", "motion:y", "mouse:left"};
    CHECK(input::unreservedMouseMotion(reserved, 'x', 8) == 0);
    CHECK(input::unreservedMouseMotion(reserved, 'x', -8) == -8);
    CHECK(input::unreservedMouseMotion(reserved, 'y', 8) == 0);
    CHECK(input::unreservedMouseMotion(reserved, 'y', -8) == 0);
    CHECK(input::unreservedMouseMotion({}, 'x', 8) == 8);
    CHECK(input::reservesNativeBinding(reserved, "mouse:left", {}));
    CHECK(!input::reservesNativeBinding(reserved, "mouse:right", {}));
}

void testNativeKeyReservation() {
    const std::vector<std::string> reserved = {"key:Shift+W", "key:LeftCtrl", "pad:GamepadFaceDown"};
    CHECK(input::reservesNativeKey(reserved, 'w'));
    CHECK(input::reservesNativeKey(reserved, key::kLCtrl));
    CHECK(!input::reservesNativeKey(reserved, key::kRCtrl));
    CHECK(!input::reservesNativeKey(reserved, 's'));
    CHECK(!input::reservesNativeKey(reserved, 0));
    CHECK(!input::reservesNativeKey({}, 'w'));
}

void testNativeControllerReservation() {
    GamepadState source;
    source.axes[0] = -.75f;
    source.axes[1] = .5f;
    source.axes[5] = 1;
    source.buttons = (1u << kPadSouth) | (1u << kPadUp) | (1u << kPadGuide);
    source.bindingAliases = {{"axis:5+", "physicalaxis:3+"}};
    source.physicalAxes[3] = 1;
    source.clutch = .8f;
    auto state = source;
    input::BindingAliases aliases;
    input::addNormalizedEventAliases(aliases, 0);
    input::maskReservedController(state, {"physicalaxis:3+", "axis:0+", "hat:up", "joybutton:0", "pad2:GamepadGuide"},
                                  aliases);
    CHECK(state.axes[5] == 0 && state.axes[0] == -.75f && state.axes[1] == .5f);
    CHECK(state.buttons == (1u << kPadGuide));
    CHECK(state.physicalAxes[3] == 1 && state.clutch == .8f);
    CHECK(source.axes[5] == 1 && (source.buttons & (1u << kPadSouth)));
    state = source;
    input::maskReservedController(state, {"joybutton:0", "hat:up"}, {});
    CHECK(state.buttons == source.buttons);
    state = source;
    input::maskReservedController(state, {}, aliases);
    CHECK(state.buttons == source.buttons && state.axes[5] == 1);
    state = source;
    state.bindingAliases = {{"axis2:5+", "physicalaxis2:3+"}};
    input::addNormalizedEventAliases(aliases, 1);
    input::maskReservedController(
        state, {"physicalaxis2:3+", "axis2:0+", "hat2:up", "joybutton2:0", "pad:GamepadGuide"}, aliases, 0x3f, ~0u, 1);
    CHECK(state.axes[5] == 0 && state.axes[0] == -.75f && state.axes[1] == .5f);
    CHECK(state.buttons == (1u << kPadGuide));
    CHECK(state.physicalAxes[3] == 1 && state.clutch == .8f);
}

void testDirectionalAxisAliases() {
    input::BindingAliases aliases;
    input::addAxisAliases(aliases, "axis:0", "physicalaxis:3", -1, 1, -1, 1);
    CHECK(input::bindingsConflict("axis:0+", "physicalaxis:3+", aliases));
    CHECK(!input::bindingsConflict("axis:0+", "physicalaxis:3-", aliases));
    CHECK(input::bindingsConflict("axis:0-", "physicalaxis:3-", aliases));
    aliases.clear();
    input::addAxisAliases(aliases, "axis2:1", "physicalaxis2:4", -1, 1, 1, -1);
    CHECK(input::bindingsConflict("axis2:1+", "physicalaxis2:4-", aliases));
    CHECK(!input::bindingsConflict("axis2:1+", "physicalaxis2:4+", aliases));
    CHECK(!input::bindingsConflict("axis:1+", "physicalaxis2:4-", aliases));
    input::addNormalizedEventAliases(aliases, 1);
    CHECK(input::bindingsConflict("joyaxis2:1+", "physicalaxis2:4-", aliases));
    CHECK(!input::bindingsConflict("joyaxis2:1+", "physicalaxis2:4+", aliases));
    aliases.clear();
    input::addAxisAliases(aliases, "axis:4", "physicalaxis:2", 0, -1, 0, 1);
    input::addAxisAliases(aliases, "axis:5", "physicalaxis:2", 0, 1, 0, 1);
    CHECK(input::bindingsConflict("axis:4+", "physicalaxis:2-", aliases));
    CHECK(!input::bindingsConflict("axis:4+", "physicalaxis:2+", aliases));
    CHECK(input::bindingsConflict("axis:5+", "physicalaxis:2+", aliases));
    CHECK(!input::bindingsConflict("axis:5+", "physicalaxis:2-", aliases));
    aliases.clear();
    input::addAxisAliases(aliases, "axis:5", "physicalaxis:2", -1, 1, 0, 1);
    CHECK(input::bindingsConflict("axis:5+", "physicalaxis:2-", aliases));
    CHECK(input::bindingsConflict("axis:5+", "physicalaxis:2+", aliases));
}

void testGearSelection() {
    bool armed = false;
    CHECK(settings::captureGearButton(true, 4, armed) == -1 && !armed);
    CHECK(settings::captureGearButton(true, 0, armed) == -1 && armed);
    CHECK(settings::captureGearButton(true, 3, armed) == -1 && !armed);
    CHECK(settings::captureGearButton(true, 4, armed) == -1);
    CHECK(settings::captureGearButton(true, 0, armed) == -1 && armed);
    CHECK(settings::captureGearButton(false, 0, armed) == -1 && !armed);
    CHECK(settings::captureGearButton(true, 0, armed) == -1 && armed);
    CHECK(settings::captureGearButton(true, 1u << 31, armed) == 31 && !armed);
    CHECK(settings::captureGearButton(true, 1u << 31, armed) == -1);
    const auto p = settings::transmissionProfile({{"transmission_mode", "hpattern"},
                                                  {"gear_button_0", "7"},
                                                  {"gear_button_1", "3"},
                                                  {"clutch_required", "1"},
                                                  {"clutch_threshold", "0.5"}},
                                                 0);
    CHECK(p.mode == settings::TransmissionMode::kHPattern && p.clutchRequired);
    CHECK(near(p.clutchThreshold, .5f) && p.valid);
    AuxiliaryInputState shifter;
    CHECK(!settings::selectedGear(p, shifter, 6).valid);
    shifter.connected = true;
    CHECK(settings::selectedGear(p, shifter, 6).valid && settings::selectedGear(p, shifter, 6).gear == 0);
    shifter.buttons = 1u << 3;
    CHECK(settings::selectedGear(p, shifter, 6).gear == 1);
    shifter.buttons |= 1u << 7;
    CHECK(!settings::selectedGear(p, shifter, 6).valid);
    const auto duplicate = settings::transmissionProfile(
        {{"transmission_mode", "hpattern"}, {"gear_button_1", "4"}, {"gear_button_2", "4"}}, 0);
    CHECK(!duplicate.valid && !settings::selectedGear(duplicate, shifter, 6).valid);
    const auto p2 =
        settings::transmissionProfile({{"transmission_mode_2", "sequential"}, {"gear_button_1_p2", "9"}}, 1);
    CHECK(p2.mode == settings::TransmissionMode::kSequential && p2.gearButton[1] == 9);
    const auto axis = settings::transmissionProfile({{"transmission_mode", "hpattern"},
                                                     {"shifter_axis_mode", "1"},
                                                     {"shifter_axis_0", "0"},
                                                     {"shifter_axis_1", "1"},
                                                     {"shifter_device", "test-shifter"},
                                                     {"shifter_position_9", "0,0"},
                                                     {"shifter_position_9_identity", "test-shifter|0|1"},
                                                     {"shifter_position_1", "-1,1"},
                                                     {"shifter_position_1_identity", "test-shifter|0|1"},
                                                     {"shifter_position_2", "-1,-1"},
                                                     {"shifter_position_2_identity", "test-shifter|0|1"},
                                                     {"shifter_position_0", "1,-1"},
                                                     {"shifter_position_0_identity", "test-shifter|0|1"}},
                                                    0);
    CHECK(axis.valid && axis.axisMode);
    shifter.axisCount = 2;
    shifter.axes[0] = -1;
    shifter.axes[1] = 1;
    CHECK(settings::selectedGear(axis, shifter, 6).gear == 1);
    shifter.axes[0] = 0;
    shifter.axes[1] = 0;
    CHECK(settings::selectedGear(axis, shifter, 6).valid && settings::selectedGear(axis, shifter, 6).gear == 0);
    shifter.axes[0] = .5f;
    CHECK(!settings::selectedGear(axis, shifter, 6).valid);
    shifter.inputReady = false;
    CHECK(!settings::selectedGear(axis, shifter, 6).valid);
    shifter.inputReady = true;
    auto overlapping = settings::transmissionProfile({{"transmission_mode", "hpattern"},
                                                      {"shifter_axis_mode", "1"},
                                                      {"shifter_axis_0", "0"},
                                                      {"shifter_device", "test-shifter"},
                                                      {"shifter_position_9", "0,0"},
                                                      {"shifter_position_9_identity", "test-shifter|0|-1"},
                                                      {"shifter_position_1", "0.1,0"},
                                                      {"shifter_position_1_identity", "test-shifter|0|-1"}},
                                                     0);
    CHECK(!overlapping.valid);
    CHECK(settings::transmissionButtons(axis, {1, true}, 0) == 2);
    for (int b = 0; b < 12; ++b) {
        const auto action = "button" + std::to_string(b);
        CHECK(settings::transmissionReservesButton(axis, action) == (b < 9 || b == 11));
        CHECK(!settings::transmissionReservesButton(settings::TransmissionProfile{}, action));
    }
    CHECK(!settings::transmissionReservesButton(axis, "steering"));
    CHECK(!settings::transmissionReservesButton(axis, "button01"));
    CHECK(settings::transmissionButtons(axis, {-1, true}, 1) == (1u | (1u << 11)));
    CHECK(settings::transmissionButtons(axis, {8, true}, 0) == (1u << 8));
    CHECK(settings::transmissionButtons(axis, {0, true}, 0) == 0);
    CHECK(settings::transmissionButtons(axis, {9, true}, 0) == 0);
    CHECK(settings::transmissionButtons(axis, {}, 1) == (1u << 11));
    CHECK(settings::transmissionButtons(settings::TransmissionProfile{}, {1, true}, 1) == 0);
    auto stale = settings::transmissionProfile({{"transmission_mode", "hpattern"},
                                                {"shifter_axis_mode", "1"},
                                                {"shifter_axis_0", "0"},
                                                {"shifter_device", "replacement"},
                                                {"shifter_position_9", "0,0"},
                                                {"shifter_position_9_identity", "test-shifter|0|-1"},
                                                {"shifter_position_1", "1,0"},
                                                {"shifter_position_1_identity", "test-shifter|0|-1"}},
                                               0);
    CHECK(!stale.valid);
    settings::GearSelector selector;
    shifter.deviceInstance = 1;
    shifter.axes[0] = -1;
    shifter.axes[1] = 1;
    CHECK(!selector.update(axis, shifter, 6).valid);
    shifter.axes[0] = 0;
    shifter.axes[1] = 0;
    CHECK(selector.update(axis, shifter, 6).valid);
    shifter.axes[0] = -1;
    shifter.axes[1] = 1;
    CHECK(selector.update(axis, shifter, 6).gear == 1);
    shifter.axes[0] = -.83f;
    CHECK(!settings::selectedGear(axis, shifter, 6).valid);
    CHECK(selector.update(axis, shifter, 6).gear == 1);
    shifter.axes[0] = -.75f;
    CHECK(!selector.update(axis, shifter, 6).valid);
    shifter.axes[0] = -1;
    CHECK(selector.update(axis, shifter, 6).gear == 1);
    shifter.deviceInstance = 2;
    CHECK(!selector.update(axis, shifter, 6).valid);
    shifter.axes[0] = 0;
    shifter.axes[1] = 0;
    CHECK(selector.update(axis, shifter, 6).valid);
    CHECK(settings::decodeGearSelection(0, 6).valid);
    CHECK(settings::decodeGearSelection(0, 6).gear == 0);
    CHECK(settings::decodeGearSelection(1, 6).gear == -1);
    CHECK(settings::decodeGearSelection(1u << 6, 6).gear == 6);
    CHECK(!settings::decodeGearSelection(1u << 7, 6).valid);
    CHECK(!settings::decodeGearSelection(3, 6).valid);
    CHECK(!settings::decodeGearSelection(1u << 31, 99).valid);
    CHECK(!settings::decodeGearSelection(2, 0).valid);
}

void testBindings() {
    CHECK(input::validBinding("physicalaxis2:31-"));
    CHECK(input::validBinding("pedalaxis2:31-"));
    CHECK(!input::validBinding("pedalaxis2:32-"));
    CHECK(input::validBinding("shifterbutton:31"));
    CHECK(!input::bindingsConflict("physical:19", "shifterbutton:19"));
    CHECK(input::bindingsConflict("pedalaxis:0", "pedalaxis:0-"));
    CHECK(!input::validBinding("physicalaxis2:32-"));
    CHECK(input::bindings("key:W;key:W;axis:0+;bad").size() == 2);
    CHECK(input::bindingsConflict("axis:0", "axis:0-"));
    CHECK(!input::bindingsConflict("axis:0+", "axis:0-"));
    CHECK(!input::bindingsConflict("axis:0+", "axis2:0+"));
    CHECK(input::bindingsConflict("key:w", "key:W"));
    CHECK(!input::bindingsConflict("key:W", "key:Ctrl+W"));
    CHECK(input::bindingsConflict("motion:x", "motion:x-"));
    CHECK(input::bindingsConflict("key:LeftShift", "key:Shift+LeftShift"));
    input::BindingAliases aliases;
    input::addPedalAliases(aliases, "axis:5+", "pedalaxis:0", 1, -1);
    input::addPedalAliases(aliases, "clutch:2", "pedalaxis2:3", 0, 1);
    CHECK(input::bindingsConflict("axis:5", "pedalaxis:0-", aliases));
    CHECK(input::bindingsConflict("pedalaxis:0+", "axis:5+", aliases));
    CHECK(!input::bindingsConflict("axis:5-", "pedalaxis:0-", aliases));
    CHECK(!input::bindingsConflict("axis2:5+", "pedalaxis:0-", aliases));
    CHECK(input::bindingsConflict("clutch:2", "pedalaxis2:3+", aliases));
    CHECK(!input::bindingsConflict("clutch:2", "pedalaxis2:3-", aliases));
    aliases.emplace_back("pad:GamepadFaceDown", "physical:7");
    aliases.emplace_back("axis2:0", "physicalaxis2:3");
    CHECK(input::bindingsConflict("physical:7", "pad:GamepadFaceDown", aliases));
    CHECK(!input::bindingsConflict("physical2:7", "pad:GamepadFaceDown", aliases));
    CHECK(input::bindingsConflict("axis2:0-", "physicalaxis2:3+", aliases));
    input::BindingAliases events;
    input::addNormalizedEventAliases(events, 0);
    input::addNormalizedEventAliases(events, 1);
    CHECK(input::bindingsConflict("pad:GamepadFaceDown", "joybutton:0", events));
    CHECK(input::bindingsConflict("hat2:up", "joybutton2:11", events));
    CHECK(input::bindingsConflict("axis2:0-", "joyaxis2:0-", events));
    CHECK(!input::bindingsConflict("axis2:0-", "joyaxis2:0+", events));
    CHECK(!input::bindingsConflict("pad:GamepadFaceDown", "joybutton2:0", events));
    CHECK(!input::bindingsConflict("physical:0", "joybutton:0", events));
    events.insert(events.end(), aliases.begin(), aliases.end());
    CHECK(input::bindingsConflict("physical:7", "joybutton:0", events));
    CHECK(!input::bindingsConflict("physical:7", "joybutton2:0", events));
    CHECK(input::bindingsConflict("pedalaxis:0-", "joyaxis:5+", events));
    CHECK(!input::bindingsConflict("pedalaxis:0-", "joyaxis:5-", events));
    CHECK(!input::bindingsConflict("axis2:0-", "axis2:0+", events));
}

void testMalformedInputEvents() {
    input::Resolver resolver;
    resolver.configure({{"click", "Click", "play", {"mouse:left"}, false},
                        {"up", "Up", "play", {"hat:up"}, false},
                        {"second", "Second", "play", {"joybutton2:0"}, false}},
                       {});
    resolver.setContext("play");
    Event ev{};
    ev.type = EventType::kMouseDown;
    ev.button = static_cast<MouseButton>(255);
    resolver.event(ev);
    CHECK(resolver.value("click") == 0);
    ev.button = MouseButton::kLeft;
    resolver.event(ev);
    CHECK(resolver.value("click") == 1);
    ev.type = EventType::kJoyButtonDown;
    ev.joyPlayer = 1;
    ev.joyButton = 0;
    resolver.event(ev);
    CHECK(resolver.value("second") == 1);
    ev.type = EventType::kJoyRemoved;
    ev.joyPlayer = 0;
    resolver.event(ev);
    CHECK(resolver.value("second") == 1 && resolver.value("click") == 1);
    ev.joyPlayer = 1;
    resolver.event(ev);
    CHECK(resolver.value("second") == 0);
}

void testNonfiniteResolver() {
    input::Resolver resolver;
    resolver.configure({{"digital", "Digital", "play", {"axis:0"}, false, true},
                        {"analogue", "Analogue", "play", {"axis:0"}, true, true},
                        {"physical", "Physical", "play", {"physicalaxis2:1"}, false},
                        {"pedal", "Pedal", "play", {"pedalaxis:0"}, false},
                        {"clutch", "Clutch", "play", {"clutch:1"}, false}},
                       {});
    resolver.setContext("play");
    GamepadState first{};
    GamepadState second{};
    first.pedals.connected = true;
    first.pedals.axisCount = 1;
    for (float invalid : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
                          -std::numeric_limits<float>::infinity()}) {
        first.axes[0] = invalid;
        first.pedals.axes[0] = invalid;
        first.clutch = invalid;
        second.physicalAxes[1] = invalid;
        resolver.controller(0, &first);
        resolver.controller(1, &second);
        for (const auto *id : {"digital", "analogue", "physical", "pedal", "clutch"})
            CHECK(resolver.value(id) == 0);
    }
    first.axes[0] = .25f;
    resolver.controller(0, &first);
    CHECK(near(resolver.value("analogue"), .25f));
    CHECK(resolver.value("digital") == 0);
    first.axes[0] = .75f;
    resolver.controller(0, &first);
    CHECK(resolver.value("digital") == 1);
    CHECK(resolver.value("analogue") == 0);
    resolver.controller(0, nullptr);
    CHECK(resolver.value("digital") == 0);
}

void testResolver() {
    input::Resolver resolver;
    resolver.configure({{"move", "Move", "play", {"key:W", "axis:1-", "physicalaxis:1-"}, true},
                        {"gear", "Gear", "play", {"physical2:19"}, false},
                        {"auxgear", "Aux gear", "play", {"shifterbutton2:19"}, false},
                        {"auxpedal", "Aux pedal", "play", {"pedalaxis:0-"}, true},
                        {"shift", "Shift", "play", {"key:LeftShift"}, false},
                        {"disabled", "Disabled", "play", {"key:Q"}, false},
                        {"scroll", "Scroll", "menu", {"wheel:up"}, false}},
                       {{"binding.play.disabled", ""}});
    resolver.setContext("play");
    GamepadState p1;
    GamepadState p2;
    p1.axes[1] = -.75f;
    p1.physicalAxes[1] = -.75f; // Alternatives must not sum or double activation.
    p2.physicalButtons = 1u << 19;
    p2.shifter.connected = true;
    p2.shifter.buttons = 1u << 19;
    p1.pedals.connected = true;
    p1.pedals.axisCount = 1;
    p1.pedals.axes[0] = -.8f;
    resolver.controller(0, &p1);
    resolver.controller(1, &p2);
    CHECK(near(resolver.value("move"), .75f));
    CHECK(resolver.value("gear") == 1);
    CHECK(resolver.value("auxgear") == 1);
    CHECK(near(resolver.value("auxpedal"), .8f));
    p1.pedals.axisCount = 0;
    resolver.controller(0, &p1);
    CHECK(resolver.value("auxpedal") == 0);
    p1.pedals.axisCount = 1;
    resolver.controller(0, &p1);
    p2.shifter.connected = false;
    resolver.controller(1, &p2);
    CHECK(resolver.value("auxgear") == 0 && resolver.value("gear") == 1);
    Event e{};
    e.type = EventType::kKeyDown;
    e.key = 'w';
    resolver.event(e);
    CHECK(resolver.value("move") == 1);
    e.key = key::kLShift;
    e.mods = keymod::kShift;
    resolver.event(e);
    CHECK(resolver.value("shift") == 1);
    e.key = 'q';
    resolver.event(e);
    CHECK(resolver.value("disabled") == 0);
    e.type = EventType::kJoyRemoved;
    e.joyPlayer = 7;
    resolver.event(e);
    CHECK(resolver.value("gear") == 1);
    e.joyPlayer = -1;
    resolver.event(e);
    CHECK(near(resolver.value("auxpedal"), .8f));
    e.joyPlayer = 1;
    resolver.event(e);
    CHECK(resolver.value("gear") == 0);
    e.type = EventType::kFocusLost;
    resolver.event(e);
    CHECK(resolver.value("move") == 0 && resolver.value("shift") == 0);
    resolver.setContext("menu");
    e.type = EventType::kMouseWheel;
    e.wheelY = 1;
    resolver.event(e);
    CHECK(resolver.value("scroll") == 1);
    resolver.beginFrame();
    CHECK(resolver.value("scroll") == 0);
}

void testConflictScopes() {
    const input::Action steering{"steering", "Steering", "controller", {"axis:0"},
                                 true,       true,       "controller", "steering"};
    const input::Action left{"left", "Left", "steering directions", {"axis:0-"}, true, true, "controller", "steering"};
    const input::Action brake{"brake", "Brake", "controller", {"axis:0-"}, true, true, "controller"};
    const input::Action menu{"menu", "Menu", "menu", {"axis:0-"}, true, true};
    CHECK(!input::actionsConflict(steering, left));
    CHECK(input::actionsConflict(left, brake));
    CHECK(!input::actionsConflict(left, menu));
    CHECK(input::actionsConflict(brake, steering));
}

void testExclusiveClaimChain() {
    input::Resolver resolver;
    resolver.configure({{"first", "First", "play", {"key:a"}, false, true},
                        {"second", "Second", "play", {"key:b"}, false, true},
                        {"third", "Third", "play", {"key:c"}, false, true}},
                       {});
    resolver.setBindingAliases({{"key:a", "key:b"}, {"key:b", "key:c"}});
    resolver.setContext("play");
    Event e{};
    e.type = EventType::kKeyDown;
    for (const char k : {'a', 'b', 'c'}) {
        e.key = k;
        resolver.event(e);
    }
    CHECK(resolver.value("third") == 1);
    CHECK(resolver.value("second") == 0);
    CHECK(resolver.value("first") == 1);
    e.type = EventType::kKeyUp;
    e.key = 'a';
    resolver.event(e);
    CHECK(resolver.value("third") == 0);
    CHECK(resolver.value("second") == 1);
}

void testSplitInputDeduplication() {
    const std::vector<input::Action> actions = {
        {"polled", "Polled", "play", {"pad:GamepadFaceDown"}, false, true},
        {"event", "Event", "play", {"joybutton:0", "joybutton:1"}, false, true}};
    input::Resolver polled;
    input::Resolver events;
    polled.configure(actions, {});
    events.configure(actions, {});
    polled.setContext("play");
    events.setContext("play");
    GamepadState pad;
    pad.buttons = 1u << kPadSouth;
    polled.controller(0, &pad);
    input::BindingAliases aliases;
    input::addNormalizedEventAliases(aliases, 0);
    Event e{};
    e.type = EventType::kJoyButtonDown;
    e.joyButton = 0;
    events.event(e);
    CHECK(events.value("event") == 1);
    events.suppressPolledEvents(polled, aliases);
    CHECK(events.value("event") == 0);
    CHECK(polled.value("polled") == 1);
    // No new SDL button-down event is needed when the polled owner releases.
    polled.controller(0, nullptr);
    events.suppressPolledEvents(polled, aliases);
    CHECK(events.value("event") == 1);
    polled.controller(0, &pad);
    events.suppressPolledEvents(polled, aliases);
    CHECK(events.value("event") == 0);
    e.joyButton = 1;
    events.event(e);
    events.suppressPolledEvents(polled, aliases);
    CHECK(events.value("event") == 1);
    polled.controller(0, nullptr);
    events.clear();
    e.joyButton = 0;
    events.event(e);
    events.suppressPolledEvents(polled, aliases);
    CHECK(events.value("event") == 1);
}

void testSplitSuppressionArbitration() {
    input::Resolver polled;
    input::Resolver events;
    polled.configure({{"first", "First", "play", {"physical:7"}, false, true},
                      {"blocked", "Blocked", "play", {"pad:GamepadFaceDown"}, false, true}},
                     {});
    events.configure({{"event", "Event", "play", {"joybutton:0"}, false, true}}, {});
    polled.setContext("play");
    events.setContext("play");
    GamepadState pad;
    pad.physicalButtons = 1u << 7;
    pad.buttons = 1u << kPadSouth;
    // The two polled bindings conflict, but only the rejected one aliases the
    // event under the supplied event mapping.
    polled.setBindingAliases({{"physical:7", "pad:GamepadFaceDown"}});
    polled.controller(0, &pad);
    CHECK(polled.value("first") == 1 && polled.value("blocked") == 0);
    Event e{};
    e.type = EventType::kJoyButtonDown;
    e.joyButton = 0;
    events.event(e);
    // Use a distinct action token on a second resolver to exercise a
    // non-transitive conflict chain.
    input::Resolver chain;
    chain.configure({{"a", "A", "play", {"physical:7"}, false, true}, {"b", "B", "play", {"physical:8"}, false, true}},
                    {});
    chain.setContext("play");
    chain.setBindingAliases({{"physical:7", "physical:8"}});
    pad.physicalButtons |= 1u << 8;
    chain.controller(0, &pad);
    events.suppressPolledEvents(chain, {{"physical:8", "joybutton:0"}});
    CHECK(chain.value("b") == 0 && events.value("event") == 1);
    chain.controller(0, nullptr);
    events.suppressPolledEvents(chain, {});
    CHECK(events.value("event") == 1);
}

void testVirtualJoystickScopes() {
    input::Action a{"joystick1.axis0", "First", "virtual-joysticks", {"axis:0+"}, true, true};
    input::Action b{"joystick2.axis0", "Second", "virtual-joysticks", {"axis:0+", "axis2:0+"}, true, true};
    input::Resolver resolver;
    resolver.configure({a, b}, {});
    resolver.setContext("virtual-joysticks");
    GamepadState first;
    GamepadState second;
    first.axes[0] = .8f;
    resolver.controller(0, &first);
    CHECK(near(resolver.value(a.id), .8f));
    CHECK(resolver.value(b.id) == 0);
    second.axes[0] = .6f;
    resolver.controller(1, &second);
    CHECK(near(resolver.value(b.id), .6f));
}

void testArmingReadiness() {
    GamepadState primary{};
    CHECK(settings::controllerNeutralForArming(primary));
    primary.axes[0] = .16f;
    CHECK(!settings::controllerNeutralForArming(primary));
    primary.axes[0] = 0;
    primary.physicalButtons = 1;
    CHECK(!settings::controllerNeutralForArming(primary));
    CHECK(primary.physicalButtons == 1);
    AuxiliaryInputState aux{};
    settings::PedalProfile profile;
    profile.axis[0] = 0;
    profile.rest[0] = 1;
    profile.full[0] = -1;
    CHECK(!settings::auxiliaryNeutralForArming(aux, &profile));
    aux.connected = true;
    CHECK(!settings::auxiliaryNeutralForArming(aux, &profile));
    aux.axisCount = 1;
    aux.axes[0] = 1;
    CHECK(settings::auxiliaryNeutralForArming(aux, &profile));
    aux.axes[0] = -1;
    CHECK(!settings::auxiliaryNeutralForArming(aux, &profile));
    CHECK(settings::auxiliaryNeutralForArming(aux, nullptr));
    CHECK(aux.connected && aux.axes[0] == -1);
    aux.buttons = 1;
    CHECK(!settings::auxiliaryNeutralForArming(aux, nullptr));
}

void testRepeatedRearming() {
    for (unsigned cycle = 0; cycle < 64; ++cycle) {
        bool armed = false;
        GamepadState state;
        state.axes[cycle % 6] = cycle % 2 == 0 ? 1.0f : -1.0f;
        state.physicalButtons = 1;
        settings::armReconnectedController(state, armed);
        CHECK(!armed && state.physicalButtons == 0);
        for (float axis : state.axes)
            CHECK(axis == 0);
        state.axes[0] = std::numeric_limits<float>::quiet_NaN();
        settings::armReconnectedController(state, armed);
        CHECK(!armed && state.axes[0] == 0);
        state.clutch = 1;
        settings::armReconnectedController(state, armed);
        CHECK(!armed && state.clutch == 0);
        settings::armReconnectedController(state, armed);
        CHECK(armed);
        state.buttons = 1;
        state.axes[0] = .8f;
        settings::armReconnectedController(state, armed);
        CHECK(state.buttons == 1 && near(state.axes[0], .8f));
    }
}

void testNonfiniteForce() {
    settings::ControllerProfile profile;
    for (float invalid : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
                          -std::numeric_limits<float>::infinity()}) {
        GamepadForce force;
        force.constant = force.spring = force.damper = force.vibration = invalid;
        force.springCentre = force.springSaturation = invalid;
        for (bool wheel : {false, true}) {
            const auto safe = settings::calibrateForce(force, profile, wheel);
            CHECK(safe.constant == 0 && safe.spring == 0 && safe.damper == 0 && safe.vibration == 0);
            CHECK(safe.springCentre == 0 && safe.springSaturation == 0);
        }
    }
}

void testReconnectArming() {
    bool armed = false;
    GamepadState state;
    state.name = "Wheel";
    state.wheel = true;
    state.axes[5] = .9f;
    state.physicalAxes[3] = -1;
    state.physicalButtons = 8;
    settings::armReconnectedController(state, armed);
    CHECK(!armed && state.axes[5] == 0 && state.physicalAxes[3] == 0 && state.physicalButtons == 0);
    CHECK(state.wheel && state.name == "Wheel");
    state.axes[0] = .1f;
    settings::armReconnectedController(state, armed);
    CHECK(armed && state.axes[0] == 0);
    state.axes[5] = .8f;
    settings::armReconnectedController(state, armed);
    CHECK(near(state.axes[5], .8f));
}

void testRuntimeEventAliasJoin() {
    input::Action a{"physical", "Physical", "game", {"physical:7"}, false, true};
    input::Action b{"event", "Event", "game", {"joybutton:0"}, false, true};
    input::Resolver resolver;
    resolver.configure({a, b}, {});
    resolver.setContext("game");
    GamepadState pad;
    pad.physicalButtons = 1u << 7;
    pad.bindingAliases.emplace_back("pad:GamepadFaceDown", "physical:7");
    resolver.controller(0, &pad);
    Event ev{};
    ev.type = EventType::kJoyButtonDown;
    ev.joyButton = 0;
    resolver.event(ev);
    CHECK(resolver.value(a.id) == 1 && resolver.value(b.id) == 1);
    input::BindingAliases events;
    input::addNormalizedEventAliases(events, 0);
    resolver.setBindingAliases(events);
    CHECK(resolver.value(a.id) == 1 && resolver.value(b.id) == 0);
    resolver.setBindingAliases({});
    CHECK(resolver.value(b.id) == 1);
}

void testExclusiveActions() {
    input::Resolver resolver;
    resolver.configure({{"first", "First", "play", {"pad:GamepadFaceDown"}, false, true},
                        {"second", "Second", "play", {"physical:7", "key:q"}, false, true},
                        {"shared", "Shared", "play", {"physical:7"}, false},
                        {"menu", "Menu", "menu", {"physical:7"}, false, true}},
                       {});
    // Backend-provided mappings travel with the sampled device.
    resolver.setContext("play");
    GamepadState pad;
    pad.buttons = 1u << kPadSouth;
    pad.physicalButtons = 1u << 7;
    pad.bindingAliases.emplace_back("pad:GamepadFaceDown", "physical:7");
    resolver.controller(0, &pad);
    CHECK(resolver.value("second") == 0);
    CHECK(resolver.value("first") == 1 && resolver.value("shared") == 1);
    pad.bindingAliases.clear();
    resolver.controller(0, &pad);
    CHECK(resolver.value("second") == 1);
    pad.bindingAliases.emplace_back("pad:GamepadFaceDown", "physical:7");
    resolver.controller(0, &pad);
    CHECK(resolver.value("second") == 0);
    Event e{};
    e.type = EventType::kKeyDown;
    e.key = 'q';
    resolver.event(e);
    CHECK(resolver.value("second") == 1);
    resolver.setContext("menu");
    resolver.controller(0, &pad);
    CHECK(resolver.value("menu") == 1 && resolver.value("first") == 0);
}

void testAuxiliaryRearming() {
    settings::PedalProfile profile;
    profile.axis[0] = 0;
    profile.rest[0] = 1;
    profile.full[0] = -1;
    bool armed = false;
    AuxiliaryInputState state;
    auto sample = [&](float axis, uint32_t buttons) {
        state.connected = true;
        state.axisCount = 1;
        state.axes[0] = axis;
        state.buttons = buttons;
        settings::armReconnectedAuxiliary(state, &profile, armed);
    };
    sample(-1, 0);
    CHECK(!armed && !state.connected && !state.inputReady);
    sample(1, 1);
    CHECK(!armed && !state.connected);
    sample(1, 0);
    CHECK(armed && !state.connected && !state.inputReady);
    sample(-1, 0);
    CHECK(state.connected && near(state.axes[0], -1));
    state = {};
    settings::armReconnectedAuxiliary(state, &profile, armed);
    CHECK(!armed);
    state.connected = true;
    settings::armReconnectedAuxiliary(state, &profile, armed);
    CHECK(!armed);
    state.connected = true;
    state.buttons = 4;
    settings::armReconnectedAuxiliary(state, nullptr, armed);
    CHECK(!armed && !state.connected);
    state.connected = true;
    settings::armReconnectedAuxiliary(state, nullptr, armed);
    CHECK(armed && !state.connected);
}

void testAuxiliaryCalibration() {
    const auto p = settings::pedalProfile({{"accelerator_axis", "0"},
                                           {"accelerator_rest", "1"},
                                           {"accelerator_full", "-1"},
                                           {"brake_axis", "1"},
                                           {"brake_rest", "-1"},
                                           {"brake_full", "1"},
                                           {"clutch_axis", "2"},
                                           {"clutch_rest", "0"},
                                           {"clutch_full", "1"}});
    GamepadState state;
    state.pedals.connected = true;
    state.pedals.axisCount = 3;
    state.pedals.axes[0] = 0;
    state.pedals.axes[1] = -1;
    state.pedals.axes[2] = 1;
    settings::calibrateAuxiliaryPedals(state, p, {});
    CHECK(near(state.axes[5], .5f) && near(state.axes[4], 0) && near(state.clutch, 1));
    state.pedals.axisCount = 1;
    settings::calibrateAuxiliaryPedals(state, p, {});
    CHECK(near(state.clutch, 0));
    state.pedals.connected = false;
    settings::calibrateAuxiliaryPedals(state, p, {});
    CHECK(near(state.axes[5], 0));
    const auto combined = settings::pedalProfile({{"accelerator_axis", "0"},
                                                  {"accelerator_rest", "0"},
                                                  {"accelerator_full", "1"},
                                                  {"brake_axis", "0"},
                                                  {"brake_rest", "0"},
                                                  {"brake_full", "-1"}});
    CHECK(combined.axis[0] == 0 && combined.axis[1] == 0);
    const auto invalid = settings::pedalProfile({{"accelerator_axis", "0"},
                                                 {"accelerator_rest", "0"},
                                                 {"accelerator_full", "1"},
                                                 {"brake_axis", "0"},
                                                 {"brake_rest", "0"},
                                                 {"brake_full", ".5"}});
    CHECK(invalid.axis[0] == -1 && invalid.axis[1] == -1);
}

void testCalibration() {
    const auto p = settings::controllerProfile({{"dead_zone", "0.2"},
                                                {"sensitivity", "1"},
                                                {"invert_left_y", "1"},
                                                {"steering_left", "-0.8"},
                                                {"steering_centre", "0.1"},
                                                {"steering_right", "0.9"},
                                                {"steering_curve", "2"},
                                                {"pedal_curve", "2"},
                                                {"wheel_force", "0.25"},
                                                {"wheel_auto_centre", "0.5"},
                                                {"vibration", "nan"}});
    CHECK(near(p.vibration, 1));
    GamepadState pad;
    pad.axes[0] = .1f;
    pad.axes[1] = .6f;
    settings::calibrateController(pad, p);
    CHECK(near(pad.axes[0], 0) && near(pad.axes[1], -.5f));
    GamepadState wheel;
    wheel.wheel = true;
    wheel.axes[0] = .5f;
    wheel.axes[5] = .5f;
    wheel.clutch = .5f;
    settings::calibrateController(wheel, p);
    CHECK(near(wheel.axes[0], .25f) && near(wheel.axes[5], .25f) && near(wheel.clutch, .25f));
    GamepadForce force;
    force.constant = .8f;
    force.spring = 1;
    force = settings::calibrateForce(force, p, true);
    CHECK(near(force.constant, .2f) && near(force.spring, .25f));
    CHECK(near(force.springSaturation, .25f));
    const auto individual = settings::controllerProfile({{"wheel_force", "0.5"},
                                                         {"wheel_constant_gain", "0.4"},
                                                         {"wheel_spring_gain", "0.2"},
                                                         {"wheel_damper_gain", "0"},
                                                         {"wheel_vibration_gain", "0.8"},
                                                         {"invert_force_feedback", "1"}});
    GamepadForce all;
    all.constant = .5f;
    all.spring = all.damper = all.vibration = 1;
    all.springCentre = .3f;
    const auto scaled = settings::calibrateForce(all, individual, true);
    CHECK(near(scaled.constant, -.1f) && near(scaled.spring, .1f) && near(scaled.springSaturation, .1f));
    CHECK(near(scaled.damper, 0) && near(scaled.vibration, .4f) && near(scaled.springCentre, .3f));
    const auto padForce = settings::calibrateForce(all, individual, false);
    CHECK(near(padForce.constant, .5f) && near(padForce.vibration, 1));
    // A stick's spring and damper are kept both ways, by the vibration's
    // strength; a wheel has none along Y.
    CHECK(near(padForce.spring, 1) && near(padForce.damper, 1) && near(padForce.springCentre, .3f));
    GamepadForce stick;
    stick.spring = stick.springY = stick.damperY = 1;
    stick.springCentreY = .4f;
    stick.constantY = .2f;
    stick.autoCentre = true;
    const auto half = settings::calibrateForce(
        stick, settings::controllerProfile({{"vibration", "0.5"}, {"invert_left_y", "1"}}), false);
    CHECK(near(half.spring, .5f) && near(half.springY, .5f) && near(half.damperY, .5f) && half.autoCentre);
    CHECK(near(half.springSaturation, .5f) && near(half.springSaturationY, .5f));
    CHECK(near(half.springCentreY, -.4f) && near(half.constantY, -.1f));
    CHECK(!settings::calibrateForce(stick, settings::controllerProfile({{"vibration", "0"}}), false).autoCentre);
    const auto turned = settings::calibrateForce(stick, individual, true);
    CHECK(turned.springY == 0 && turned.damperY == 0 && turned.springCentreY == 0);
    auto motors = settings::fallbackRumble(half, false, false);
    CHECK(near(motors.first, .1f) && motors.second == 0); // the push, not the spring
    GamepadForce fallback;
    fallback.constant = -.6f;
    fallback.vibration = .7f;
    fallback.vibrationPeriodMs = 40;
    motors = settings::fallbackRumble(fallback, false, false);
    CHECK(near(motors.first, .6f) && near(motors.second, .7f));
    motors = settings::fallbackRumble(fallback, true, false);
    CHECK(near(motors.first, 0) && near(motors.second, .7f));
    motors = settings::fallbackRumble(fallback, false, true);
    CHECK(near(motors.first, .6f) && near(motors.second, 0));
    GamepadForce ahead;
    ahead.constantY = -.3f;
    ahead.constant = .4f;
    CHECK(std::fabs(settings::fallbackRumble(ahead, false, false).first - .5f) < 1e-4f);
    CHECK(std::fabs(settings::fallbackRumble(ahead, true, false).first - .3f) < 1e-4f);
    CHECK(settings::calibrateForce(ahead, individual, true).constantY == 0);
    motors = settings::fallbackRumble(fallback, true, true);
    CHECK(near(motors.first, 0) && near(motors.second, 0));
    fallback.vibrationPeriodMs = 100;
    motors = settings::fallbackRumble(fallback, false, false);
    CHECK(near(motors.first, 1) && near(motors.second, 0));
    GamepadForce malformed;
    malformed.constant = 10;
    malformed.spring = -1;
    malformed.damper = 10;
    malformed.vibration = -1;
    malformed.springCentre = 10;
    malformed.autoCentre = true;
    const auto safe = settings::calibrateForce(malformed, p, true);
    CHECK(near(safe.constant, .25f) && near(safe.spring, 0) && near(safe.damper, .25f));
    CHECK(near(safe.vibration, 0) && near(safe.springCentre, 1));
    auto disabled = p;
    disabled.wheelForce = 0;
    const auto silent = settings::calibrateForce(malformed, disabled, true);
    CHECK(silent.constant == 0 && silent.damper == 0 && !silent.autoCentre);
    const auto invalid =
        settings::controllerProfile({{"steering_left", "1"}, {"steering_right", "-1"}, {"dead_zone", "99"}});
    CHECK(near(invalid.steeringLeft, -1) && near(invalid.steeringRight, 1) && near(invalid.deadZone, .45f));
}
} // namespace

static const reluva::test::Suite kSuite(
    "common.unit.input_actions",
    {
        {"config external changes", testConfigExternalChanges},
        {"config binding adapter", [](const std::filesystem::path &dir) { testConfigBindingAdapter(dir); }},
        {"binding authority", [](const std::filesystem::path &) { testBindingAuthority(); }},
        {"binding storage preflight", [](const std::filesystem::path &) { testBindingStoragePreflight(); }},
        {"binding resolution", [](const std::filesystem::path &) { testBindingResolution(); }},
        {"binding sync transaction", [](const std::filesystem::path &) { testBindingSyncTransaction(); }},
        {"binding sync safety", [](const std::filesystem::path &) { testBindingSyncSafety(); }},
        {"binding reconciliation", [](const std::filesystem::path &) { testBindingReconciliation(); }},
        {"camera neutral gate", [](const std::filesystem::path &) { testCameraNeutralGate(); }},
        {"cross source action edge", [](const std::filesystem::path &) { testCrossSourceActionEdge(); }},
        {"key names", [](const std::filesystem::path &) { testKeyNames(); }},
        {"keypad keys", [](const std::filesystem::path &) { testKeypadKeys(); }},
        {"inputs bound together", [](const std::filesystem::path &) { testBoundTogether(); }},
        {"adventure action edges", [](const std::filesystem::path &) { testAdventureActionEdges(); }},
        {"binding conflicts", [](const std::filesystem::path &) { testBindings(); }},
        {"force retry cooldown", [](const std::filesystem::path &) { testForceRetry(); }},
        {"controller source changes", [](const std::filesystem::path &) { testControllerSourceChange(); }},
        {"analogue filtering", [](const std::filesystem::path &) { testAnalogueFilter(); }},
        {"stable axis capture", [](const std::filesystem::path &) { testStableAxes(); }},
        {"stable position capture", [](const std::filesystem::path &) { testStablePosition(); }},
        {"direct gear selection", [](const std::filesystem::path &) { testGearSelection(); }},
        {"malformed input events", [](const std::filesystem::path &) { testMalformedInputEvents(); }},
        {"nonfinite resolver samples", [](const std::filesystem::path &) { testNonfiniteResolver(); }},
        {"resolver state", [](const std::filesystem::path &) { testResolver(); }},
        {"Unreal context suspension", [](const std::filesystem::path &) { testUnrealContextSuspension(); }},
        {"Unreal short actions", [](const std::filesystem::path &) { testUnrealShortActions(); }},
        {"Unreal gameplay input", [](const std::filesystem::path &) { testUnrealGameplayInput(); }},
        {"native mouse reservation", [](const std::filesystem::path &) { testNativeMouseReservation(); }},
        {"native key reservation", [](const std::filesystem::path &) { testNativeKeyReservation(); }},
        {"native controller reservation", [](const std::filesystem::path &) { testNativeControllerReservation(); }},
        {"combined event arbitration", [](const std::filesystem::path &) { testCombinedEventArbitration(); }},
        {"exclusive actions", [](const std::filesystem::path &) { testExclusiveActions(); }},
        {"runtime event alias join", [](const std::filesystem::path &) { testRuntimeEventAliasJoin(); }},
        {"repeated rearming", [](const std::filesystem::path &) { testRepeatedRearming(); }},
        {"nonfinite force", [](const std::filesystem::path &) { testNonfiniteForce(); }},
        {"reconnect arming", [](const std::filesystem::path &) { testReconnectArming(); }},
        {"arming readiness", [](const std::filesystem::path &) { testArmingReadiness(); }},
        {"virtual joystick scopes", [](const std::filesystem::path &) { testVirtualJoystickScopes(); }},
        {"directional axis aliases", [](const std::filesystem::path &) { testDirectionalAxisAliases(); }},
        {"split suppression arbitration", [](const std::filesystem::path &) { testSplitSuppressionArbitration(); }},
        {"split input deduplication", [](const std::filesystem::path &) { testSplitInputDeduplication(); }},
        {"exclusive claim chain", [](const std::filesystem::path &) { testExclusiveClaimChain(); }},
        {"runtime conflict scopes", [](const std::filesystem::path &) { testConflictScopes(); }},
        {"calibration", [](const std::filesystem::path &) { testCalibration(); }},
        {"auxiliary calibration", [](const std::filesystem::path &) { testAuxiliaryCalibration(); }},
        {"auxiliary rearming", [](const std::filesystem::path &) { testAuxiliaryRearming(); }},
    });
