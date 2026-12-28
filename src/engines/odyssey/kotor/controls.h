// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The game's controls: the actions keymap.2da lists, the keys it gives
// them, and the keys swkotor.ini's [Keymapping] puts in their place. See
// docs/engines/odyssey/games/kotor/systems/controls.md.

#include "common/input_actions.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::odyssey {
class TwoDA;
}

namespace reluva::odyssey::kotor {

class GameIni;

/** A key code as keymap.2da and [Keymapping] give it. */
using KeyCode = int;

/** The code of bindablekeys.2da's first row, KEYBOARD_RETURN: each row's is its index and this. */
constexpr KeyCode kFirstKeyCode = 6;

/** One of the actions the controls menu lets the player change. */
struct ControlAction {
    const char *row;     ///< keymap.2da's row, "action204"
    const char *id;      ///< Reluva's, for the launcher's binding.<context>.<id>
    const char *label;   ///< dialog.tlk's text for the row's actionstrref
    const char *context; ///< "play", "minigame" or "menus": where it works
    int page;            ///< The menu's page: 0 movement, 1 the game, 2 the mini-games
    int sortPos;         ///< Its place on the page, as the table's sortpos
    KeyCode key;         ///< The table's default
};

/** The actions keymap.2da marks remappable and not disabled, in its order. */
const std::vector<ControlAction> &controlTable();

/**
 * [Keymapping]'s name for a row: "Action" and the row's number, then its
 * letter in upper case for a row of a pair (0x5ebd20, 0x5ebfc1).
 */
std::string keymappingKey(std::string_view row);

/**
 * The table's actions checked against keymap.2da: the rows it marks
 * remappable and not disabled, each with its default key, page and place.
 * @return what differs, empty if nothing does.
 */
std::string checkControlTable(const TwoDA &keymap);

/** The launcher's token for a key code, "key:Q"; empty for a key the launcher doesn't name. */
std::string keyToken(KeyCode code);

/** The key code a launcher token names, or -1. */
KeyCode tokenKey(std::string_view token);

/** The key code of a key event's key (common/events.h's), or -1 for a key the game hasn't. */
KeyCode eventKey(uint32_t key);

/** The actions as the launcher lists them, the defaults those it can name. */
std::vector<input::Action> controlActions();

/**
 * Each action's key: [Keymapping]'s, read as a number as the program does,
 * else the table's. One the launcher can't name stays the game's.
 */
std::vector<KeyCode> controlKeys(const GameIni &ini);

/**
 * `text` with [Keymapping]'s line for each action whose key in `keys`
 * (by controlTable()'s order) differs from what `text` gives it, every
 * other byte kept.
 */
std::string withControlKeys(std::string_view text, const std::vector<KeyCode> &keys);

/**
 * `text` with `key` in `section` set to `value`: the first line of that
 * key in the first section of that name replaced, else the line added at
 * the section's end, else the section added at the file's end. Every
 * other byte is kept, and new lines end as the file's first does.
 */
std::string withIniValue(std::string_view text, std::string_view section, std::string_view key, std::string_view value);

/**
 * The controls as swkotor.ini in `folder` keeps them, for the launcher to
 * keep in step with its own. An action has one key, as the game's menu
 * gives it. A write sets only the actions changed, the rest of the file
 * kept, and only while the file is as last read.
 */
class ControlsBindingAdapter : public input::NativeBindingAdapter {
public:
    explicit ControlsBindingAdapter(const std::filesystem::path &folder);
    input::BindingSnapshot readBindings() const override;
    bool storageUnchanged() const override;
    bool canApplyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) const override;
    bool applyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) override;

private:
    bool prepare(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes, std::string &out) const;

    std::filesystem::path _file;
    bool _exists = false;
    std::string _bytes; // as last read or written
};

} // namespace reluva::odyssey::kotor
