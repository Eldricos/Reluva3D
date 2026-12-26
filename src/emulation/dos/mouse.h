// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"

#include <cstdint>
#include <functional>
#include <optional>

namespace reluva::dos {

/**
 * A mouse driver as Microsoft's (docs/common/dos/mouse.md): interrupt
 * 33h's position, buttons, range and motion, fed by the host's mouse in
 * the driver's coordinates. It draws no cursor of its own; `visible()`
 * says whether the program wants one, for the machine to draw.
 */
class Mouse {
public:
    /** Sees to interrupt 33h; `real`: from real mode, offsets 16 bits. */
    bool interrupt(x86::Cpu &cpu, bool real);

    /** The host's mouse: where it is, from 0 to 1 across the screen and down it, and its buttons (bit 0 left, 1 right, 2 middle). */
    void move(double x, double y);
    void setButtons(uint8_t buttons);
    /** The screen's width and height in the driver's coordinates, for the mode set: 640 by 200 in mode 13h. */
    void setScreen(int width, int height);

    /** Whether the program has the driver's cursor shown (its counter at 0). */
    bool visible() const { return _shown >= 0; }
    int x() const { return _x; }
    int y() const { return _y; }
    /** A call the program asked for (0Ch), of what happened since the last: the registers its handler takes. */
    struct Event {
        uint16_t selector = 0; ///< The handler: protected mode's.
        uint32_t offset = 0;
        uint16_t condition =
            0; ///< AX: bit 0 moved, 1 and 2 the left button pressed and let go, 3 and 4 the right's, 5 and 6 the middle's.
        uint16_t buttons = 0; ///< BX
        uint16_t x = 0;       ///< CX, DX
        uint16_t y = 0;
        uint16_t mickeysX = 0; ///< SI, DI: the motion counted since the driver's reset
        uint16_t mickeysY = 0;
    };
    /** What the handler is to be told of, if the program set one for any of it: once. */
    std::optional<Event> takeEvent();
    /** An event taken that the program couldn't be called with yet: told with the next. */
    void keep(const Event &event) { _pending |= event.condition; }
    /** Called with AX for a function that isn't supported. */
    std::function<void(uint16_t ax)> onUnsupported;

private:
    struct Handler {
        uint16_t mask = 0;
        uint16_t selector = 0;
        uint32_t offset = 0;
    };
    void reset();
    void clamp();

    int _screenWidth = 640;
    int _screenHeight = 200;
    int _x = 320;
    int _y = 100;
    int _minX = 0;
    int _maxX = 639;
    int _minY = 0;
    int _maxY = 199;
    int _shown = -1; // the show counter: shown at 0
    Handler _handler;
    uint16_t _pending = 0; // 0Ch's condition bits since the handler was last called
    int _totalX = 0;       // mickeys since the reset, for the handler
    int _totalY = 0;
    uint8_t _buttons = 0;
    int _mickeysX = 0; // motion since 0Bh last asked, in mickeys
    int _mickeysY = 0;
    int _mickeysPerEightX = 8; // 0Fh's ratio: mickeys for 8 pixels
    int _mickeysPerEightY = 16;
    double _fractionX = 0;
    double _fractionY = 0;
    uint16_t _presses[3]{};
    uint16_t _releases[3]{};
    uint16_t _pressX[3]{};
    uint16_t _pressY[3]{};
    uint16_t _releaseX[3]{};
    uint16_t _releaseY[3]{};
};

} // namespace reluva::dos
