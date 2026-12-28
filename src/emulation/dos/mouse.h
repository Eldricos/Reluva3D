// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"
#include "emulation/dos/caller.h"
#include "emulation/x86/cpu.h"

#include <cstdint>
#include <functional>
#include <optional>

namespace reluva::dos {

/**
 * A mouse driver as Microsoft's (docs/common/dos/machine.md#what-reluva-supports): interrupt
 * 33h's position, buttons, range and motion, fed by the host's mouse in
 * the driver's coordinates. It draws no cursor of its own; `visible()`
 * says whether the program wants one, for the machine to draw.
 */
class Mouse {
public:
    /** Sees to interrupt 33h; `real`: from real mode, offsets 16 bits. */
    bool interrupt(x86::Cpu &cpu, bool real);
    /** The same for any caller. */
    bool serve(Caller &cpu, bool real);
    /** For a real-mode program: its handlers, from real mode, are its segments' and offsets. */
    void setRealProgram(bool real) { _realProgram = real; }

    /** The host's mouse: where it is, from 0 to 1 across the screen and down it, and its buttons (bit 0 left, 1 right, 2 middle). */
    void move(double x, double y);
    void setButtons(uint8_t buttons);
    /** The screen's width and height in the driver's coordinates, for the mode set: 640 by 200 in mode 13h. */
    void setScreen(int width, int height);

    /** Whether the program has the driver's cursor shown (its counter at 0). */
    bool visible() const { return _s.shown >= 0; }
    int x() const { return _s.x; }
    int y() const { return _s.y; }
    /** A call the program asked for (0Ch), of what happened since the last: the registers its handler takes. */
    struct Event {
        uint16_t selector = 0; ///< The handler: its selector, or a real-mode program's segment.
        uint32_t offset = 0;
        uint16_t condition =
            0; ///< AX: bit 0 moved, 1 and 2 the left button pressed and let go, 3 and 4 the right's, 5 and 6 the middle's.
        uint16_t buttons = 0; ///< BX
        uint16_t x = 0;       ///< CX, DX
        uint16_t y = 0;
        uint16_t mickeysX = 0; ///< SI, DI: the motion counted since the driver's reset
        uint16_t mickeysY = 0;
        bool realMode = false; ///< A protected-mode program's handler in real mode, given through DPMI's 0300h.
    };
    /** What the handler is to be told of, if the program set one for any of it: once. */
    std::optional<Event> takeEvent();
    /** An event taken that the program couldn't be called with yet: told with the next. */
    void keep(const Event &event) { _s.pending |= event.condition; }
    /** Called with AX for a function that isn't supported. */
    std::function<void(uint16_t ax)> onUnsupported;

    /** Its state, saved or loaded; the host's buttons are the host's. */
    void sync(SavedState &s);

private:
    struct Handler {
        uint16_t mask = 0;
        uint16_t selector = 0;
        uint32_t offset = 0;
        uint32_t base = 0; // the selector's, for 14h to give it back
        bool realMode = false;
    };
    void reset();
    void clamp();
    void interrupt0c(Caller &cpu, bool real, uint16_t mask);

    bool _realProgram = false;
    int _screenWidth = 640;
    int _screenHeight = 200;
    // What 16h saves and 17h restores, whole: copied as bytes.
    struct State {
        int x = 320;
        int y = 100;
        int minX = 0;
        int maxX = 639;
        int minY = 0;
        int maxY = 199;
        int shown = -1; // the show counter: shown at 0
        Handler handler;
        uint16_t pending = 0; // 0Ch's condition bits since the handler was last called
        int totalX = 0;       // mickeys since the reset, for the handler
        int totalY = 0;
        int mickeysX = 0; // motion since 0Bh last asked, in mickeys
        int mickeysY = 0;
        int mickeysPerEightX = 8; // 0Fh's ratio: mickeys for 8 pixels
        int mickeysPerEightY = 16;
        double fractionX = 0;
        double fractionY = 0;
        uint16_t presses[3]{};
        uint16_t releases[3]{};
        uint16_t pressX[3]{};
        uint16_t pressY[3]{};
        uint16_t releaseX[3]{};
        uint16_t releaseY[3]{};
        uint16_t hotSpotX = 0; // 09h's, for 2Ah
        uint16_t hotSpotY = 0;
        uint16_t page = 0;                      // 1Dh's
        uint16_t sensitivity[3] = {50, 50, 50}; // 1Ah's: across, down, the double-speed threshold
    };
    State _s;
    uint8_t _buttons = 0; // the host's, held across a restore
};

} // namespace reluva::dos
