// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/joystick.h"
#include "emulation/x86/win32.h"

#include <memory>

namespace reluva::x86 {

/**
 * DirectInput (DINPUT.dll's DirectInputCreateA and DirectInputCreateEx, up
 * to DirectX 7's interfaces) for the programs that use it, written from
 * Microsoft's documentation: the system mouse and keyboard, and the
 * joysticks the engine plugs in, read with the data formats programs give
 * (c_dfDIMouse, c_dfDIKeyboard, c_dfDIJoystick or their own), as an
 * immediate state or a buffer of changes. The mouse and keyboard hear the
 * input the engine passes to the process (Win32Process::rawInput).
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
     * Joystick `id` (below Joysticks::kConnectable) is plugged in, or out
     * (nullptr): listed by EnumDevices as a gamepad with the device's axes
     * (X, Y, Z, then the rotations about them), buttons and hat. A device
     * the program made for it stays lost once it's unplugged. On the
     * emulator's thread, as is setJoystick().
     */
    void connectJoystick(int id, const Joysticks::Device *device);
    /** Joystick `id`'s state now: what the program reads at its next poll. */
    void setJoystick(int id, const Joysticks::State &state);

    struct State;

private:
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
