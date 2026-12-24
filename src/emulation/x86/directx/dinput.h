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
 * engine passes to the process (Win32Process::rawInput). Where the
 * player's controller can be given forces, a joystick for them too
 * (IDirectInputDevice2 and its effects), to programs that ask for one with
 * force feedback; its axes and buttons aren't read here (Joysticks).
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

    struct State;

private:
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
