// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/control_sync.h"

#include "engines/jedi/game/control_list.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace reluva::jedi {

namespace {

constexpr size_t kKeysAt = 201;
constexpr size_t kMouseAt = 242;

// The mouse's buttons, by their numbers in the file from this one.
constexpr uint8_t kFirstButton = 5;
constexpr const char *kButtons[] = {"mouse:left", "mouse:right", "mouse:middle"};

// The keys that do the same in strafe mode, and two more, have places of
// their own, and INSTALL.EXE writes them with the first.
struct Twin {
    size_t place;
    size_t twin;
};
constexpr Twin kTwins[] = {{0, 10}, {0, 24}, {1, 11}, {1, 23}, {2, 20}, {3, 19}};

struct Inputs {
    uint8_t key = 0;
    uint8_t button = 0;
};

bool isInFile(const ControlInfo &info) {
    return !isAnalogue(info.control) && (info.key >= 0 || info.mouse >= 0);
}

Inputs inputsOf(const GameSettings &settings, const ControlInfo &info) {
    Inputs inputs;
    if (info.key >= 0)
        inputs.key = settings.file[kKeysAt + size_t(info.key)];
    if (info.mouse >= 0)
        inputs.button = settings.file[kMouseAt + size_t(info.mouse)];
    return inputs;
}

/** The launcher's names for them; nothing if it hasn't any for one. */
std::optional<std::vector<std::string>> namesOf(const Inputs &inputs) {
    std::vector<std::string> names = keyNames(inputs.key);
    if (inputs.key != 0 && names.empty())
        return std::nullopt;
    if (inputs.button != 0) {
        if (inputs.button < kFirstButton || inputs.button >= kFirstButton + std::size(kButtons))
            return std::nullopt;
        names.emplace_back(kButtons[inputs.button - kFirstButton]);
    }
    return names;
}

/** And back; nothing for what the file can't have. */
std::optional<Inputs> inputsOf(const std::vector<std::string> &names) {
    if (!input::validBindingList(names))
        return std::nullopt;
    Inputs inputs;
    std::vector<std::string> keys;
    for (const std::string &name : names) {
        const auto button = std::ranges::find(kButtons, name);
        if (button == std::end(kButtons))
            keys.push_back(name);
        else if (std::exchange(inputs.button, uint8_t(kFirstButton + (button - std::begin(kButtons)))) != 0)
            return std::nullopt;
    }
    inputs.key = scanCodeOf(keys);
    if (!keys.empty() && inputs.key == 0)
        return std::nullopt;
    return inputs;
}

/** Whether the game does something else with a key, which no setting changes. */
bool isFixed(uint8_t scanCode) {
    return scanCode != 0 && std::ranges::any_of(controlList(), [scanCode](const ControlInfo &info) {
               if (info.key >= 0)
                   return false;
               const std::vector<std::string> names = input::bindings(info.defaults);
               // Those that move the map do so only with the map's own key.
               const bool movesMap = info.control >= Control::kMapUp && info.control <= Control::kMapRight;
               return !movesMap && scanCodeOf(names) == scanCode;
           });
}

} // namespace

SettingsBindingAdapter::SettingsBindingAdapter(std::filesystem::path install, std::filesystem::path folder)
    : _install(std::move(install)), _folder(std::move(folder)), _files(_install, _folder) {
    _files.read();
}

input::BindingSnapshot SettingsBindingAdapter::readBindings() const {
    input::BindingSnapshot snapshot;
    for (const ControlInfo &info : controlList()) {
        if (!isInFile(info))
            continue;
        const Inputs inputs = inputsOf(_files.settings, info);
        const auto names = namesOf(inputs);
        if (!names)
            continue;
        const std::string key = bindingKeyOf(info);
        const auto preferred = _preferred.find(key);
        const auto same = preferred == _preferred.end() ? std::nullopt : inputsOf(preferred->second);
        const bool isSame = same && same->key == inputs.key && same->button == inputs.button;
        snapshot[key] = isSame ? preferred->second : *names;
    }
    return snapshot;
}

bool SettingsBindingAdapter::storageUnchanged() const {
    PlayerFiles now(_install, _folder);
    now.read();
    return now.settings.encode() == _files.settings.encode();
}

std::optional<GameSettings> SettingsBindingAdapter::prepare(const input::BindingSnapshot &expected,
                                                            const input::BindingSnapshot &changes) const {
    if (_folder.empty() || !storageUnchanged() || readBindings() != expected)
        return std::nullopt;
    GameSettings settings = _files.settings;
    std::vector<const ControlInfo *> changed;
    for (const auto &[key, names] : changes) {
        const auto info = std::ranges::find(controlList(), key, bindingKeyOf);
        const auto inputs = inputsOf(names);
        if (info == controlList().end() || !expected.contains(key) || !inputs || isFixed(inputs->key) ||
            (inputs->button != 0 && info->mouse < 0) || (inputs->key != 0 && info->key < 0))
            return std::nullopt;
        if (info->key >= 0) {
            settings.file[kKeysAt + size_t(info->key)] = inputs->key;
            for (const Twin &twin : kTwins)
                if (twin.place == size_t(info->key))
                    settings.file[kKeysAt + twin.twin] = inputs->key;
        }
        if (info->mouse >= 0)
            settings.file[kMouseAt + size_t(info->mouse)] = inputs->button;
        changed.push_back(&*info);
    }
    // One key or button to a control, but for those that shared one before.
    for (const ControlInfo *info : changed) {
        const Inputs own = inputsOf(settings, *info);
        for (const ControlInfo &other : controlList()) {
            if (&other == info || !isInFile(other))
                continue;
            const Inputs its = inputsOf(settings, other);
            if ((own.key != 0 && own.key == its.key) || (own.button != 0 && own.button == its.button))
                return std::nullopt;
        }
    }
    return settings;
}

bool SettingsBindingAdapter::canApplyBindings(const input::BindingSnapshot &expected,
                                              const input::BindingSnapshot &changes) const {
    return prepare(expected, changes).has_value();
}

bool SettingsBindingAdapter::applyBindings(const input::BindingSnapshot &expected,
                                           const input::BindingSnapshot &changes) {
    std::optional<GameSettings> settings = prepare(expected, changes);
    if (!settings)
        return false;
    if (changes.empty())
        return true;
    const GameSettings before = std::exchange(_files.settings, *std::move(settings));
    if (_files.writeSettings()) {
        _files.settings = before;
        return false;
    }
    for (const auto &[key, names] : changes)
        _preferred[key] = names;
    return true;
}

} // namespace reluva::jedi
