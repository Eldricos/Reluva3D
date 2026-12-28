// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/pc/keyboard_controller.h"

namespace reluva::pc {

namespace {

// Status bits (port 64h).
constexpr uint8_t kOutputFull = 0x01;
constexpr uint8_t kSystemFlag = 0x04;
constexpr uint8_t kLastCommand = 0x08; // the last write was to 64h
constexpr uint8_t kNotInhibited = 0x10;
constexpr uint8_t kAuxFull = 0x20;

// The command byte's.
constexpr uint8_t kIrq1Enabled = 0x01;
constexpr uint8_t kIrq12Enabled = 0x02;
constexpr uint8_t kKeyboardOff = 0x10;
constexpr uint8_t kAuxOff = 0x20;
constexpr uint8_t kTranslate = 0x40;

// The keyboard's answers.
constexpr uint8_t kAck = 0xfa;
constexpr uint8_t kResend = 0xfe;
constexpr uint8_t kPassed = 0xaa;

} // namespace

void KeyboardController::map(PortBus &bus) {
    bus.map(0x60, 1, this);
    bus.map(0x64, 1, this);
}

void KeyboardController::fromKeyboard(std::span<const uint8_t> bytes) {
    if (!_scanning)
        return;
    for (const uint8_t b : bytes)
        _fromKeyboard.push_back(b);
    deliver();
}

void KeyboardController::reply(uint8_t value, bool aux) {
    _fromController.push_back({value, aux});
    deliver();
}

void KeyboardController::keyboardSends(uint8_t value) {
    _lastSent = value;
    _fromKeyboard.push_back(value);
    deliver();
}

void KeyboardController::deliver() {
    if (_full)
        return;
    if (!_fromController.empty()) {
        const Byte b = _fromController.front();
        _fromController.pop_front();
        _output = b.value;
        _aux = b.aux;
        _full = true;
        updateIrqs();
        return;
    }
    if (_fromKeyboard.empty() || (_command & kKeyboardOff))
        return;
    const uint64_t now = _scheduler.now();
    if (now < _nextKeyAt) {
        if (!_deliverySet) {
            _delivery = _scheduler.schedule(_nextKeyAt, [this](uint64_t) { delivery(); });
            _deliverySet = true;
        }
        return;
    }
    _output = _fromKeyboard.front();
    _fromKeyboard.pop_front();
    _aux = false;
    _full = true;
    updateIrqs();
}

void KeyboardController::delivery() {
    _deliverySet = false;
    deliver();
}

void KeyboardController::updateIrqs() {
    const bool irq1 = _full && !_aux && (_command & kIrq1Enabled);
    const bool irq12 = _full && _aux && (_command & kIrq12Enabled);
    if (irq1 != _irq1) {
        _irq1 = irq1;
        if (onIrq1)
            onIrq1(irq1);
    }
    if (irq12 != _irq12) {
        _irq12 = irq12;
        if (onIrq12)
            onIrq12(irq12);
    }
}

void KeyboardController::writeOutputPort(uint8_t value) {
    const bool wasA20 = a20();
    _outputPort = value;
    if (a20() != wasA20 && onA20)
        onA20(a20());
    if (!(value & 0x01)) {
        _outputPort |= 0x01; // the reset is a pulse: the processor starts again
        if (onReset)
            onReset();
    }
}

uint8_t KeyboardController::in(uint16_t port) {
    if (port == 0x64) {
        uint8_t s = kNotInhibited;
        if (_full)
            s |= kOutputFull | (_aux ? kAuxFull : 0);
        if (_command & kSystemFlag)
            s |= kSystemFlag;
        if (_lastWasCommand)
            s |= kLastCommand;
        return s;
    }
    // Reading the buffer empties it; with nothing new it reads the last byte again.
    const uint8_t v = _output;
    if (_full) {
        _full = false;
        updateIrqs();
        if (!_aux)
            _nextKeyAt = _scheduler.now() + kByteCycles;
        deliver();
    }
    return v;
}

void KeyboardController::out(uint16_t port, uint8_t value) {
    if (port == 0x64) {
        _lastWasCommand = true;
        command(value);
        return;
    }
    _lastWasCommand = false;
    const Expect expect = _expect;
    _expect = Expect::kNone;
    switch (expect) {
    case Expect::kCommandByte:
        _command = value;
        updateIrqs();
        deliver();
        break;
    case Expect::kOutputPort:
        writeOutputPort(value);
        break;
    case Expect::kKeyboardOutput:
        reply(value);
        break;
    case Expect::kAuxOutput:
        reply(value, true);
        break;
    case Expect::kAuxDevice:
        break; // no mouse there to answer
    case Expect::kLeds:
    case Expect::kTypematic:
        keyboardSends(kAck);
        break;
    case Expect::kScanSet:
        keyboardSends(kAck);
        if (value == 0) // which set: 2, as translation gives it to the program
            keyboardSends((_command & kTranslate) ? 0x41 : 0x02);
        break;
    default:
        keyboardCommand(value);
        break;
    }
}

void KeyboardController::command(uint8_t value) {
    switch (value) {
    case 0x20:
        reply(_command);
        break;
    case 0x60:
        _expect = Expect::kCommandByte;
        break;
    case 0xa7:
        _command |= kAuxOff;
        break;
    case 0xa8:
        _command &= uint8_t(~kAuxOff);
        break;
    case 0xa9: // the auxiliary interface's test: no error
    case 0xab: // the keyboard interface's
        reply(0x00);
        break;
    case 0xaa: // the controller's self-test: passed
        reply(0x55);
        break;
    case 0xad:
        _command |= kKeyboardOff;
        break;
    case 0xae:
        _command &= uint8_t(~kKeyboardOff);
        deliver();
        break;
    case 0xc0: // the input port: not inhibited, no manufacturing jumper, a colour display *(guessed)*
        reply(0xb0);
        break;
    case 0xd0:
        reply(uint8_t((_outputPort & 0xcf) | (_full && !_aux ? 0x10 : 0) | (_full && _aux ? 0x20 : 0)));
        break;
    case 0xd1:
        _expect = Expect::kOutputPort;
        break;
    case 0xd2:
        _expect = Expect::kKeyboardOutput;
        break;
    case 0xd3:
        _expect = Expect::kAuxOutput;
        break;
    case 0xd4:
        _expect = Expect::kAuxDevice;
        break;
    case 0xe0: // the test inputs: both low
        reply(0x00);
        break;
    default:
        // F0h-FFh pulse the output port's bits 0-3 whose bits here are 0:
        // FEh, bit 0 alone, the processor's reset.
        if (value >= 0xf0 && !(value & 0x01) && onReset)
            onReset();
        break;
    }
}

void KeyboardController::keyboardCommand(uint8_t value) {
    switch (value) {
    case 0xff: // reset: its self-test passed, scanning on
        _fromKeyboard.clear();
        _scanning = true;
        keyboardSends(kAck);
        keyboardSends(kPassed);
        break;
    case 0xfe:
        keyboardSends(_lastSent);
        break;
    case 0xf6: // the defaults
    case 0xf4: // scanning on
        _scanning = true;
        keyboardSends(kAck);
        break;
    case 0xf5: // the defaults, scanning off
        _scanning = false;
        _fromKeyboard.clear();
        keyboardSends(kAck);
        break;
    case 0xf3:
        _expect = Expect::kTypematic;
        keyboardSends(kAck);
        break;
    case 0xf2: // an MF2 keyboard, its ID translated when translation is on
        keyboardSends(kAck);
        keyboardSends(0xab);
        keyboardSends((_command & kTranslate) ? 0x41 : 0x83);
        break;
    case 0xf0:
        _expect = Expect::kScanSet;
        keyboardSends(kAck);
        break;
    case 0xee:
        keyboardSends(0xee);
        break;
    case 0xed:
        _expect = Expect::kLeds;
        keyboardSends(kAck);
        break;
    default:
        keyboardSends(kResend);
        break;
    }
}

void KeyboardController::sync(SavedState &s) {
    s.part("keyboard controller");
    uint64_t n = _fromController.size();
    s.io(n);
    if (s.isLoading())
        _fromController.assign(size_t(std::min<uint64_t>(n, 4096)), Byte{0, false});
    for (Byte &b : _fromController) {
        s.io(b.value);
        s.io(b.aux);
    }
    std::vector<uint8_t> keys(_fromKeyboard.begin(), _fromKeyboard.end());
    s.io(keys);
    if (s.isLoading())
        _fromKeyboard.assign(keys.begin(), keys.end());
    s.io(_output);
    s.io(_full);
    s.io(_aux);
    s.io(_lastWasCommand);
    s.io(_command);
    s.io(_outputPort);
    s.io(_expect);
    s.io(_scanning);
    s.io(_lastSent);
    s.io(_nextKeyAt);
    s.io(_irq1);
    s.io(_irq12);
    _scheduler.sync(s, _delivery, [this](uint64_t) { delivery(); });
    if (s.isLoading())
        _deliverySet = _scheduler.waiting(_delivery);
}

} // namespace reluva::pc
