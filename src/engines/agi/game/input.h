// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/agi/formats/save.h"

#include <cstdint>
#include <deque>
#include <optional>
#include <utility>
#include <vector>

namespace reluva::agi {

/** The keys that mean something to the interpreter itself, as a PC's BIOS gives them. */
namespace pckey {
constexpr uint16_t kBackspace = 8;
constexpr uint16_t kEnter = 13;
constexpr uint16_t kEscape = 27;
constexpr uint16_t kCtrlC = 3;
constexpr uint16_t kCtrlX = 24;
} // namespace pckey

/** Something the player did. */
struct InputEvent {
    /** What `value` is. */
    enum class Kind { kKey, kDirection, kController };
    Kind kind = Kind::kKey;
    /**
     * - kKey: a character, or for a key without one its scan code in the high byte.
     * - kDirection: 1 up, and on clockwise to 8; 0 when it's let go.
     * - kController: its number.
     */
    uint16_t value = 0;
};

/** What the player did and the game hasn't yet seen (docs/engines/agi/games/mumg/systems/input.md). */
class InputQueue {
public:
    /** Adds something; it's lost if there's no room, as in the original. */
    ///@{
    void addKey(uint16_t key) { add({InputEvent::Kind::kKey, key}); }
    void addController(uint8_t number) { add({InputEvent::Kind::kController, number}); }
    /** Letting go counts only once a script has asked for keys to be held. */
    void addDirection(uint8_t direction);
    ///@}
    /** Whether a direction is still to be taken. */
    bool hasDirection() const;
    /** From now on the player walks only while a direction is held (`hold.key`). */
    void holdKeys() { _holdKeys = true; }

    /** Takes the first; none if there's nothing. */
    std::optional<InputEvent> take();
    /** Takes them until the first key; none if there's none among them. */
    std::optional<uint16_t> takeKey();
    /** Forgets everything not yet taken. */
    void clear() { _events.clear(); }

private:
    void add(const InputEvent &event);

    std::deque<InputEvent> _events;
    bool _holdKeys = false;
};

/** Which keys work which controllers: `set.key`'s. */
class KeyMap {
public:
    KeyMap() = default;
    /** As a saved game has them. */
    explicit KeyMap(std::vector<SavedKey> keys) : _keys(std::move(keys)) {}

    /** Gives a key to a controller; a key given twice stays the first one's. */
    void add(uint16_t key, uint8_t controller);
    /** The controller a key works, if it's one's. */
    std::optional<uint8_t> find(uint16_t key) const;
    /** All of them, in the order given. */
    const std::vector<SavedKey> &all() const { return _keys; }

private:
    std::vector<SavedKey> _keys;
};

} // namespace reluva::agi
