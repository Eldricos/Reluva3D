// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/input_actions.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace reluva::sith {

/**
 * One of a Sith game's controls, as its player file binds them
 * (docs/engines/sith/games/jk/formats/plr.md): a function, and for one
 * that drives an axis, the direction (flags 0x2 one way, 0x6 the other).
 */
struct KeyFunction {
    int function;
    bool reversed;
    const char *id;
    const char *label;
    std::vector<int> defaults; ///< DirectInput scan codes, the game's own
};
/** Every function of a game's Controls page that keys can drive ("jk" or "mots"; none for others). */
const std::vector<KeyFunction> &keyFunctions(const std::string &gameId);

/** A game's keyboard controls as launcher actions ("keyboard" context). */
std::vector<input::Action> keyboardActions(const std::string &gameId);

/** The launcher's name for a key by its DirectInput scan code; empty if it has none. */
std::string scanToken(int scan);
/** The DirectInput scan code a launcher key names, or -1. */
int tokenScan(const std::string &token);
/** The DirectInput scan code the game reads for one of Reluva's keys, or -1. */
int keyScan(uint32_t key);
/** Reluva's key for a DirectInput scan code, or 0. */
uint32_t scanKey(int scan);

/**
 * The player whose file the game uses: the one the registry names, as the
 * game left it (registry.txt in the save folder), else the only one there
 * is. Drive C as the emulator has it: the save folder holds what the game
 * writes, read before the install's; `forWriting`, the save folder's place
 * for it. Empty if neither tells.
 */
std::filesystem::path playerFile(const std::filesystem::path &saveFolder, const std::filesystem::path &install = {},
                                 bool forWriting = false);

/** A player file's keys, by action id, in its order: scan codes. */
std::map<std::string, std::vector<int>> readPlayerKeys(const std::string &text, const std::string &gameId);

/** Keeps the keyboard controls in step with the player's file. */
class PlayerBindingAdapter : public input::NativeBindingAdapter {
public:
    /**
     * @param saveFolder The target's save folder, where the game writes its players.
     * @param install The game's install, drive C beneath them.
     */
    PlayerBindingAdapter(const std::filesystem::path &saveFolder, const std::filesystem::path &install,
                         const std::string &gameId);
    /** An action's keys come back in this order when they are the same keys. */
    void preferOrder(const input::BindingSnapshot &order) { _order = order; }
    input::BindingSnapshot readBindings() const override;
    bool storageUnchanged() const override;
    bool canApplyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) const override;
    bool applyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) override;

private:
    bool prepare(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes,
                 std::string &text) const;

    const std::vector<KeyFunction> &_functions;
    std::filesystem::path _file;      // as read
    std::filesystem::path _writeFile; // in the save folder
    std::string _text;                // as last read or written
    input::BindingSnapshot _order;
};

} // namespace reluva::sith
