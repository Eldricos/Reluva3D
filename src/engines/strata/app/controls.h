// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/input_actions.h"

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace reluva::strata {

/** The contexts of the controls: walking about, and the menus. */
constexpr const char *kPlayContext = "play";
constexpr const char *kMenuContext = "menu";

/**
 * Every control of a Strata game, in its two contexts, with Strata's
 * defaults: the launcher's Game Controls changes them. The level editor's
 * keys are its own and fixed (docs/engines/strata/systems/editor.md).
 */
std::vector<input::Action> controls();

/** The player's choices made in the game's own Options menu, kept in its save folder. */
struct Options {
    int detail = 1;      // the view drawn at a quarter (0), half (1) or all (2) of the screen's size, each way
    int fov = 90;        // degrees across
    int sensitivity = 5; // the mouse's, 1 to 10
    bool invertMouse = false;
    bool alwaysRun = true;
    bool autoaim = true;
    bool mouseLook = true;
    bool crosshair = true;
    bool showFps = false;
    int effectsVolume = 80; // 0 to 100
    int musicVolume = 60;
    int brightness = 0;             // 0 to kMaxBrightness (canvas.h): the view's darker colours raised
    int viewBob = 100;              // percent of the eye's bob and the weapon's sway shown, 0 to 100, in steps of 25
    bool lessFlashing = false;      // strobing and flickering lights drawn steady, the view's flashes softened
    int textSize = 100;             // percent: the menus', messages' and prompts' text, 100 to 150, in steps of 25
    bool captions = false;          // each sound heard shown in words, with where it's from
    bool classicRules = false;      // a new game alone kept score, with lives (GameRules::classic)
    std::string netName = "Player"; // what the others see this player called in a network game
    std::string meetingServer;      // "host" or "host:port" to list and find network games at; empty for none
    /**
     * The launcher's own values of the options it shares (detail, always_run, autoaim, mouse_look, brightness), as
     * loaded.
     */
    std::map<std::string, std::string> fromLauncher;

    /**
     * The launcher's settings for this game first, then the file's over
     * them; but of the options the launcher shares, the file's only while
     * the launcher's are what they were when it was saved.
     */
    void load(const std::map<std::string, std::string> &settings, const std::filesystem::path &file);
    void save(const std::filesystem::path &file) const;
};

} // namespace reluva::strata
