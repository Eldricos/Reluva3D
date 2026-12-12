// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A session's two-way synchronization of a target's launcher bindings with
// its game's own key configuration (the rules: docs/gameplay-integration.md,
// "Stage 4 native controls: groups, rules and decisions").

#include "common/config.h"
#include "common/input_actions.h"

#include <string>
#include <vector>

namespace reluva::input {

/**
 * Synchronizes the actions the target has enrolled (those in its baseline),
 * as a session starts (`entering`, when the launcher's queued authority
 * requests and reviewed conflicts are taken) or ends. The outcome a player
 * should see is left in Config::setBindingSyncOutcome.
 * @param blocked Set when the session should not try again (a malformed
 *                baseline, stale reviewed choices, a rejected import,
 *                export or reviewed choice, recovery required).
 * @return True when both sides are acknowledged in step.
 */
bool synchronizeNativeBindings(Config &config, const std::string &target, const std::vector<Action> &actions,
                               NativeBindingAdapter &native, bool entering, bool &blocked);

/**
 * Drops from a session's settings the bindings the game's own configuration
 * now holds as acknowledged, so the native side drives them and the
 * launcher's copy doesn't override them twice.
 */
void useAcknowledgedNativeBindings(BindingSettings &settings, const BindingSnapshot &baseline,
                                   const BindingSnapshot &native);

} // namespace reluva::input
