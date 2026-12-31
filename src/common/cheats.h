// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Set for every engine by the top CMakeLists.txt (reluva_shared), from the
// RELUVA_CHEATS option.
#ifndef RELUVA_CHEATS
#error "RELUVA_CHEATS isn't set: link reluva_shared"
#endif

#include <atomic>
#include <string_view>

namespace reluva {

/**
 * Whether the games' cheats for players (typed codes and the like) are
 * built in: on by default, off for a build whose games are to have none
 * (cmake -DRELUVA_CHEATS=OFF). Apart from the developer keys
 * (developer.h), which are for working on the games, not for playing them.
 *
 * A constant rather than #if, so the code behind it is compiled, and
 * checked, either way.
 */
inline constexpr bool kCheatsBuilt = RELUVA_CHEATS != 0;

/** The launcher's *Allow Cheats*, in reluva.ini's global section: "0" for off, anything else on. */
inline constexpr const char *kAllowCheatsSetting = "allow_cheats";

namespace detail {
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): one switch for the whole program, read by every engine
inline std::atomic<bool> g_cheatsAllowed{true};
} // namespace detail

/**
 * Whether a game may take its cheats now: built in (kCheatsBuilt), and
 * not switched off by the launcher's *Allow Cheats*. On until reluva reads
 * the setting; the data viewer and the tests leave it on. A game can
 * still refuse its own (the platformer's game.ini `cheats=0`).
 */
inline bool cheatsAllowed() {
    return kCheatsBuilt && detail::g_cheatsAllowed.load(std::memory_order_relaxed);
}
/** The launcher's *Allow Cheats*; nothing without kCheatsBuilt. */
inline void setCheatsAllowed(bool on) {
    detail::g_cheatsAllowed.store(on, std::memory_order_relaxed);
}
/** Whether a value of kAllowCheatsSetting allows them: unset (empty) is on, as it's the default. */
inline bool allowsCheats(std::string_view value) {
    return value != "0";
}

} // namespace reluva
