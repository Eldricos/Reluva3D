// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/formats/settings.h"
#include "engines/jedi/menus/menu.h"

#include <array>
#include <cstddef>

namespace reluva::jedi {

/** What the player does about a mission from its menu. */
enum class MissionWish { kPlay, kAbort, kFinish, kQuit };

/** The menu that Escape opens in a mission. */
class MissionMenu : public Menu {
public:
    /** With the mission's goals reached, the player can go on to the next instead of giving up. */
    MissionMenu(MenuScreen &screen, bool goalsReached);

    /**
     * Shows it and what can be opened from it, until the player has decided.
     * `changed` is set if they've changed the settings.
     */
    MissionWish ask(GameSettings &settings, bool &changed);

protected:
    void act(int button) override { end(button); }
};

/** The game's settings. */
class ConfigurationMenu : public Menu {
public:
    ConfigurationMenu(MenuScreen &screen, GameSettings &settings);

    /** Shows it until the player is done. Whether they've changed anything. */
    bool change();

protected:
    void draw(Canvas &canvas) const override;
    void act(int button) override { end(button); }
    bool pressKey(uint32_t key, uint16_t mods) override;
    void pressMouse(int x, int y) override;
    void dragMouse(int x) override;
    void releaseMouse() override;

private:
    static constexpr size_t kRows = 12;

    void apply();

    GameSettings &_settings;
    std::array<int, kRows> _values{}; // which of its pictures each row shows
    size_t _row = 0;
    bool _isSliding = false; // the mouse is down on _row
    bool _changed = false;
};

/** Moves the player's joystick to its corners, as the original needs. */
class JoystickMenu : public Menu {
public:
    explicit JoystickMenu(MenuScreen &screen);

    /** Whether it was done to the end. */
    bool calibrate() { return run() != 0; }

protected:
    void draw(Canvas &canvas) const override;
    void act(int /*button*/) override { end(0); }
    bool pressKey(uint32_t key, uint16_t mods) override;
    void pressJoystick() override;

private:
    size_t _step = 0;
};

} // namespace reluva::jedi
