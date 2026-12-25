// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/interface/objects.h"
#include "engines/zero/script/host.h"

#include <array>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

namespace reluva::zero {

/** What the player can do on a screen, by its number in the program. */
enum class MenuInput : uint8_t {
    kAccept,
    kBack,
    kMisc,
    kMisc2,
    kSelect,
    kStart,
    kAction1,
    kAction2,
    kAction3,
    kAction4,
    kLeftTrigger,
    kRightTrigger,
    kPadUp = 24,
    kPadRight,
    kPadDown,
    kPadLeft,
    kUp,
    kRight,
    kDown,
    kLeft,
};

/**
 * The screens the scripts made, and which show: a stack of them, a popup
 * over the screen and an error over both. It calls the scripts' functions
 * for each as it's entered and left, each frame, and for what the player
 * does (docs/engines/zero/games/swbf/systems/interface.md).
 */
class InterfaceScreens {
public:
    /** The host must outlive it. */
    explicit InterfaceScreens(ScriptHost &host) : _host(host) {}

    /**
     * Makes an object with this name, "screen.within.name", and makes it the
     * current one; null if a current one isn't ended.
     */
    InterfaceObject *begin(std::unique_ptr<InterfaceObject> object, const std::string &fullName);
    /** Ends the current object. */
    void end() { _current = nullptr; }
    /** The current object, and the container that places it on the screen; null without. */
    ///@{
    InterfaceObject *current() const { return _current; }
    InterfaceAnchor *anchor() const { return _anchor; }
    ///@}
    /** Whether this is one of its objects. */
    bool owns(const void *object) const { return _all.count(object) != 0; }
    /** Everything on a screen or popup; null if there's none of the name. */
    InterfaceObject *find(const std::string &screen) const;

    /** Shows a screen in place of the last one, over it, or the one before it (or before that, down to `name`). */
    ///@{
    void set(const std::string &name);
    void push(const std::string &name);
    void pop(const std::string &name = {});
    ///@}
    /** Opens a popup, if none is, and closes the one that's open. */
    ///@{
    void openPopup(const std::string &name);
    void closePopup();
    ///@}
    /** Shows an error, a higher number over a lower, and closes it. */
    ///@{
    void openError(int level, const std::u16string &text);
    void closeError();
    ///@}
    /** What shows; empty for none. */
    ///@{
    const std::string &screen() const { return _screen; }
    const std::string &popup() const { return _popup; }
    const std::string &error() const { return _error; }
    ///@}

    /** Something the player does, held down until release(). */
    void press(MenuInput input);
    /** Lets go of it. */
    void release(MenuInput input);
    /** A character typed. */
    void type(char character);
    /** Where the mouse is, in pixels. */
    void moveMouse(int x, int y);
    /** Where the screens know the mouse to be: nowhere near until it moves, or a frame passes. */
    std::array<int, 2> mouse() const { return _mouse; }
    /** Takes no input for so many frames. */
    void ignoreInput(int frames) { _ignored = frames; }
    /** Whether the scripts are told which player did something. */
    void tellPlayer(bool on) { _tellsPlayer = on; }

    /** A frame: what the player did, what's to change, and the screen's own update. */
    void update(float seconds);
    /** What to draw, from the back to the front. */
    std::vector<const InterfaceObject *> shown() const;
    /** Everything it has. */
    const std::vector<InterfaceObject *> &objects() const { return _list; }

private:
    // What's to be done, in order, one after another.
    struct Task {
        enum class Kind : uint8_t { kInput, kType, kMouse, kEnter, kChange, kExit, kSwitch, kUpdate };
        Kind kind;
        MenuInput input = MenuInput::kAccept;
        int number = 0; // the character typed
        bool forward = false;
        float seconds = 0;
        std::string name{};
    };
    enum class State : uint8_t { kNone, kRunning, kChanging, kLeaving };
    // Who's called: the popup alone if there's one, or the screen as well.
    void call(const std::string &function, const ScriptResults &args, bool popupAlone);
    void change(const std::string &name, bool forward);
    void makeCurrent(const std::string &name, bool forward);
    void run(const Task &task);
    void sendInput(MenuInput input);
    void forgetMouse();

    ScriptHost &_host;
    std::map<std::string, std::unique_ptr<InterfaceObject>> _tops; // each screen's and popup's own container
    std::vector<InterfaceObject *> _list;
    std::unordered_set<const void *> _all;
    InterfaceObject *_current = nullptr;
    InterfaceAnchor *_anchor = nullptr;

    std::vector<std::string> _stack{std::string()};
    std::string _screen;
    std::string _popup;
    std::string _error;
    int _errorLevel = 0;
    std::map<int, std::u16string> _errors;
    State _state = State::kNone;
    std::deque<Task> _tasks;
    std::map<MenuInput, float> _held; // the directions, and how long until each repeats
    std::array<int, 2> _mouse{};
    std::array<int, 2> _pointer{};
    int _ignored = 0;
    bool _tellsPlayer = false;
};

} // namespace reluva::zero
