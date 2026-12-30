// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// input.map and user.map: which keys and buttons drive each of the
// program's input channels. See docs/engines/stlegacy/formats/key-map.md.

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::stlegacy {

/** One line of a block: `+` or `-`, a device and one of its inputs. */
struct KeyInput {
    /** `+`: held for the channel (an axis: its sign); `-`: not held. */
    bool held = true;
    std::string device;
    /** Its name, or its number when written in digits. */
    std::string input;
    int line = 0;
};

/** A block: a channel's name, then its lines up to a `}`. */
struct KeyBinding {
    std::string channel;
    std::vector<KeyInput> inputs;
    int line = 0;
};

/** A whole file. */
struct KeyMap {
    std::vector<KeyBinding> bindings;
    /** The lines, by number from 1, of the blocks left out: see parseKeyMap(). */
    std::vector<int> unread;
};

/**
 * Reads a file as the program does (0x4cba30). `#` starts a comment; a
 * line of nothing else, or of white space, is passed over. A block's
 * first line is its channel's name, the first word, and what follows it
 * is not read (`chat mappable {` is the channel `chat`). Its lines are
 * `+ device input` or `- device input`, at most 8 (0x4ca9b0), up to one
 * whose first character is `}`. A block with a line that is none of
 * these, or with more, is left out, and reading goes on after its `}`.
 */
KeyMap parseKeyMap(std::string_view data);

/**
 * The keyboard's input of a name in input.map (`W`, `GreyUpArrow`,
 * `Control`), as the program's keyboard device names its keys
 * (0x73ec44, by their DirectInput number); Reluva's key code, or 0 for
 * one Reluva has no key for. `Shift`, `Control` and `Alt` are either
 * side's, and give the left key's code.
 */
uint32_t keyMapKey(std::string_view name);

} // namespace reluva::stlegacy
