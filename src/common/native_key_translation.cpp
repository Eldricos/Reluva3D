// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/native_key_translation.h"
#include "common/input_actions.h"

#include <algorithm>

namespace reluva::input {

void NativeKeyTranslation::configure(std::map<std::string, std::vector<std::string>> overrides) {
    _overrides = std::move(overrides);
    _held.clear();
}

bool NativeKeyTranslation::nativeHas(const std::string &id, int native) const {
    const auto found = _native.find(id);
    return native >= 0 && found != _native.end() &&
           std::find(found->second.begin(), found->second.end(), native) != found->second.end();
}

std::optional<std::vector<int>> NativeKeyTranslation::press(uint32_t key, int native) {
    if (_overrides.empty())
        return std::nullopt;
    std::vector<int> send;
    bool launcherKey = false;
    for (const auto &[id, tokens] : _overrides) {
        if (!reservesNativeKey(tokens, key))
            continue;
        launcherKey = true;
        const auto found = _native.find(id);
        if (found != _native.end() && !found->second.empty() &&
            std::find(send.begin(), send.end(), found->second.front()) == send.end())
            send.push_back(found->second.front());
    }
    bool gameKey = false;
    for (const auto &[id, keys] : _native)
        gameKey |= nativeHas(id, native);
    if (!launcherKey && !gameKey)
        return std::nullopt;
    // The key's own meaning goes on where it's none of the game's actions':
    // menus still get their arrows and Enter.
    if (!gameKey && native >= 0)
        send.push_back(native);
    if (!launcherKey) {
        bool moved = false;
        for (const auto &[id, tokens] : _overrides)
            moved |= nativeHas(id, native);
        if (!moved)
            return std::nullopt;
    }
    _held[key] = send;
    return send;
}

std::optional<std::vector<int>> NativeKeyTranslation::release(uint32_t key) {
    const auto found = _held.find(key);
    if (found == _held.end())
        return std::nullopt;
    auto send = std::move(found->second);
    _held.erase(found);
    return send;
}

} // namespace reluva::input
