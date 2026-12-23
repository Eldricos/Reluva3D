// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace reluva::input {

/**
 * Launcher keys moved onto a game's own, for a game that reads its keys
 * itself (a program in the emulator): a launcher key sends the game's key
 * for its action, and the game's key for an action the launcher moved
 * sends nothing. Keys are the game's own codes (scan codes, say); the
 * caller turns physical keys into them and back.
 */
class NativeKeyTranslation {
public:
    /** The launcher's keys for the actions it overrides, by action id. */
    void configure(std::map<std::string, std::vector<std::string>> overrides);
    /** The game's keys for each action, by action id; the first is the one sent. */
    void setNative(std::map<std::string, std::vector<int>> keys) { _native = std::move(keys); }
    bool active() const { return !_overrides.empty(); }
    /**
     * The game's keys a press of `key` (Reluva's) sends; nullopt to send it
     * as it is. `native` is the key's own code in the game, -1 if the game
     * has none for it. Its release sends the same, whatever changed since.
     */
    std::optional<std::vector<int>> press(uint32_t key, int native);
    std::optional<std::vector<int>> release(uint32_t key);
    /** Whether a press of `key` was translated and it's still down. */
    bool holds(uint32_t key) const { return _held.count(key) != 0; }
    /** Every key let go (the caller releases what they sent). */
    void releaseAll() { _held.clear(); }

private:
    bool nativeHas(const std::string &id, int native) const;

    std::map<std::string, std::vector<std::string>> _overrides;
    std::map<std::string, std::vector<int>> _native;
    std::map<uint32_t, std::vector<int>> _held;
};

} // namespace reluva::input
