// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/pc/clock.h"
#include "emulation/pc/cmos.h"
#include "emulation/pc/dma.h"
#include "emulation/pc/keyboard_controller.h"
#include "emulation/pc/pic.h"
#include "emulation/pc/pit.h"
#include "emulation/pc/port_bus.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/cpu16.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace reluva::audio {
class OPLChip;
}

namespace reluva::pc {

/**
 * The devices on an AT's board, wired as an AT's are and set up as its
 * BIOS leaves them, and the processor run between their events
 * (docs/common/pc/devices.md#the-board): the clock, the port bus, both
 * 8259As, the 8254 and port 61h, the 8042, the CMOS clock and both
 * 8237As.
 *
 * IRQ 0 is the timer's counter 0, 1 the keyboard, 8 the CMOS clock and 12
 * the controller's auxiliary byte; the master's IR2 is the slave. On the
 * processor's thread only.
 */
class Board {
public:
    struct Settings {
        /** The processor's instructions a second, for a pace the same on every run; 0 for the wall clock's. */
        uint64_t instructionsPerSecond = 0;
        /** The CMOS clock's date and time at the start. */
        Cmos::DateTime start;
        /** The machine's memory in all, for the CMOS's sizes. */
        uint32_t memoryKiB = 16 * 1024;
        /** At the wall clock, the processor's instructions a second at most; 0 for as many as the host runs. */
        uint64_t speedLimit = 0;
    };

    explicit Board(const Settings &settings);
    ~Board();
    Board(const Board &) = delete;
    Board &operator=(const Board &) = delete;

    /**
     * Runs `cpu`'s DOS program on this board from now on: `dos` with the
     * bus as its ports and the interrupt controllers' acknowledge, given
     * to Cpu::setDos. The processor stays the caller's, and must outlive
     * the board's runs.
     */
    void attach(x86::Cpu &cpu, x86::Cpu::Dos dos);
    /**
     * Runs the 16-bit processor's real-mode program on this board: its
     * ports the bus, its interrupts the controllers'. As for the other,
     * the processor must outlive the board's runs.
     */
    void attach(x86::Cpu16 &cpu);
    /**
     * Runs the processor for `cycles` of the machine's time, its devices'
     * events each at its cycle; a halted processor waits for the next
     * (skipped to it at a fixed pace, slept till it at the wall clock's).
     * Ends early, `end` saying why, when a native yields; a failure is
     * the processor's.
     */
    Error run(uint64_t cycles, x86::Cpu::RunEnd &end);
    /** The machine's time, brought up to the processor's. */
    uint64_t now();
    /** At the wall clock, the host's time since the last run left out, as for a game that was paused. */
    void resume() {
        _pace.resume();
        _owed = 0;
    }
    /**
     * Puts `chip` (not owned) on the bus at `base` (388h for an AdLib's):
     * `ports` of them, or 0 for its own, two for an OPL2 and four for an
     * OPL3 (two, a Sound Blaster's base+8, give an OPL3's first bank);
     * each access moves its time on to the machine's first.
     */
    void placeOpl(audio::OPLChip &chip, uint16_t base, int ports = 0);
    /**
     * The board's state, saved or loaded between runs: the clock and its
     * events first, then its devices and pace. The processor and the
     * devices put on it are their owners' to save, after it.
     */
    void sync(SavedState &s);

    Scheduler scheduler;
    PortBus bus;
    PicPair pics;
    Pit pit;
    KeyboardController keyboard;
    Cmos cmos;
    /** Its memory the processor's, from attach(). */
    Dma dma;

private:
    class OplPorts;
    class Processor;
    class Processor32;
    class Processor16;

    void attachProcessor(std::unique_ptr<Processor> processor);

    // Brings the machine's time up to the processor's executed().
    void catchUp();

    Pace _pace;
    std::unique_ptr<Processor> _cpu;
    bool _running = false;
    uint64_t _runEndsAt = 0; // the cycle the current run() slice was made to end at
    // Under a limit, the cycles a sleep ran over: the processor still owes
    // their instructions, which the next slices run.
    uint64_t _owed = 0;
    std::vector<std::unique_ptr<OplPorts>> _opls;
};

} // namespace reluva::pc
