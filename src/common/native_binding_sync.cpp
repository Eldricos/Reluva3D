// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/native_binding_sync.h"

#include "common/log.h"

namespace reluva::input {

bool synchronizeNativeBindings(Config &config, const std::string &target, const std::vector<Action> &actions,
                               NativeBindingAdapter &native, bool entering, bool &blocked) {
    auto report = [&](const std::string &message) { config.setBindingSyncOutcome(target, message); };
    auto label = [&](const std::string &key) {
        for (const auto &action : actions)
            if (input::bindingKey(action) == key)
                return action.label;
        return key;
    };
    // Consume explicit authority before validation, including malformed baselines.
    const auto request = entering ? config.takeBindingAuthority(target) : std::string();
    input::BindingConflictResolution resolution;
    const bool reviewed = entering && config.takeBindingConflictReview(target, resolution);
    input::ConfigBindingAdapter launcher(config, target, actions);
    std::set<std::string> invalid;
    const auto baseline = launcher.readBaseline(invalid);
    if (!invalid.empty()) {
        blocked = true;
        report("Malformed synchronization baseline; inspect settings before retrying.");
        log::warning("Native binding synchronization: malformed baseline");
        return false;
    }
    // Only synchronize already enrolled actions. Initial enrollment
    // requires explicit user selection of native or launcher authority.
    std::vector<input::Action> enrolled;
    for (const auto &action : actions)
        if (baseline.count(input::bindingKey(action)))
            enrolled.push_back(action);
    auto comparison = baseline;
    const bool explicitNative = entering && request == "native";
    const bool explicitLauncher = entering && request == "launcher";
    auto &reviews = config.bindingConflictReviews;
    bool explicitResolution = false;
    if (reviewed) {
        if (!explicitNative && !explicitLauncher) {
            if (!input::bindingResolutionBaseline(enrolled, baseline, launcher.readBindings(), native.readBindings(),
                                                  resolution, comparison)) {
                blocked = true;
                report("Reviewed controls changed or choices were incomplete; review conflicts again.");
                return false;
            }
            explicitResolution = true;
        }
    }
    if (explicitNative || explicitLauncher) {
        const auto launcherValues = launcher.readBindings();
        const auto nativeValues = native.readBindings();
        // Only explicit launcher bindings are eligible when choosing
        // launcher authority; missing keys mean native defaults.
        enrolled.clear();
        for (const auto &action : actions) {
            const auto key = input::bindingKey(action);
            if (nativeValues.count(key) && launcherValues.count(key) && (explicitNative || config.has(target, key)))
                enrolled.push_back(action);
        }
        const auto selected = input::bindingAuthorityBaseline(enrolled, launcherValues, nativeValues,
                                                              explicitNative ? input::BindingSyncAuthority::kNative
                                                                             : input::BindingSyncAuthority::kLauncher);
        for (const auto &[key, tokens] : selected)
            comparison[key] = tokens;
    }
    if (enrolled.empty()) {
        if (explicitNative || explicitLauncher)
            report("No eligible native controls were found for the requested operation.");
        return false;
    }
    input::BindingSyncCoordinator coordinator;
    const auto launcherBefore = launcher.readBindings();
    const auto nativeBefore = native.readBindings();
    const auto result = coordinator.synchronize(enrolled, comparison, launcher, native, {},
                                                explicitNative || explicitLauncher || explicitResolution);
    reviews.erase(target);
    // An import, export or reviewed choice is asked for once: rejected, it
    // isn't tried again against the ordinary baseline this session.
    if ((explicitNative || explicitLauncher || explicitResolution) &&
        result.status != input::BindingSyncStatus::kApplied)
        blocked = true;
    if (result.status == input::BindingSyncStatus::kConflict &&
        !input::reconcileBindings(enrolled, baseline, launcherBefore, nativeBefore).conflicts.empty())
        reviews[target] = {baseline, launcherBefore, nativeBefore, {}};
    if (result.status != input::BindingSyncStatus::kApplied) {
        std::string message;
        switch (result.status) {
        case input::BindingSyncStatus::kBusy:
            message = "Synchronization is already running.";
            log::warning("Native binding synchronization is already running");
            break;
        case input::BindingSyncStatus::kConflict:
            message = "Conflicting controls; review bindings before choosing authority.";
            log::warning("Native binding synchronization conflict: choose authority in the launcher");
            break;
        case input::BindingSyncStatus::kRejected:
            message = "Synchronization rejected; check unsupported or overlapping controls.";
            log::warning("Native binding synchronization rejected: check unsupported or overlapping controls");
            break;
        case input::BindingSyncStatus::kFailed:
            message = "Synchronization failed; changes were not acknowledged.";
            log::warning("Native binding synchronization failed: changes were not acknowledged");
            break;
        case input::BindingSyncStatus::kRecoveryRequired:
            blocked = true;
            message = "Recovery required; inspect both configurations before retrying.";
            log::warning(
                "Native binding synchronization requires recovery: inspect both configurations before retrying");
            break;
        case input::BindingSyncStatus::kApplied:
            break;
        }
        for (const auto &key : result.plan.conflicts)
            log::warning("Native binding conflict: %s", key.c_str());
        for (const auto &key : result.plan.unavailable)
            log::warning("Native binding unavailable: %s", key.c_str());
        for (const auto &key : result.plan.refused)
            log::warning("Native binding refused: %s", key.c_str());
        for (const auto &key : result.plan.conflicts)
            message += "\nConflict: " + key;
        for (const auto &key : result.plan.refused)
            message += "\nThe game can't take this: " + label(key);
        for (const auto &key : result.plan.unavailable)
            message += "\nUnavailable: " + key;
        report(message);
        return false;
    }
    if (explicitNative || explicitLauncher || explicitResolution || !result.plan.toNative.empty() ||
        !result.plan.toLauncher.empty() || !result.plan.unavailable.empty()) {
        std::string message = "Supported controls synchronized.";
        for (const auto &key : result.plan.unavailable)
            message += "\nUnavailable: " + key;
        report(message);
    }
    return true;
}

void useAcknowledgedNativeBindings(BindingSettings &settings, const BindingSnapshot &baseline,
                                   const BindingSnapshot &native) {
    for (const auto &[key, tokens] : baseline) {
        const auto n = native.find(key);
        const auto l = settings.find(key);
        if (n != native.end() && n->second == tokens && l != settings.end() && l->second == encodeBindings(tokens))
            settings.erase(l);
    }
}

} // namespace reluva::input
