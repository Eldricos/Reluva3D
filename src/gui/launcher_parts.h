// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the launcher's own files (launcher*.cpp) share: Launcher is one
// class drawn from several files, one per part of its window.

#include "common/config.h"
#include "gui/library_view.h"
#include "engines/engine.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace reluva::launcher_parts {

// The library view's names are the launcher's too.
using namespace library;

/** The settings every engine has (common/settings.h), as the launcher shows them; each one's first choice is Reluva's default. */
const std::vector<GameOption> &sharedSettings();

/**
 * The MIDI rows of a game that has MIDI music: what it plays on, the
 * engine's own choice (`fallback`, a midi_choice value) first, and the
 * instruments file. Windows' gm.dls is offered where `windowsDls`; a
 * port, with a row choosing which, where there are `ports` (the host's
 * MIDI outputs).
 */
std::vector<GameOption> midiSettings(const std::string &fallback, bool windowsDls,
                                     const std::vector<std::string> &ports = {});
/** One line of a setting's dropdown (settingEntries). */
struct SettingEntry {
    std::string value; ///< the value it sets; for `inherit`, the level above's
    std::string text;  ///< what it shows
    bool inherit;      ///< picking it unsets the setting here, to follow the level above
};
/**
 * A setting's dropdown: each of `o`'s choices once, in its order, the one
 * that is the level above's value (`inherited`) shown as `inheritedText`
 * and following it rather than setting it here. An inherited value that
 * isn't a choice (one an older Reluva wrote) comes first, on its own.
 * `o` has choices (a checkbox's are made for it).
 */
std::vector<SettingEntry> settingEntries(const GameOption &o, const std::string &inherited,
                                         const std::string &inheritedText);
/**
 * A slider's value from what's stored: its default unless that's a whole
 * number, else the nearest of its steps between its ends.
 */
int sliderValue(const GameOption::Slider &slider, const std::string &stored);
/** A slider's value as it's shown: the number and its unit. */
std::string sliderText(const GameOption::Slider &slider, int value);
/**
 * Whether a row is drawn off by its requirement.
 * @param value the other setting as the row's level has it; null where no level sets it.
 */
bool requirementOff(const GameOption::Requirement &requirement, const std::string *value);
/**
 * Whether `name` can be a new profile's, controller or display, beside
 * `existing`: letters, digits, spaces, hyphens and underscores, neither
 * "default" nor "none", and not one of them.
 */
bool profileNameFree(const std::string &name, const std::vector<std::string> &existing);
/** The display profile editor's rows: settings::lookKeys()' shared rows, in their order, each percentage a slider. */
std::vector<GameOption> displayProfileRows();
/** The Graphics page's rows for what the games at a level take (GraphicsOptions); none for none. */
std::vector<GameOption> graphicsSettings(const GraphicsCapabilities &capabilities);
/** Which controller settings a level of the settings offers. */
struct ControllerScope {
    int players = 1;      ///< 1 or 2
    bool driving = false; ///< pedals, shifter and transmission
};
/**
 * Player 2 where one of the games a level covers (`games`) has two local
 * players; driving controls where one uses them and the level allows them
 * (`drivingLevel`: not Every Game). Either stays where `saved`, the level's
 * own values, already holds one of its settings, so it can be cleared.
 */
ControllerScope controllerScope(const std::vector<GameplayCapabilities> &games, bool drivingLevel,
                                const std::map<std::string, std::string> &saved);
/** A player's controller labels: plain for a game of one player, numbered for two. */
struct ControllerLabels {
    std::string profile;
    std::string controller;
    std::string pedals;
    std::string shifter;
    std::string transmission;
};
ControllerLabels controllerLabels(int player, int players);
/** A heading over a group of fields, in the details panel's style. */
void heading(const char *label);
/** The day a game was added, or "" for one added before the date was recorded (it sorts last). */
std::string addedDate(long long value);
/** When a game was last played, to the minute, or "Never". */
std::string playedDate(long long value);
/** Time spent playing: seconds under a minute, else hours and minutes. */
std::string playDuration(long long seconds);
/** The facts Reluva holds on a game (game_metadata.h), by key. */
std::map<std::string, std::string> gameDetails(const std::string &engine, const std::string &id);
/**
 * The selected game's details panel.
 * @param missing what the game plays without (MetaEngine::missingContent),
 *        shown under Installation; empty for nothing.
 */
void drawGameDetails(const Config &config, const std::string &target, bool available, const GameAddons &addons,
                     const GameTitleInfo &release, const std::string &missing);
/** A language's name in English for its code ("de"), or the code when unknown. */
std::string languageName(const std::string &code);
/** A size in bytes, in the largest binary unit that keeps it at 1 or more. */
std::string sizeLabel(uint64_t bytes);
/** A folder in `root` for a game imported into it: `gameId`, or `gameId`-2, -3... when that's taken. */
std::filesystem::path freeGameFolder(const std::filesystem::path &root, const std::string &gameId);

} // namespace reluva::launcher_parts
