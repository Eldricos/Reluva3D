// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"
#include "emulation/dos/caller.h"
#include "emulation/pc/cmos.h"
#include "emulation/pc/game_port.h"
#include "emulation/pc/tandy_video.h"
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
    ///@{
    void start(x86::Cpu &cpu) const;
    void start(Caller &cpu) const;
    ///@}
    /** The devices' ports (not owned); none, every port reads all ones. */
    void attach(x86::Cpu::PortBus *ports) { _ports = ports; }
    /**
     * The VGA (not owned), for setting its modes and for VBE 2.0's
     * functions (10h's 4Fh); none, there's no VESA BIOS.
     */
    void attachVga(pc::Vga *vga) { _vga = vga; }
    /**
     * The PCjr's or Tandy 1000's video (not owned), in place of the VGA:
     * its modes, its pages through 10h's 05h, its palette through 10h's
     * 10h and 0Bh; text written in the page the processor sees.
     */
    void attachTandy(pc::TandyVideo *video) { _tandy = video; }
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
    /**
     * The same for any caller, `real` for 16-bit offsets: 16h waits for a
     * key when the caller can retry().
     */
    bool serve(Caller &cpu, uint8_t vector, bool real);
    /**
     * IRQ 0's count of the day's ticks alone, without its end of
     * interrupt: for a real-mode machine's handler, which calls 1Ch
     * between the two, as the AT's BIOS does.
     */
    void tick(Caller &cpu) const;
    /** Whether `vector` is an IRQ's at the BIOS's bases. */
    static bool isIrq(uint8_t vector) {
        return (vector >= kMasterBase && vector < kMasterBase + 8) || (vector >= kSlaveBase && vector < kSlaveBase + 8);
    }

    /**
     * Writes text at the cursor as DOS's console does, through the
     * BIOS's teletype, tabs to the next eighth column; not to `output`.
     */
    ///@{
    void write(x86::Cpu &cpu, std::string_view text);
    void write(Caller &cpu, std::string_view text);
    ///@}

    /** Called when the program sets a video mode (10h's 00h): the mode, its bit 7 cleared. */
    std::function<void(uint8_t mode)> onSetMode;
    /** What the program writes as text by 10h's 09h, 0Ah and 0Eh. */
    std::function<void(std::string_view text)> output;
    /** Called with an interrupt and AX that aren't supported; the program's registers are left as they were. */
    std::function<void(uint8_t vector, uint16_t ax)> onUnsupported;

    /**
     * The next key in the BIOS's buffer, as 16h's 00h gives it (scan code
     * high, character low), taken from the buffer with `take`; false if
     * there's none. DOS's console input reads it.
     */
    bool nextKey(Caller &cpu, uint16_t &key, bool take);
    /** Empties the BIOS's key buffer, as DOS's 0Ch does. */
    void flushKeys(Caller &cpu);
    /** Its state, saved or loaded: the VBE mode and the keyboard's E0h; the rest is in memory and the devices. */
    void sync(SavedState &s);

private:
    bool serveVector(Caller &cpu, uint8_t vector);
    bool video(Caller &cpu);
    bool vesa(Caller &cpu);
    bool keyboard(Caller &cpu);
    bool clock(Caller &cpu);
    bool system(Caller &cpu) const;
    void irq(Caller &cpu, int line);
    void key(Caller &cpu, uint8_t scancode);
    bool pushKey(Caller &cpu, uint16_t key);
    void teletype(Caller &cpu, char c, bool tell = true);
    bool fonts(Caller &cpu);
    void placeCursor(Caller &cpu);
    void setCursorShape(uint16_t shape);
    void attribute(uint8_t index, uint8_t value);
    uint8_t attribute(uint8_t index);
    void cgaPalette(uint8_t mode, uint8_t bh, uint8_t bl);
    void crtc(uint8_t index, uint8_t value);
    uint32_t textMemory(uint8_t mode) const;
    bool tandyVideo(Caller &cpu);
    void textCell(Caller &cpu, uint8_t page, uint8_t row, uint8_t column, char c, uint8_t attribute,
                  bool keepAttribute);
    void scroll(Caller &cpu, int lines, uint8_t attribute, uint8_t top, uint8_t left, uint8_t bottom, uint8_t right);
    uint8_t in(uint16_t port);
    void out(uint16_t port, uint8_t value);
    uint8_t cmos(uint8_t index);
    void setCmos(uint8_t index, uint8_t value);

    Settings _settings;
    x86::Cpu::PortBus *_ports = nullptr;
    pc::Vga *_vga = nullptr;
    pc::TandyVideo *_tandy = nullptr;
    const pc::GamePort *_gamePort = nullptr;
    uint16_t _vbeMode = 0;  // the VBE mode set, with its bit 14 for linear; 0 for a BIOS mode
    bool _real = false;     // offsets 16 bits: in realInterrupt, or serve()'s `real`
    bool _extended = false; // the keyboard sent E0h, the next key is the gray keys'
};

} // namespace reluva::dos
