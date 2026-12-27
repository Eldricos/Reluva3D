// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/pc/cmos.h"
#include "emulation/pc/game_port.h"
#include "emulation/pc/vga.h"
#include "emulation/x86/cpu.h"

#include <cstdint>
#include <functional>
#include <string_view>

namespace reluva::dos {

/**
 * The PC's BIOS as a DOS program sees it (docs/common/dos/bios.md): the
 * BIOS data area at 400h, its services (interrupts 10h, 11h, 12h, 15h,
 * 16h and 1Ah, and 33h's answer that there's no mouse driver) and its
 * handlers for the hardware's interrupts, the timer's tick and the
 * keyboard's keys among them. It reaches the devices through the ports,
 * as the BIOS does, so they're the board's (or none).
 */
class Bios {
public:
    struct Settings {
        uint32_t memoryKiB = 16 * 1024; // all of it: 640 below 1 MB, the rest extended
        pc::Cmos::DateTime start;       // for the timer's ticks since midnight
    };
    /** The master and slave 8259As' first vectors, as the BIOS sets them. */
    static constexpr uint8_t kMasterBase = 0x08;
    static constexpr uint8_t kSlaveBase = 0x70;

    explicit Bios(const Settings &settings) : _settings(settings) {}

    /** Fills the BIOS data area as a BIOS leaves it after the machine's start. */
    void start(x86::Cpu &cpu) const;
    /** The devices' ports (not owned); none, every port reads all ones. */
    void attach(x86::Cpu::PortBus *ports) { _ports = ports; }
    /**
     * The VGA (not owned), for setting its modes and for VBE 2.0's
     * functions (10h's 4Fh); none, there's no VESA BIOS.
     */
    void attachVga(pc::Vga *vga) { _vga = vga; }
    /** The game port (not owned), for 15h's 84h; none, it says there's none. */
    void attachGamePort(const pc::GamePort *port) { _gamePort = port; }

    /**
     * Sees to `vector` as the BIOS does, from protected mode (offsets
     * 32 bits): false if the BIOS has nothing at it. An IRQ's vector is
     * its handler: it sends the 8259As their end of interrupt.
     */
    bool interrupt(x86::Cpu &cpu, uint8_t vector);
    /** The same from real mode, as DPMI's 0300h passes it on: offsets 16 bits; 16h waits for no key. */
    bool realInterrupt(x86::Cpu &cpu, uint8_t vector);
    /** Whether `vector` is an IRQ's at the BIOS's bases. */
    static bool isIrq(uint8_t vector) {
        return (vector >= kMasterBase && vector < kMasterBase + 8) || (vector >= kSlaveBase && vector < kSlaveBase + 8);
    }

    /**
     * Writes text at the cursor as DOS's console does, through the
     * BIOS's teletype, tabs to the next eighth column; not to `output`.
     */
    void write(x86::Cpu &cpu, std::string_view text);

    /** Called when the program sets a video mode (10h's 00h): the mode, its bit 7 cleared. */
    std::function<void(uint8_t mode)> onSetMode;
    /** What the program writes as text by 10h's 09h, 0Ah and 0Eh. */
    std::function<void(std::string_view text)> output;
    /** Called with an interrupt and AX that aren't supported; the program's registers are left as they were. */
    std::function<void(uint8_t vector, uint16_t ax)> onUnsupported;

private:
    bool video(x86::Cpu &cpu);
    bool vesa(x86::Cpu &cpu);
    bool keyboard(x86::Cpu &cpu);
    bool clock(x86::Cpu &cpu);
    bool system(x86::Cpu &cpu) const;
    void irq(x86::Cpu &cpu, int line);
    void key(x86::Cpu &cpu, uint8_t scancode);
    bool pushKey(x86::Cpu &cpu, uint16_t key);
    void teletype(x86::Cpu &cpu, char c, bool tell = true);
    bool fonts(x86::Cpu &cpu);
    void placeCursor(x86::Cpu &cpu);
    void setCursorShape(uint16_t shape);
    void crtc(uint8_t index, uint8_t value);
    void textCell(x86::Cpu &cpu, uint8_t page, uint8_t row, uint8_t column, char c, uint8_t attribute,
                  bool keepAttribute);
    void scroll(x86::Cpu &cpu, int lines, uint8_t attribute, uint8_t top, uint8_t left, uint8_t bottom, uint8_t right);
    uint8_t in(uint16_t port);
    void out(uint16_t port, uint8_t value);
    uint8_t cmos(uint8_t index);
    void setCmos(uint8_t index, uint8_t value);

    Settings _settings;
    x86::Cpu::PortBus *_ports = nullptr;
    pc::Vga *_vga = nullptr;
    const pc::GamePort *_gamePort = nullptr;
    uint16_t _vbeMode = 0;  // the VBE mode set, with its bit 14 for linear; 0 for a BIOS mode
    bool _real = false;     // in realInterrupt
    bool _extended = false; // the keyboard sent E0h, the next key is the gray keys'
};

} // namespace reluva::dos
