// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/input_actions.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace reluva::nfs::nfs2se {

/** One of the 10 keys NFS II SE's Controls menu (*setup*) sets for one player, in that menu's order. */
struct KeyControl {
    const char *id;
    const char *label;
    uint8_t scan; ///< the game's default (GameData/Prefs/pc/KEYBOARD.TXT), a DirectInput scan code
    int record;   ///< its place among config.dat's key records
};
const std::vector<KeyControl> &keyControls();

/** The 10 as launcher actions ("keyboard" context), the game's keys their defaults. */
std::vector<input::Action> keyboardActions();

/**
 * GameHost's name for the key the game knows by this scan code (GameHost::
 * queueKey), empty if it has none: the arrows and the keys above them by
 * their own names, as the game's defaults name them, not their keypad
 * twins' that NFS III's table gives.
 */
std::string scanKeyName(uint8_t scan);

/** config.dat as the game writes it as it exits (docs/engines/nfs/games/nfs2se/systems/host.md). */
constexpr size_t kConfigSize = 684;
/** Where the one player's key records start: 4 bytes each. */
constexpr size_t kKeysAt = 108;

/**
 * The config.dat the game reads (FeData/pc/config): the copy in `overlay`,
 * what it writes, kept apart from the install, if there is one, else the
 * install's; empty if neither is there. Names are matched ignoring case.
 */
std::filesystem::path configFile(const std::filesystem::path &install, const std::filesystem::path &overlay);

/**
 * The game's keys, by action id, from config.dat's bytes: a scan code, or
 * -1 where the record isn't a keyboard key's. Bytes that
 * aren't a whole config.dat (the install's holds only "nfs2" until the
 * game first exits) give the game's defaults, which it plays with then.
 */
std::map<std::string, int> readKeys(const std::string &bytes);

} // namespace reluva::nfs::nfs2se
