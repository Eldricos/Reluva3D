// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"
#include "emulation/pc/clock.h"
#include "emulation/pc/port_bus.h"

#include <cstdint>
#include <deque>
#include <functional>
#include <span>

namespace reluva::pc {

/**
 * The AT's 8042 keyboard controller at 60h and 64h, with the keyboard
 * behind it (docs/common/pc/devices.md#the-keyboard-controller): its
 * status, command byte, commands, output port (A20 and the processor's
 * reset), and the keyboard's own commands and scancodes.
 *
 * The keyboard sends set 1, as the controller's translation gives a
 * program; the next byte comes a byte's time after the last was read, as
 * the controller holds the keyboard's clock while its buffer is full.
 */
class KeyboardController : public PortDevice {
public:
    /** Master clock cycles between two of the keyboard's bytes: about 1 ms *(guessed)*. */
    static constexpr uint64_t kByteCycles = kClockRate / 1000;

    explicit KeyboardController(Scheduler &scheduler) : _scheduler(scheduler) {}
    KeyboardController(const KeyboardController &) = delete;
    KeyboardController &operator=(const KeyboardController &) = delete;

    /** Puts it on the bus: 60h and 64h. */
    void map(PortBus &bus);
    /**
     * Bytes the keyboard sends, as set 1 scancodes (a key's make code, and
     * its break code with bit 7 set, E0h before an extended key's): kept
     * while the keyboard's scanning is on.
     */
    void fromKeyboard(std::span<const uint8_t> bytes);
    /** Whether the A20 line is enabled: the output port's bit 1. */
    bool a20() const { return (_outputPort & 0x02) != 0; }
    /** The command byte: bit 0 IRQ 1, bit 1 IRQ 12, bit 4 the keyboard off, bit 6 translation. */
    uint8_t commandByte() const { return _command; }

    /** IRQ 1's level, called when it changes: the output buffer full with a keyboard byte. */
    std::function<void(bool high)> onIrq1;
    /** IRQ 12's: with an auxiliary device's byte (only D3h's here). */
    std::function<void(bool high)> onIrq12;
    /** Called when the output port's bit 1 changes. */
    std::function<void(bool enabled)> onA20;
    /** Called when the controller resets the processor (the output port's bit 0 low). */
    std::function<void()> onReset;

    uint8_t in(uint16_t port) override;
    void out(uint16_t port, uint8_t value) override;

    /** Its state, saved or loaded (docs/common/pc/state.md). */
    void sync(SavedState &s);

private:
    struct Byte {
        uint8_t value;
        bool aux;
    };
    // What the next write to 60h is: a controller command's data, a
    // keyboard command's argument, or (none) a command to the keyboard.
    enum class Expect : uint8_t {
        kNone,
        kCommandByte,
        kOutputPort,
        kKeyboardOutput,
        kAuxOutput,
        kAuxDevice,
        kLeds,
        kTypematic,
        kScanSet,
    };

    void command(uint8_t value);
    void keyboardCommand(uint8_t value);
    void reply(uint8_t value, bool aux = false); // the controller's own, at once
    void keyboardSends(uint8_t value);           // the keyboard's, after any before it
    void deliver();
    void delivery(); // the next key's event
    void updateIrqs();
    void writeOutputPort(uint8_t value);

    Scheduler &_scheduler;
    std::deque<Byte> _fromController;
    std::deque<uint8_t> _fromKeyboard;
    uint8_t _output = 0;
    bool _full = false;
    bool _aux = false;
    bool _lastWasCommand = false;
    uint8_t _command = 0x45;    // as an AT's BIOS leaves it: IRQ 1, the system flag, translation
    uint8_t _outputPort = 0x03; // the processor running, A20 on *(guessed: as HIMEM leaves it)*
    Expect _expect = Expect::kNone;
    bool _scanning = true;
    uint8_t _lastSent = 0xfa;
    uint64_t _nextKeyAt = 0;
    bool _deliverySet = false;
    Scheduler::Id _delivery;
    bool _irq1 = false;
    bool _irq12 = false;
};

} // namespace reluva::pc
