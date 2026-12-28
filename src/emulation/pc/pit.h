// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"
#include "emulation/pc/clock.h"
#include "emulation/pc/port_bus.h"

#include <array>
#include <cstdint>
#include <functional>

namespace reluva::pc {

/**
 * The Intel 8254 timer at 40h-43h, and the AT's port 61h, whose bits are
 * its third counter's gate and output and the speaker's
 * (docs/common/pc/devices.md#the-timer-and-port-61h).
 *
 * Its counters are worked out from the machine's time when they're read,
 * not counted down: only counter 0's output, IRQ 0, waits in the
 * scheduler, for each time it changes.
 */
class Pit : public PortDevice {
public:
    /** Master clock cycles to one of the counters' input's: 1.193182 MHz. */
    static constexpr uint64_t kDivisor = 12;

    explicit Pit(Scheduler &scheduler) : _scheduler(scheduler) { _counters[2].gate = false; }
    Pit(const Pit &) = delete;
    Pit &operator=(const Pit &) = delete;

    /** Puts it on the bus: 40h-43h and 61h. */
    void map(PortBus &bus);
    /** Counter `n`'s OUT now. */
    bool output(int n);
    /** Counter `n`'s counting element now, in binary (0 for 65536). */
    uint32_t count(int n);
    /** Port 61h's bit 1: whether counter 2's output reaches the speaker. */
    bool speakerData() const { return (_portB & 0x02) != 0; }
    /** Called with counter 0's OUT each time it changes: IRQ 0. */
    std::function<void(bool high)> onOutput0;
    /**
     * Of the input clocks from `from` to `to`, those in which the
     * speaker's input is high: counter 2's OUT with port 61h's bit 1. For
     * clocks since the last change to either, and no later than now.
     */
    uint64_t speakerHigh(uint64_t from, uint64_t to);
    /** Called before a write that may change the speaker's input: port 61h, counter 2's count or its mode. */
    std::function<void()> beforeSpeaker;

    uint8_t in(uint16_t port) override;
    void out(uint16_t port, uint8_t value) override;

    /** Its state, saved or loaded (docs/common/pc/state.md). */
    void sync(SavedState &s);

private:
    struct Counter {
        int mode = 0;
        bool bcd = false;
        int access = 3;        // RW: 1 the low byte, 2 the high, 3 low then high
        uint32_t n = 0;        // the count in use, 1 to 65536 (10000 in BCD)
        uint32_t written = 0;  // the count register: the last count written
        bool loaded = false;   // a count written since the control word
        bool running = false;  // counting (modes 1 and 5: triggered)
        bool gate = true;      // counters 0 and 1 have theirs tied high; 2's is port 61h's bit 0
        uint64_t start = 0;    // the input clock at which the count was loaded
        uint64_t pausedAt = 0; // with the gate low, where counting stopped
        bool paused = false;
        bool hasPending = false; // modes 2 and 3: `written` waits for the next reload
        uint64_t pendingAt = 0;
        bool writeHigh = false; // the next write is a two-byte count's high byte
        uint8_t lowWritten = 0;
        bool readHigh = false; // the next read is the high byte
        bool latched = false;
        uint16_t latch = 0;
        bool statusLatched = false;
        uint8_t status = 0;
        uint8_t control = 0; // the control word's bits 5-0, for the status
    };

    uint64_t tick() const { return _scheduler.now() / kDivisor; }
    // Applies a pending count once its reload has come.
    void settle(Counter &c, uint64_t t);
    bool outputAt(Counter &c, uint64_t t);
    uint32_t valueAt(Counter &c, uint64_t t);
    // The first input clock after `t` at which the output may change, or ~0.
    uint64_t nextChange(Counter &c, uint64_t t);
    // The input clocks since the count was loaded, counting stopped while paused.
    int64_t elapsed(const Counter &c, uint64_t t) const;
    void writeControl(uint8_t value);
    void writeCount(int n, uint8_t value);
    void load(int n, uint32_t count);
    uint8_t readCounter(int n);
    void setGate(int n, bool high);
    // Gives IRQ 0 counter 0's output now, and waits for its next change.
    void update0();
    // Counter 0's output may have changed: its event.
    void changed0();

    Scheduler &_scheduler;
    std::array<Counter, 3> _counters{};
    uint8_t _portB = 0; // port 61h's bits 0-3, as written
    Scheduler::Id _event0;
    bool _event0Set = false;
    bool _out0 = true; // as the BIOS left it, high: its own setting makes no edge
};

} // namespace reluva::pc
