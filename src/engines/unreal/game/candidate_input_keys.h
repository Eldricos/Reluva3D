// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <string_view>

namespace reluva::unreal {

/** Candidate physical keys that do not overlap reserved script/view controls. */
inline bool nativeMovementKey(uint32_t key) {
    return key >= 'a' && key <= 'z' && key != 'v' && key != 'f' && key != 'e' && key != 'c' && key != 'q';
}

/** Convert a normalized INI name to a candidate physical key, or zero. */
inline uint32_t candidateKeyCode(std::string_view name) {
    return name.size() == 1 && nativeMovementKey(static_cast<unsigned char>(name.front())) ? name.front() : 0;
}

/** Resolve a candidate physical key to its normalized INI lookup name. */
inline std::string candidateKeyName(uint32_t key) {
    return nativeMovementKey(key) ? std::string(1, char(key)) : std::string{};
}

/** Encode a candidate key using the canonical shared binding spelling. */
inline std::string candidateKeyToken(uint32_t key) {
    return nativeMovementKey(key) ? "key:" + std::string(1, char(key - 'a' + 'A')) : std::string{};
}

/** Decode only proven, unmodified key alternatives; shared syntax alone is not proof. */
inline uint32_t candidateTokenKey(std::string_view token) {
    if (token.size() != 5 || !token.starts_with("key:") || token[4] < 'A' || token[4] > 'Z')
        return 0;
    const uint32_t key = token[4] - 'A' + 'a';
    return nativeMovementKey(key) ? key : 0;
}

/** Read-only translation of corroborated console names, separate from writable keys. */
class ObservedSpecialKeyCodec {
public:
    /** Replace the complete observation; rejection preserves the current mapping. */
    bool configure(const std::map<int, std::string> &observed) {
        if (observed.size() != 6)
            return false;
        std::set<std::string> used;
        for (const int code : {17, 32, 37, 38, 39, 40}) {
            const auto it = observed.find(code);
            if (it == observed.end() || it->second.size() < 2 || it->second == "none" ||
                it->second.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") != std::string::npos ||
                !used.insert(it->second).second)
                return false;
        }
        _observed = observed;
        return true;
    }

    /** Translate a physical key without guessing the native INI spelling. */
    std::string name(uint32_t physical) const {
        for (const auto &entry : kKeys)
            if (entry.physical == physical) {
                const auto it = _observed.find(entry.code);
                return it == _observed.end() ? std::string{} : it->second;
            }
        return {};
    }

    /** Translate an observed name to its exact shared binding token. */
    std::string token(std::string_view native) const {
        for (const auto &entry : kKeys)
            if (!native.empty() && name(entry.physical) == native)
                return entry.token;
        return {};
    }

    /** Reject chords and ambiguous Ctrl alternatives. */
    uint32_t physical(std::string_view binding) const {
        for (const auto &entry : kKeys)
            if (binding == entry.token && !name(entry.physical).empty())
                return entry.physical;
        return 0;
    }

private:
    struct Entry {
        uint32_t physical;
        int code;
        const char *token;
    };
    static constexpr Entry kKeys[] = {{key::kSpace, 32, "key:Space"},
                                      {key::kLeft, 37, "key:LeftArrow"},
                                      {key::kUp, 38, "key:UpArrow"},
                                      {key::kRight, 39, "key:RightArrow"},
                                      {key::kDown, 40, "key:DownArrow"}};
    std::map<int, std::string> _observed;
};

} // namespace reluva::unreal
