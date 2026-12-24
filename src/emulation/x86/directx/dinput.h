// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "emulation/x86/win32.h"

#include <memory>
#include <string>

namespace reluva::x86 {

/**
 * DirectInput (DINPUT.dll's DirectInputCreateA and DirectInputCreateEx, up
 * to DirectX 7's interfaces) for the programs that use it, written from
 * Microsoft's documentation: the system mouse and keyboard, read with the
 * data formats programs give (c_dfDIMouse, c_dfDIKeyboard or their own),
 * as an immediate state or a buffer of changes. They hear the input the
 * engine passes to the process (Win32Process::rawInput). Game controllers
 * are there once the engine gives them (setGamepad), and a joystick for
 * forces alone (setForceJoystick), listed only to programs that ask for one
 * with force feedback. DirectX 8's DirectInput is there once asked for
 * (provideVersion8), without that joystick.
 */
class DirectInput {
public:
    /**
     * Provides DINPUT.dll's two functions to `process`. Their stand-ins point
     * into this object, so it has to outlive the program's use of them.
     */
    explicit DirectInput(Win32Process &process);
    ~DirectInput();

    /**
     * Provides DINPUT8.dll's DirectInput8Create too, and DirectInput 8's
     * class to CoCreateInstance, for a program of DirectX 8 or later; call
     * it once, before the program is loaded. It's asked for, not always
     * there, as its interfaces take room in the process's memory: the
     * programs without it keep the addresses their tests' records have. An
     * engine setting Win32Process::createComObject itself does so first.
     */
    void provideVersion8();

    /**
     * Whether the program holds the mouse: a mouse device acquired
     * exclusively, whose movement it reads, Windows' pointer hidden.
     */
    bool mouseHeld() const;

    /**
     * From now on a force feedback joystick by this name is attached; with
     * an empty one, none is. From any thread.
     */
    void setForceJoystick(const std::string &name);
    /** The forces the program's effects ask for now, none without such a joystick. From any thread. */
    GamepadForce force() const;

    /**
     * Controller `index` (0 or 1) as it is now, or unplugged (nullptr, as
     * both start): a joystick of the axes, buttons and hat
     * Joysticks::stateOf gives it. Any thread may call it; the program sees
     * the state of the last call before it polls or reads the device, so a
     * press begun and ended between two reads is missed.
     */
    void setGamepad(int index, const GamepadState *pad);

    struct State;

private:
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
