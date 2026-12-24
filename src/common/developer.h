// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Set for every engine by the top CMakeLists.txt (reluva_shared), from the
// RELUVA_DEVELOPER_KEYS option.
#ifndef RELUVA_DEVELOPER_KEYS
#error "RELUVA_DEVELOPER_KEYS isn't set: link reluva_shared"
#endif

#include <atomic>

namespace reluva {

/**
 * Whether the games' debug keys and the launcher's "Developer:" settings
 * are built in: on for working on the engines, off in release builds for
 * players (cmake -DRELUVA_DEVELOPER_KEYS=OFF).
 *
 * A constant rather than #if, so the code behind it is compiled, and
 * checked, either way.
 */
inline constexpr bool kDeveloperKeys = RELUVA_DEVELOPER_KEYS != 0;

namespace detail {
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): one switch for the whole program, read by every engine
inline std::atomic<bool> g_developerMode{true};
} // namespace detail

/**
 * Whether the debug keys and "Developer:" settings are on now: built in
 * (kDeveloperKeys), and not switched off. reluva switches them off unless
 * the launcher's *Developer mode* is on; the data viewer and the tests
 * leave them on.
 */
inline bool developerMode() {
    return kDeveloperKeys && detail::g_developerMode.load(std::memory_order_relaxed);
}
/** The launcher's *Developer mode*; nothing without kDeveloperKeys. */
inline void setDeveloperMode(bool on) {
    detail::g_developerMode.store(on, std::memory_order_relaxed);
}

} // namespace reluva
