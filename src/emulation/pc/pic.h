// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"
#include "emulation/pc/port_bus.h"

#include <cstdint>
#include <functional>

namespace reluva::pc {

/**
 * One Intel 8259A interrupt controller, as an x86 processor's program sees
 * it at its two ports, A0 low and high
 * (docs/common/pc/devices.md#the-interrupt-controllers):
 * its initialization words, its masks, end of interrupt and rotation, and
 * reading its registers or polling it.
 */
class Pic : public PortDevice {
public:
    /** Sets input IR`line` (0-7) high or low: a request on a rising edge, or while high in level mode. */
    void setLine(int line, bool high);
    /** Whether the chip's INT output is high: a request it would give the processor. */
    bool output() const { return pending() >= 0; }
    /**
     * The processor's acknowledge (INTA): the IR taken, its in-service bit
     * set (but in automatic EOI), or 7 with none set when nothing is
     * asked for, the 8259A's spurious interrupt.
     */
    int acknowledge();
    /** The vector the chip gives for IR`line`, by its ICW2. */
    uint8_t vector(int line) const { return uint8_t((_vectorBase & 0xf8) | (line & 7)); }
    /** Whether IR`line` has a slave on it, by the master's ICW3. */
    bool cascaded(int line) const { return !_single && (_cascade >> line & 1); }

    uint8_t requests() const { return _irr; }
    uint8_t inService() const { return _isr; }
    uint8_t mask() const { return _imr; }

    uint8_t in(uint16_t port) override;
    void out(uint16_t port, uint8_t value) override;

    /** Called when output() may have changed. */
    std::function<void()> onChange;

    /** Its state, saved or loaded (docs/common/pc/state.md). */
    void sync(SavedState &s);

private:
    // The highest-priority IR asked for, not masked, and above every IR in
    // service; -1 for none.
    int pending() const;
    void endOfInterrupt(int line, bool rotate);
    void changed() const {
        if (onChange)
            onChange();
    }

    uint8_t _irr = 0;    // requests
    uint8_t _isr = 0;    // in service
    uint8_t _imr = 0;    // masked
    uint8_t _levels = 0; // the inputs' levels
    int _step = 0;       // the initialization word expected next: 2 to 4, or 0
    bool _needIcw4 = false;
    bool _single = true;
    bool _level = false; // ICW1's LTIM
    bool _autoEoi = false;
    bool _rotateInAutoEoi = false;
    bool _specialMask = false;
    bool _readIsr = false;
    bool _poll = false;
    uint8_t _vectorBase = 0;
    uint8_t _cascade = 0; // ICW3
    int _lowest = 7;      // the IR of the lowest priority
};

/**
 * The PC/AT's two 8259As: the master at 20h, the slave at A0h on the
 * master's IR2, IRQs 0-7 the master's and 8-15 the slave's.
 */
class PicPair {
public:
    PicPair();
    PicPair(const PicPair &) = delete;
    PicPair &operator=(const PicPair &) = delete;

    /** Sets IRQ `irq` (0-15) high or low. */
    void setIrq(int irq, bool high);
    /** Whether the master's INT output is high. */
    bool output() const { return master.output(); }
    /** INTA: the vector of the interrupt taken, through the slave when the master's IR has one. */
    uint8_t acknowledge();
    /** Puts both on the bus: 20h-21h and A0h-A1h. */
    void map(PortBus &bus);

    Pic master;
    Pic slave;
    /** Called when output() may have changed. */
    std::function<void()> onChange;

    /** Its state, saved or loaded (docs/common/pc/state.md). */
    void sync(SavedState &s);

private:
    void slaveChanged();
};

} // namespace reluva::pc
