// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once
#include "common/events.h"
#include <map>
#include <utility>
#include <set>
#include <string>
#include <vector>

namespace reluva {
class Config;
}

namespace reluva::input {

/** Stable, backend-independent action declaration. */
struct Action {
    std::string id;
    std::string label;
    std::string context;
    std::vector<std::string> defaultBindings;
    bool analogue = false;
    bool exclusive = false;           ///< Opt in to deterministic cross-action conflict protection.
    std::string conflictContext = {}; ///< Optional shared runtime conflict scope; does not change the saved key.
    std::string conflictGroup = {};   ///< Nonempty matching groups intentionally share controls.
    bool oneBinding = false;          ///< The game takes one input for it: a new binding replaces the old.
    /** Inputs the game can't tell apart (an arrow and its keypad digit): bound and removed together. */
    std::vector<std::vector<std::string>> boundTogether = {};
    /** Those of a conflictGroup with the same one still can't share: accelerating and braking, say. */
    std::string conflictOpposites = {};
};

/** The inputs `token` is bound with for `action`, itself first; just itself if it has no group. */
std::vector<std::string> boundWith(const Action &action, const std::string &token);
/** The conflictContext of actions that work in every context. */
inline constexpr const char *kEveryContext = "*";
/** Whether actions share a conflict scope and are not intentional partners. */
bool actionsConflict(const Action &a, const Action &b);
/** Decode alternatives separated by semicolons; an empty override is unbound. */
std::vector<std::string> bindings(const std::string &value);
/** Encode alternative input tokens for an INI value. */
std::string encodeBindings(const std::vector<std::string> &values);
/** Reject unknown or malformed input tokens before saving or using them. */
bool validBinding(const std::string &token);
/** Whether two tokens can activate the same physical input in the same context. */
bool bindingsConflict(const std::string &a, const std::string &b);
/** Known aliases between calibrated controls and raw inputs, supplied by the frontend. */
using BindingAliases = std::vector<std::pair<std::string, std::string>>;
/** Check direct overlap and known hardware aliases without assuming unknown SDL mappings. */
bool bindingsConflict(const std::string &a, const std::string &b, const BindingAliases &aliases);
/** Add aliases for engines consuming normalized joystick events (not legacy raw SDL events). */
void addNormalizedEventAliases(BindingAliases &aliases, int player);
/** Map each standardized axis direction to the raw signs reached by a linear SDL binding. */
void addAxisAliases(BindingAliases &aliases, const std::string &standard, const std::string &raw, float inputMin,
                    float inputMax, float outputMin, float outputMax);
/** Add raw directions reached during a calibrated pedal's active travel. */
void addPedalAliases(BindingAliases &aliases, const std::string &standard, const std::string &raw, float rest,
                     float full);

/** Whether a configured binding in the context reserves the given native token. */
bool reservesNativeBinding(const std::vector<std::string> &bindings, const std::string &token,
                           const BindingAliases &aliases);

/** Whether a physical key is reserved by a binding, including a modified chord. */
bool reservesNativeKey(const std::vector<std::string> &bindings, uint32_t key);

/** Preserve unclaimed mouse motion directions for native gameplay. */
float unreservedMouseMotion(const std::vector<std::string> &bindings, char axis, float delta);

/** Mask reserved native controls selected by the bit masks; leave source metadata intact. */
void maskReservedController(GamepadState &state, const std::vector<std::string> &reserved,
                            const BindingAliases &eventAliases, uint32_t axisMask = 0x3f, uint32_t buttonMask = ~0u,
                            int player = 0);

/** A complete, losslessly translated native action; absent entries are not supported or not readable. */
using BindingSnapshot = std::map<std::string, std::vector<std::string>>;

/** Reconciliation never writes either store; adapters must validate and commit the proposed changes. */
struct BindingSyncPlan {
    BindingSnapshot toNative;
    BindingSnapshot toLauncher;
    std::set<std::string> conflicts;
    std::set<std::string> unavailable;
    /** Changes a side refused on its own, as far as each can be told apart: why a sync was rejected. */
    std::set<std::string> refused;
};

/** Stable setting key shared by the resolver, launcher and native adapters. */
std::string bindingKey(const Action &action);

/** Three-way reconciliation against the last acknowledged common snapshot. */
BindingSyncPlan reconcileBindings(const std::vector<Action> &actions, const BindingSnapshot &baseline,
                                  const BindingSnapshot &launcher, const BindingSnapshot &native);

/** Validate complete alternatives without silently dropping malformed or excess tokens. */
bool validBindingList(const std::vector<std::string> &tokens);

/** Binding origin is kept separate from its effective value, including explicit empty overrides. */
enum class BindingOrigin { kDefault, kGlobal, kEngine, kTarget };

struct ScopedBinding {
    BindingOrigin origin = BindingOrigin::kDefault;
    std::vector<std::string> tokens;
    bool valid = false;
};

using BindingSettings = std::map<std::string, std::string>;

/** Resolve a binding without silently discarding malformed alternatives. */
ScopedBinding scopedBinding(const Action &action, const BindingSettings &global, const BindingSettings &engine,
                            const BindingSettings &target);

/** Decode an exact snapshot; malformed entries are omitted and reported separately. */
BindingSnapshot decodeBindingSnapshot(const std::vector<Action> &actions, const BindingSettings &settings,
                                      std::set<std::string> &invalid);

/** Return only actions whose proposed values were read back identically from both stores. */
BindingSnapshot acknowledgedBindings(const std::vector<Action> &actions, const BindingSnapshot &launcher,
                                     const BindingSnapshot &native);

/** Identify newly introduced cross-action overlaps, including known device aliases. */
std::set<std::string> newBindingConflicts(const std::vector<Action> &actions, const BindingSnapshot &before,
                                          const BindingSnapshot &after, const BindingAliases &aliases);

/** Native adapters may expose only complete, losslessly representable actions. */
class NativeBindingAdapter {
public:
    virtual ~NativeBindingAdapter() = default;
    virtual BindingSnapshot readBindings() const = 0;
    /** Check backing-store provenance even when no binding write is planned. */
    virtual bool storageUnchanged() const { return true; }
    /** Validate the entire batch without side effects, including opaque native command ownership. */
    virtual bool canApplyBindings(const BindingSnapshot &expected, const BindingSnapshot &changes) const = 0;
    /** Compare against expected again and apply atomically, or leave native state unchanged. */
    virtual bool applyBindings(const BindingSnapshot &expected, const BindingSnapshot &changes) = 0;
    /** Restore native state after a successful write in the current transaction. */
    virtual bool rollbackBindings(const BindingSnapshot &expected, const BindingSnapshot &previous) {
        return applyBindings(expected, previous);
    }
    /** Release any transaction-local recovery state after successful acknowledgement. */
    virtual void finishTransaction() {}
    /** Finalize and report late storage failure without breaking existing adapters. */
    virtual bool finishTransactionChecked() {
        finishTransaction();
        return storageUnchanged();
    }
};

/** Store baseline metadata in the existing target section, never in inherited settings. */
BindingSettings encodeBindingBaseline(const BindingSnapshot &snapshot);
BindingSnapshot decodeBindingBaseline(const std::vector<Action> &actions, const BindingSettings &target,
                                      std::set<std::string> &invalid);

/** Launcher adapter writes only the target's explicitly authorized binding changes. */
class LauncherBindingAdapter : public NativeBindingAdapter {
public:
    /** Save matching baseline metadata with the target settings, without changing binding values. */
    virtual bool saveBaseline(const BindingSnapshot &baseline) = 0;
    /** Restore exact scoped state after a successful write in this transaction. */
    bool rollbackBindings(const BindingSnapshot &expected, const BindingSnapshot &previous) override {
        return applyBindings(expected, previous);
    }
    void finishTransaction() override {}
};

/** Target-local Config implementation. A transaction must own the config on the UI thread. */
class ConfigBindingAdapter : public LauncherBindingAdapter {
public:
    ConfigBindingAdapter(Config &config, std::string target, std::vector<Action> actions);
    BindingSnapshot readBindings() const override;
    bool storageUnchanged() const override;
    bool canApplyBindings(const BindingSnapshot &expected, const BindingSnapshot &changes) const override;
    bool applyBindings(const BindingSnapshot &expected, const BindingSnapshot &changes) override;
    bool rollbackBindings(const BindingSnapshot &expected, const BindingSnapshot &previous) override;
    bool saveBaseline(const BindingSnapshot &baseline) override;
    void finishTransaction() override;
    BindingSnapshot readBaseline(std::set<std::string> &invalid) const;

private:
    bool validTarget() const;
    Config &_config;
    std::string _target;
    std::vector<Action> _actions;
    BindingSettings _before;
    BindingSettings _written;
    bool _pending = false;
};

/** Explicit authority for initial enrollment or conflict resolution. */
enum class BindingSyncAuthority { kNative, kLauncher };

/** Build a synthetic comparison baseline for an explicitly selected source. */
BindingSnapshot bindingAuthorityBaseline(const std::vector<Action> &actions, const BindingSnapshot &launcher,
                                         const BindingSnapshot &native, BindingSyncAuthority authority);

/** Exact reviewed state and explicit authority for each divergent action. */
struct BindingConflictResolution {
    BindingSnapshot baseline;
    BindingSnapshot launcher;
    BindingSnapshot native;
    std::map<std::string, BindingSyncAuthority> choices;
    bool confirmed = false;
};

/** Reject stale, incomplete or non-divergent choices without modifying the comparison baseline. */
bool bindingResolutionBaseline(const std::vector<Action> &actions, const BindingSnapshot &baseline,
                               const BindingSnapshot &launcher, const BindingSnapshot &native,
                               const BindingConflictResolution &resolution, BindingSnapshot &comparison);

enum class BindingSyncStatus { kApplied, kBusy, kConflict, kRejected, kFailed, kRecoveryRequired };

struct BindingSyncResult {
    BindingSyncStatus status = BindingSyncStatus::kRejected;
    BindingSyncPlan plan;
};

/** A single target's synchronous transaction coordinator; use on the owning UI thread. */
class BindingSyncCoordinator {
public:
    BindingSyncResult synchronize(const std::vector<Action> &actions, const BindingSnapshot &baseline,
                                  LauncherBindingAdapter &launcher, NativeBindingAdapter &native,
                                  const BindingAliases &aliases, bool forceBaselineSave = false);

private:
    bool _busy = false;
};

/** Action state owned by an engine. Feed events and calibrated controller samples once per tick. */
class Resolver {
public:
    /** Load declarations and per-game overrides; missing keys use native defaults. */
    void configure(const std::vector<Action> &actions, const std::map<std::string, std::string> &settings);
    /** Supply confirmed hardware/event aliases for exclusive action arbitration. */
    void setBindingAliases(BindingAliases aliases);
    /** Switch context and discard held input to avoid carrying actions between menus and play. */
    void setContext(std::string context);
    /** Clear transient wheel and mouse motion before processing a new tick. */
    void beginFrame();
    /** Consume wheel impulse without discarding accumulated mouse motion. */
    void clearWheel() { _wheel = 0; }
    /** Consume a backend-independent event; focus loss releases held inputs. */
    void event(const Event &event);
    /** Update the normalized state for one player; null releases a disconnected pad. */
    void controller(int player, const GamepadState *state);
    /** Clear all held and transient input. */
    void clear();
    /** Strongest alternative value, signed for analogue actions; digital values are zero or one. */
    float value(const std::string &id) const;
    /** Temporarily mask normalized event tokens represented by accepted polled bindings. */
    void suppressPolledEvents(const Resolver &polled, const BindingAliases &aliases);

private:
    float tokenValue(const std::string &token) const;
    void clearEventSuppression();
    using AcceptedBinding = std::pair<const Action *, const std::string *>;
    std::vector<AcceptedBinding> acceptedBindings() const;
    struct Entry {
        Action action;
        std::vector<std::string> tokens;
    };
    std::vector<Entry> _actions;
    BindingAliases _aliases;
    std::string _context;
    std::set<uint32_t> _keys;
    uint16_t _mods = 0;
    uint32_t _mouse = 0;
    uint32_t _joyButtons[2] = {};
    uint8_t _hat[2] = {};
    std::map<int, float> _joyAxes[2];
    uint32_t _suppressedButtons[2] = {};
    uint8_t _suppressedHat[2] = {};
    std::set<int> _suppressedAxes[2];
    GamepadState _pads[2];
    float _wheel = 0;
    float _mouseX = 0;
    float _mouseY = 0;
};
/** Digital action edges with neutral rearming after context changes. */
class ActionEdges {
public:
    bool armed() const { return _armed; }
    /** Mark an action already delivered by another input path. */
    void markHeld(const std::string &id) { _held.insert(id); }
    void disarm() { _armed = false; }
    void clear() {
        _held.clear();
        disarm();
    }
    bool neutral() const { return _held.empty(); }
    void rearmIfNeutral() {
        if (neutral())
            _armed = true;
    }
    /** Coupled sources may rearm only when both have been observed neutral. */
    void rearmTogether(ActionEdges &other) {
        if (neutral() && other.neutral()) {
            _armed = true;
            other._armed = true;
        }
    }
    std::set<std::string> observe(const Resolver &resolver, const std::vector<Action> &actions) {
        std::set<std::string> held;
        std::set<std::string> pressed;
        for (const auto &action : actions) {
            if (resolver.value(action.id) == 0)
                continue;
            held.insert(action.id);
            if (_armed && !_held.count(action.id))
                pressed.insert(action.id);
        }
        _held = std::move(held);
        return pressed;
    }

private:
    bool _armed = false;
    std::set<std::string> _held;
};
} // namespace reluva::input
