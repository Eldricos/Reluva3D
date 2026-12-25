// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/ui/shortcuts.h"

namespace reluva::cluemd {

namespace {

struct Shortcut {
    Command command;
    const char *id;
    const char *label;
    const char *binding; // to start with, or none
};

// The two that a controller has a button for from the start are those a player
// needs all the time. No key is given one: the original's keys do nothing.
constexpr Shortcut kShortcuts[] = {
    {Command::kShowNotes, "show_notes", "Show Notes", "pad:GamepadFaceUp"},
    {Command::kShowCards, "show_cards", "Show Cards", "pad:GamepadFaceLeft"},
    {Command::kAccuse, "accuse", "Accuse", nullptr},
    {Command::kSaveGame, "save_game", "Save Game", nullptr},
    {Command::kLoadGame, "load_game", "Load Game", nullptr},
};

} // namespace

std::vector<input::Action> shortcutActions() {
    std::vector<input::Action> actions;
    for (const Shortcut &s : kShortcuts) {
        input::Action action;
        action.id = s.id;
        action.label = s.label;
        action.context = "interface"; // the pointer's
        if (s.binding)
            action.defaultBindings = {s.binding};
        actions.push_back(std::move(action));
    }
    return actions;
}

Command shortcut(std::string_view id) {
    for (const Shortcut &s : kShortcuts)
        if (id == s.id)
            return s.command;
    return Command::kNone;
}

} // namespace reluva::cluemd
