// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"
#include "emulation/pc/clock.h"
#include "emulation/pc/port_bus.h"

#include <array>
#include <cstdint>

namespace reluva::pc {

/**
 * IBM's game control adapter as a program reads it (docs/common/pc/game-port.md):
 * port 201h, its four axes' one-shots started by a write and timed as the
 * scheduler's cycles pass, so a program counting in a loop measures where
 * a stick is; its four buttons in bits 4 to 7, 0 while pressed. Two
 * joysticks, A and B, each connected or not. On the processor's thread
 * only.
 */
class GamePort : public PortDevice {
public:
    /** The axes: A's X and Y, then B's, as the port's bits 0 to 3. */
    static constexpr int kAxes = 4;

    explicit GamePort(Scheduler &scheduler) : _scheduler(scheduler) {}
    GamePort(const GamePort &) = delete;
    GamePort &operator=(const GamePort &) = delete;

    /** Puts it at 201h. */
    void map(PortBus &bus);

    /** Whether joystick A, and B, are plugged in: an axis of none never times out. */
    void connect(bool a, bool b);
    bool connected(int stick) const { return _connected[size_t(stick & 1)]; }
    /** An axis's place, -1 (left, up) to 1 (right, down); 0 the middle. */
    void setAxis(int axis, double place);
    /** The buttons held: bit 0 A's first, 1 A's second, 2 B's first, 3 B's second. */
    void setButtons(uint8_t buttons) { _buttons = buttons & 15; }

    /** An axis as interrupt 15h's 84h gives it: 0 to 255 across its range, 0 for one not connected. */
    uint16_t biosReading(int axis) const;
    /** The buttons as the port's bits 4 to 7 read: each 0 while held. */
    uint8_t buttonBits() const { return uint8_t((~_buttons & 15) << 4); }

    uint8_t in(uint16_t port) override;
    void out(uint16_t port, uint8_t value) override;

    /** An axis's time from the write to its bit's fall, in the clock's cycles, at its place. */
    uint64_t axisCycles(int axis) const;

    /** Its state, saved or loaded (docs/common/pc/state.md). */
    void sync(SavedState &s);

private:
    Scheduler &_scheduler;
    std::array<bool, 2> _connected{};
    std::array<double, kAxes> _place{}; // 0 to 1 across the stick's travel
    uint8_t _buttons = 0;
    bool _fired = false;
    uint64_t _firedAt = 0;
};

} // namespace reluva::pc
