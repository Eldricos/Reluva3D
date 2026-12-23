// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Phoenix VR's text lists (data/EN/*.txt). See docs/engines/phoenixvr/games/shmummy/formats/text.md.

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::phoenixvr {

/**
 * Reads a text list: one entry per line, empty lines kept, as the game
 * splits them (0x42e860). A CR ends a line and takes the byte after it
 * with it; an LF alone ends one too. A line of only '&'s, or one whose
 * first part starts with `//`, the lists' comment mark (0x407fe6), is
 * left out. No bytes are dropped or changed otherwise, trailing spaces
 * included.
 */
std::vector<std::string> parseTextList(const std::vector<uint8_t> &data);

/**
 * The entry that `add_item(variable, n)` names: numbered from 1. 0, a
 * negative number or one past the end gives an empty string.
 */
const std::string &textEntry(const std::vector<std::string> &list, int n);

/** A level's message (level<n>/data/EN/msgs.txt), as `display_message` uses it. */
struct Message {
    std::string text;
    /** How many more times it may be shown: 0 for always, -1 for no more. */
    int timesLeft = 0;
    /** Whether its line gives the times, which a saved game then keeps (0x410007). */
    bool counted = false;
};

/**
 * Reads a level's messages: the lines of parseTextList, each split at
 * '&' (the list's separator, 0x407fd9), its first part the text and the
 * second, when there is one, how many times it may be shown.
 */
std::vector<Message> parseMessages(const std::vector<uint8_t> &data);

/** What `display_message(n)` does with a level's messages (0x412740). */
struct MessageShown {
    /** What happens to the text on screen. */
    enum class Kind {
        kNothing, ///< n is past the end, or the message is used up: the text on screen stays
        kClear,   ///< n is 0: the text on screen goes
        kShow,    ///< `text` is shown
    };
    Kind kind = Kind::kNothing;
    const std::string *text = nullptr;
};

/** Shows message `n`, numbered from 1, counting down its times left. */
MessageShown showMessage(std::vector<Message> &messages, int n);

} // namespace reluva::phoenixvr
