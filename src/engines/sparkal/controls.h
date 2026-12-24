// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/input_actions.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace reluva::sparkal {

/**
 * One of Streets of SimCity's keyboard commands
 * (docs/engines/sparkal/games/streets/formats/input-cfg.md): its number in
 * the game, and whether its keys are the Controls page's, kept in
 * input.cfg, or fixed in the program.
 */
struct GameCommand {
    int command;
    const char *id;
    const char *label;
    std::vector<int> keys; ///< Windows virtual keys: the game's defaults
    bool onPage;           ///< the Controls page sets its keys
};
/** Every command a key alone gives, in the Controls page's order, then the fixed ones. */
const std::vector<GameCommand> &gameCommands();

/** The commands as launcher actions ("keyboard" context), the game's keys their defaults. */
std::vector<input::Action> keyboardActions();
/** Only those the Controls page sets: what input.cfg can be kept in step with. */
std::vector<input::Action> pageActions();

/** The launcher's names for a virtual key: more than one for keys Windows gives one key (Enter's two). */
std::vector<std::string> virtualKeyTokens(int vk);
/** The virtual key a launcher token names, or -1. */
int tokenVirtualKey(const std::string &token);
/** The virtual key Windows gives one of Reluva's keys, or -1. */
int keyVirtualKey(uint32_t key);
/** Reluva's key for a virtual key, or 0. */
uint32_t virtualKeyKey(int vk);
/** Whether the Controls page refuses the key: Esc, Shift, Ctrl, Alt, Print Screen and Num Lock (0x486520). */
bool reservedKey(int vk);

/** One of input.cfg's records: a command given to one input of one device. */
struct InputRecord {
    uint32_t device = 0;    ///< 0 the keyboard, 1 to 4 a joystick
    uint32_t command = 0;   ///< GameCommand::command
    uint32_t input = 0;     ///< the keyboard's virtual key, or the joystick's button or axis
    uint32_t modifiers = 0; ///< Shift 1, Ctrl 2, Alt 4; a record the game reads has none
    uint32_t pressed = 0;   ///< worked out again as the game reads it (0x486410)
    uint32_t mode = 0;      ///< likewise
    bool operator==(const InputRecord &) const = default;
};

/** input.cfg's records, in its order; nullopt if the bytes aren't one, as the game then takes its defaults. */
std::optional<std::vector<InputRecord>> readInputConfig(const std::vector<uint8_t> &bytes);
/** An input.cfg holding the records, as the game writes it. */
std::vector<uint8_t> writeInputConfig(const std::vector<InputRecord> &records);
/** The game's own records, as its page holds them first: its defaults, the keyboard's and four joysticks'. */
const std::vector<InputRecord> &defaultRecords();
/** Whether the game keeps a record it reads (0x4864a0): a command its page sets, an input it takes. */
bool keptRecord(const InputRecord &record);

/**
 * The game's keys for each command, by action id: the page's from the
 * records (its defaults if none are given), the fixed ones from the
 * program. The first key is the one sent for it.
 */
std::map<std::string, std::vector<int>> commandKeys(const std::optional<std::vector<InputRecord>> &records);

/**
 * The input.cfg the game reads: the one in `saveFolder` (where its
 * writes go) if there is one, else the install's; names matched ignoring
 * case. Empty if neither has one. `forWriting`, the save folder's.
 */
std::filesystem::path inputConfigFile(const std::filesystem::path &saveFolder, const std::filesystem::path &install,
                                      bool forWriting);
/** The records of the input.cfg the game reads, or nullopt for its defaults. */
std::optional<std::vector<InputRecord>> readGameRecords(const std::filesystem::path &saveFolder,
                                                        const std::filesystem::path &install);

/** Keeps the Controls page's keyboard keys in step with input.cfg. */
class InputConfigBindingAdapter : public input::NativeBindingAdapter {
public:
    InputConfigBindingAdapter(const std::filesystem::path &saveFolder, const std::filesystem::path &install);
    /** An action's keys come back in this order when they are the same keys. */
    void preferOrder(const input::BindingSnapshot &order) { _order = order; }
    input::BindingSnapshot readBindings() const override;
    bool storageUnchanged() const override;
    bool canApplyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) const override;
    bool applyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) override;

private:
    bool prepare(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes,
                 std::vector<InputRecord> &records) const;

    std::filesystem::path _saveFolder;
    std::filesystem::path _install;
    std::filesystem::path _file;      // as read; empty while the game has none
    std::filesystem::path _writeFile; // in the save folder
    bool _exists = false;
    std::vector<uint8_t> _bytes; // as last read or written
    input::BindingSnapshot _order;
};

} // namespace reluva::sparkal
