// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/pc/clock.h"
#include "emulation/pc/port_bus.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <optional>

namespace reluva::pc {

/**
 * A serial port: National Semiconductor's 16550A UART
 * (docs/common/pc/uart.md), its eight registers at its base, its 16-byte
 * FIFOs, its interrupts on its IRQ through OUT2, and its line to the far
 * end of a null-modem cable, which the machine gives it. A character
 * goes each way each character time at the divisor's rate. On the
 * processor's thread only.
 */
class Uart : public PortDevice {
public:
    struct Settings {
        uint16_t base = 0x3f8;
        int irq = 4;
    };

    Uart(Scheduler &scheduler, const Settings &settings);
    ~Uart() override;
    Uart(const Uart &) = delete;
    Uart &operator=(const Uart &) = delete;

    /** Puts its eight ports on the bus. */
    void map(PortBus &bus);
    const Settings &settings() const { return _settings; }

    /** The cable: whether the far end is there (its DSR, CTS and carrier). */
    std::function<bool()> carrier;
    /** Takes up to `size` bytes come from the far end; how many. */
    std::function<size_t(uint8_t *data, size_t size)> receive;
    /** A byte sent to the far end. */
    std::function<void(uint8_t byte)> send;
    /** The IRQ line, up or down. */
    std::function<void(int irq, bool high)> onIrq;

    /** The rate the divisor gives, in bits a second: 115200 over it. */
    uint32_t baud() const { return 115200u / (_divisor ? _divisor : 1u); }

    uint8_t in(uint16_t port) override;
    void out(uint16_t port, uint8_t value) override;

private:
    void schedule();
    void tick();
    void update();
    bool fifo() const { return _fcr & 0x01; }
    size_t depth() const { return fifo() ? 16 : 1; }
    size_t trigger() const;
    uint8_t modemStatus() const;
    void noteModem();
    std::optional<uint8_t> nextByte();

    Scheduler &_scheduler;
    Settings _settings;
    std::optional<Scheduler::Id> _event;
    uint16_t _divisor = 12; // 9600 bits a second, as the BIOS leaves it
    uint8_t _ier = 0;
    uint8_t _fcr = 0;
    uint8_t _lcr = 0x03;
    uint8_t _mcr = 0;
    uint8_t _scratch = 0;
    uint8_t _deltas = 0;      // the modem status's bits 0-3
    uint8_t _lastModem = 0;   // its bits 4-7, when last looked at
    bool _overrun = false;    // LSR bit 1, till read
    bool _thrPending = false; // the transmitter's empty interrupt, till IIR or THR clears it
    int _idle = 0;            // character times since the receiver last took one, for its timeout
    bool _irq = false;
    std::deque<uint8_t> _rx;
    std::deque<uint8_t> _tx;
    std::deque<uint8_t> _inbound; // come from the far end, not yet in the receiver
};

} // namespace reluva::pc
