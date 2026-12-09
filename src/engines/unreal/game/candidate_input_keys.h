// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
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

} // namespace reluva::unreal
