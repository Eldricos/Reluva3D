// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/input_actions.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace reluva::stacademy {

/** One of the game's commands that Game Controls lists. */
struct Command {
    int number = 0; ///< The game's own number for it, as in its key files.
    const char *id = "";
    const char *label = "";
    std::vector<std::string> keys; ///< Its keys in the game's default.kbf, as the launcher names them.
    bool held = false;             ///< Goes on for as long as its key is held.
    bool repeats = false;          ///< Typed, and typed again while its key is held.
};
/** Those commands, in the launcher's order (docs/engines/stacademy/systems/controls.md). */
const std::vector<Command> &commands();
/** The one with this launcher id, or null. */
const Command *commandNamed(const std::string &id);

/** The commands as launcher actions ("bridge" context), the game's keys their defaults. */
std::vector<input::Action> bridgeActions();

/** The game's code for a typed key by the launcher's name ("key:Shift+W"), or -1 if it can't be given it. */
int typedCode(const std::string &token);

/**
 * A key file of the game's, default.kbf or the player's custom.kbf
 * (docs/engines/stacademy/formats/kbf.md): which command each key gives.
 */
class KeyFile {
public:
    /** How a line's key is read, and the number that starts the line. */
    enum Kind { kTyped = 1, kShiftHeld = 2, kHeld = 3 };

    /** False, leaving it empty, if the bytes aren't a key file. */
    bool parse(const std::vector<uint8_t> &bytes);
    /** As the game writes it. */
    std::vector<uint8_t> write() const;
    /** The command of a key, by its code of that kind, or -1. */
    int command(Kind kind, int code) const;
    /**
     * A command's keys as the launcher names them. The joystick's buttons
     * are left out.
     * @return False if the launcher has no name for one of them.
     */
    bool keysOf(int command, std::vector<std::string> &tokens) const;
    /**
     * Gives a command the one key named, or none; its joystick buttons stay.
     * @return False, changing nothing, if the game's Keyboard page wouldn't
     *         take it, there's more than one, or it's another command's.
     */
    bool setKeys(int command, const std::vector<std::string> &tokens);

private:
    std::map<int, std::vector<int>> _commands; // by kind, then by code
};

/** Keeps the commands' keys in step with the key file the game reads as it starts. */
class KeyFileAdapter : public input::NativeBindingAdapter {
public:
    KeyFileAdapter(const std::filesystem::path &gameDir, const std::filesystem::path &saveDir);
    input::BindingSnapshot readBindings() const override;
    bool storageUnchanged() const override;
    bool canApplyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) const override;
    bool applyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) override;

private:
    bool prepare(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes, KeyFile &keys) const;
    // The player's own file, or an empty path if there's none.
    std::filesystem::path customFile() const;

    std::filesystem::path _saveDir;
    std::vector<uint8_t> _custom; // as last read or written; empty for none
    KeyFile _keys;
    bool _read = false;
};

} // namespace reluva::stacademy
