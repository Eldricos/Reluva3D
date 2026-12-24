// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/input_actions.h"
#include "engines/stgenerations/game/keymap.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace reluva::stgenerations {

/** One of the Controls screen's actions as a launcher action. */
struct ControlAction {
    const char *context; ///< "away" or "starship", as the screen's two pages
    const char *id;
    const char *label;
    uint8_t code; ///< the key map's action
};

/** The Controls screen's actions, away then starship, each page in its order. */
const std::vector<ControlAction> &controlTable();

/** The screen's actions as launcher actions, with the game's default keys the launcher can name. */
std::vector<input::Action> controlActions();

/**
 * The launcher's names for a virtual key: none for the keys only the game
 * names (the keypad's, say), both left and right for its one Shift, Ctrl
 * and Alt.
 */
std::vector<std::string> virtualKeyTokens(int vk);

/** The virtual key a launcher token names, or -1. */
int tokenVirtualKey(const std::string &token);

/**
 * The map play goes by: `native` with each action the launcher overrides
 * (`settings`' binding.<context>.<id>) given the override's keys and
 * buttons in place of its own. Tokens a map can't hold (a controller's)
 * are left to Platform's control actions.
 */
KeyMap playKeyMap(const KeyMap &native, const std::string &context, const std::map<std::string, std::string> &settings);

/**
 * The key maps as the game's own settings file in `folder` keeps them
 * (Generations::kSettingsFile, away_keys and starship_keys), kept in step
 * with the launcher. Each action lists its keys the launcher can name; the
 * rest (keypad keys) stay as they are. As the Controls screen allows, Mouse
 * Look takes only the left and right buttons. Writes replace the file
 * whole, other settings kept, and only while it is as last read.
 */
class KeyMapBindingAdapter : public input::NativeBindingAdapter {
public:
    explicit KeyMapBindingAdapter(const std::filesystem::path &folder);
    /** An action's keys come back in this order when they are the same keys. */
    void preferOrder(const input::BindingSnapshot &order) { _order = order; }
    input::BindingSnapshot readBindings() const override;
    bool storageUnchanged() const override;
    bool canApplyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) const override;
    bool applyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) override;

private:
    struct Maps {
        KeyMap away;
        KeyMap starship;
    };
    bool read(std::map<std::string, std::string> &settings, Maps &maps) const;
    bool prepare(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes,
                 std::map<std::string, std::string> &settings) const;

    std::filesystem::path _file;
    bool _exists = false;
    std::string _bytes; // as last read or written
    input::BindingSnapshot _order;
};

} // namespace reluva::stgenerations
