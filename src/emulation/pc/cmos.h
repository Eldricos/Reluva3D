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
 * The AT's real-time clock and CMOS memory at 70h and 71h, a Motorola
 * MC146818 (docs/common/pc/devices.md#the-cmos-clock): the date and time,
 * its alarm, periodic and update-ended interrupts (IRQ 8), and the
 * BIOS's settings in its memory, filled in as an AT's setup would leave
 * them.
 */
class Cmos : public PortDevice {
public:
    /** A date and time, as the clock keeps it: year 1900 to 2099, month 1-12, day 1-31. */
    struct DateTime {
        int year = 1996;
        int month = 1;
        int day = 1;
        int hour = 0;
        int minute = 0;
        int second = 0;
    };

    /**
     * The clock at `start` at the machine's cycle 0, with `memoryKiB` of
     * memory in all (the first 640 base memory, what's above 1 MiB
     * extended).
     */
    Cmos(Scheduler &scheduler, const DateTime &start, uint32_t memoryKiB);
    Cmos(const Cmos &) = delete;
    Cmos &operator=(const Cmos &) = delete;

    /** Puts it on the bus: 70h and 71h. */
    void map(PortBus &bus);
    /** The date and time now. */
    DateTime now() const;
    /** Whether NMIs are off: port 70h's bit 7, as last written. */
    bool nmiMasked() const { return _nmiMasked; }
    /** IRQ 8's level, called when it changes. */
    std::function<void(bool high)> onIrq8;

    uint8_t in(uint16_t port) override;
    void out(uint16_t port, uint8_t value) override;

    /** Its state, saved or loaded (docs/common/pc/state.md). */
    void sync(SavedState &s);

private:
    uint64_t secondsNow() const;
    uint64_t fractionNow() const; // cycles into the current second
    uint8_t readRegister(int index) const;
    void writeRegister(int index, uint8_t value);
    void setTime(const DateTime &t);
    uint8_t encode(int value) const;
    int decode(uint8_t value) const;
    // The periodic interrupt's frequency in Hz, by register A's rate; 0 for none.
    uint32_t periodicRate() const;
    uint64_t periodsBy(uint64_t cycle) const;
    void updateEnded();
    void scheduleUpdate();
    void schedulePeriodic();
    void updateDue(); // the events
    void periodicDue();
    void updateIrq();

    Scheduler &_scheduler;
    std::array<uint8_t, 128> _ram{};
    int _index = 0;
    bool _nmiMasked = false;
    uint64_t _seconds = 0;   // seconds since 1 January 1900, at _base
    uint64_t _base = 0;      // the machine's cycle the second _seconds began
    bool _set = false;       // register B's SET: the time held
    uint8_t _flags = 0;      // register C's PF, AF and UF, set since it was read
    uint64_t _clearedAt = 0; // the cycle register C was last read, for PF
    bool _irq = false;
    Scheduler::Id _update;
    bool _updateSet = false;
    Scheduler::Id _periodic;
    bool _periodicSet = false;
};

} // namespace reluva::pc
