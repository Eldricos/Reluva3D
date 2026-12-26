// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/menus/menu_screen.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::jedi {

/** A button: two of its menu's pictures, and the keys HOTKEYS.MSG lists by its number. */
struct MenuButton {
    int number = 0;
    size_t up = 0;
    size_t down = 0;
    bool scrolls = false; // acts again and again while the mouse holds it
    bool shown = true;
    bool isDown = false;
    uint64_t downUntil = 0; // after a key, so that it can be seen; a time of MenuScreen::now()
};

/**
 * One of the menus or their dialogs. It's shown over the one it was opened
 * from, which waits until it ends
 * (docs/engines/jedi/games/darkforces/systems/menus.md).
 */
class Menu {
public:
    virtual ~Menu() = default;
    Menu(const Menu &) = delete;
    Menu &operator=(const Menu &) = delete;

    /** Shows it until it ends; what it ended with, or 0 if the player left the game. */
    int run();

protected:
    /** How often the original's menus look at what the player does: six of its display's refreshes. */
    static constexpr uint64_t kFrameMillis = 86;

    /** `under` is what it's shown over: nullptr for MenuScreen::backdrop(). The pictures have to outlive it. */
    ///@{
    Menu(MenuScreen &screen, const std::vector<Delta> &pictures, const Menu *under);
    Menu(MenuScreen &screen, MenuPictures pictures, const Menu *under)
        : Menu(screen, screen.pictures(pictures), under) {}
    ///@}

    /** Draws it, without what it's over; without more, its first picture and the buttons. */
    virtual void draw(Canvas &canvas) const;
    /** A button was pressed. */
    virtual void act(int button) = 0;
    /** A key that's no button's, with keymod's bits, again while it's held; false to leave it to the buttons. */
    virtual bool pressKey(uint32_t /*key*/, uint16_t /*mods*/) { return false; }
    /** Text was typed, one letter to a call. */
    virtual void type(char /*letter*/) {}
    /** The mouse, but for what it does on the buttons. */
    ///@{
    virtual void pressMouse(int /*x*/, int /*y*/) {}
    virtual void dragMouse(int /*x*/) {}
    virtual void releaseMouse() {}
    ///@}
    /** A joystick's button. */
    virtual void pressJoystick() {}
    /** Whether a button is drawn as pressed. */
    virtual bool looksDown(const MenuButton &button) const;

    void end(int result) { _result = result; }
    void drawButtons(Canvas &canvas) const;
    MenuButton &button(int number);
    /** Presses a button as its keys do. */
    void pressBriefly(MenuButton &button);
    const std::vector<Delta> &pictures() const { return _pictures; }

    MenuScreen &_screen;
    std::vector<MenuButton> _buttons;

private:
    void handle(const Event &event);
    void handleKey(const Event &event);
    void press(MenuButton &button);
    void scroll();
    void compose(Canvas &canvas) const;
    void show();

    const std::vector<Delta> &_pictures;
    const Menu *_under;
    Canvas _canvas;
    std::optional<int> _result;
    MenuButton *_held = nullptr; // by the mouse
    bool _isDragging = false;    // the mouse is down elsewhere
    uint64_t _nextScroll = 0;    // when _held acts again
    uint64_t _nextRepeat = 0;    // when a key held may count again
};

/** Whether a point is in what a picture says it covers. */
bool isInside(const Delta &picture, int x, int y);

/** A question to say yes or no to. */
class Question : public Menu {
public:
    /** What it asks. */
    enum class About { kRemoveAgent, kQuit, kNextMission, kAbortMission, kQuitMission };

    Question(MenuScreen &screen, About about, const Menu *under);

    /** Whether the answer was yes. */
    bool ask() { return run() != 0; }

protected:
    void draw(Canvas &canvas) const override;
    void act(int button) override;

private:
    size_t _picture;
    int _yes;
};

/** A text with an OK. */
class MessageBox : public Menu {
public:
    MessageBox(MenuScreen &screen, std::string_view text, const Menu *under);

protected:
    void draw(Canvas &canvas) const override;
    void act(int /*button*/) override { end(1); }

private:
    std::vector<std::string> _lines;
};

} // namespace reluva::jedi
