// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/pc/uart.h"

#include <array>

namespace reluva::pc {

namespace {

// The registers' offsets from the base, and their bits, as National
// Semiconductor's PC16550D datasheet has them *(published)*.
constexpr uint16_t kData = 0;      // RBR, THR; with DLAB the divisor's low byte
constexpr uint16_t kEnable = 1;    // IER; with DLAB the divisor's high byte
constexpr uint16_t kIdentify = 2;  // IIR read, FCR written
constexpr uint16_t kLine = 3;      // LCR
constexpr uint16_t kModem = 4;     // MCR
constexpr uint16_t kLineState = 5; // LSR
constexpr uint16_t kModemState = 6;
constexpr uint16_t kScratch = 7;
constexpr uint8_t kDlab = 0x80;
constexpr uint8_t kLoop = 0x10;
constexpr uint8_t kOut2 = 0x08;
// The interrupts IER enables.
constexpr uint8_t kReceived = 0x01;
constexpr uint8_t kEmpty = 0x02;
constexpr uint8_t kLineError = 0x04;
constexpr uint8_t kModemChange = 0x08;
// A character's bits on the line: a start bit, 8 data bits and a stop bit.
constexpr uint64_t kBitsPerCharacter = 10;

} // namespace

Uart::Uart(Scheduler &scheduler, const Settings &settings) : _scheduler(scheduler), _settings(settings) {
    schedule();
}

Uart::~Uart() {
    if (_event)
        _scheduler.cancel(*_event);
}

void Uart::map(PortBus &bus) {
    bus.map(_settings.base, 8, this);
}

void Uart::schedule() {
    const uint64_t every = kClockRate * kBitsPerCharacter / baud();
    _event = _scheduler.schedule(_scheduler.now() + (every ? every : 1), [this](uint64_t) {
        _event.reset();
        tick();
        schedule();
    });
}

size_t Uart::trigger() const {
    if (!fifo())
        return 1;
    static constexpr std::array<size_t, 4> kLevels = {1, 4, 8, 14};
    return kLevels[_fcr >> 6 & 3];
}

// In loopback, the modem's outputs are its inputs: DTR to DSR, RTS to
// CTS, OUT1 to RI and OUT2 to the carrier. Else the null-modem cable's:
// all on while the far end is there.
uint8_t Uart::modemStatus() const {
    if (_mcr & kLoop)
        return uint8_t((_mcr & 0x02 ? 0x10 : 0) | (_mcr & 0x01 ? 0x20 : 0) | (_mcr & 0x04 ? 0x40 : 0) |
                       (_mcr & kOut2 ? 0x80 : 0));
    return carrier && carrier() ? 0xb0 : 0x00;
}

// The deltas: CTS, DSR and the carrier changed; RI's trailing edge.
void Uart::noteModem() {
    const uint8_t now = modemStatus();
    const uint8_t changed = now ^ _lastModem;
    _deltas |= uint8_t((changed & 0x10 ? 0x01 : 0) | (changed & 0x20 ? 0x02 : 0) | (changed & 0x80 ? 0x08 : 0) |
                       ((_lastModem & 0x40) && !(now & 0x40) ? 0x04 : 0));
    _lastModem = now;
}

// The next byte from the far end, read from the link in runs.
std::optional<uint8_t> Uart::nextByte() {
    if (_inbound.empty() && receive) {
        std::array<uint8_t, 256> got{};
        const size_t n = receive(got.data(), got.size());
        _inbound.insert(_inbound.end(), got.begin(), got.begin() + long(n));
    }
    if (_inbound.empty())
        return std::nullopt;
    const uint8_t b = _inbound.front();
    _inbound.pop_front();
    return b;
}

// One character time: the transmitter sends one, the receiver takes one,
// held back while its FIFO is full, as the far end's flow control would.
void Uart::tick() {
    if (!_tx.empty()) {
        const uint8_t b = _tx.front();
        _tx.pop_front();
        if (_mcr & kLoop) {
            if (_rx.size() < depth()) {
                _rx.push_back(b);
                _idle = 0;
            } else {
                _overrun = true;
            }
        } else if (send) {
            send(b);
        }
        if (_tx.empty())
            _thrPending = true;
    }
    if (!(_mcr & kLoop) && _rx.size() < depth()) {
        if (const std::optional<uint8_t> b = nextByte()) {
            _rx.push_back(*b);
            _idle = 0;
        }
    }
    if (!_rx.empty() && _idle < 4)
        ++_idle;
    noteModem();
    update();
}

// The IRQ: an enabled interrupt pending, through OUT2.
void Uart::update() {
    const bool pending = ((_ier & kLineError) && _overrun) ||
                         ((_ier & kReceived) && (_rx.size() >= trigger() || (!_rx.empty() && _idle >= 4))) ||
                         ((_ier & kEmpty) && _thrPending) || ((_ier & kModemChange) && _deltas);
    const bool high = pending && (_mcr & kOut2);
    if (high != _irq) {
        _irq = high;
        if (onIrq)
            onIrq(_settings.irq, high);
    }
}

uint8_t Uart::in(uint16_t port) {
    uint8_t v = 0xff;
    switch (port - _settings.base) {
    case kData:
        if (_lcr & kDlab)
            return uint8_t(_divisor);
        v = 0;
        if (!_rx.empty()) {
            v = _rx.front();
            _rx.pop_front();
            _idle = 0;
        }
        break;
    case kEnable:
        return _lcr & kDlab ? uint8_t(_divisor >> 8) : _ier;
    case kIdentify: {
        // The highest pending: the line's error, data received (or its
        // timeout), the transmitter empty, the modem's change; bit 0 set
        // for none, bits 6 and 7 with the FIFOs on.
        const uint8_t fifos = fifo() ? 0xc0 : 0x00;
        if ((_ier & kLineError) && _overrun)
            v = 0x06;
        else if ((_ier & kReceived) && _rx.size() >= trigger())
            v = 0x04;
        else if ((_ier & kReceived) && !_rx.empty() && _idle >= 4)
            v = fifo() ? 0x0c : 0x04;
        else if ((_ier & kEmpty) && _thrPending) {
            v = 0x02;
            _thrPending = false; // reading it as the source clears it
        } else if ((_ier & kModemChange) && _deltas)
            v = 0x00;
        else
            v = 0x01;
        v |= fifos;
        break;
    }
    case kLine:
        return _lcr;
    case kModem:
        return _mcr;
    case kLineState:
        v = uint8_t((_rx.empty() ? 0 : 0x01) | (_overrun ? 0x02 : 0) | (_tx.empty() ? 0x60 : 0));
        _overrun = false;
        break;
    case kModemState:
        noteModem();
        v = uint8_t(_lastModem | _deltas);
        _deltas = 0;
        break;
    case kScratch:
        return _scratch;
    default:
        break;
    }
    update();
    return v;
}

void Uart::out(uint16_t port, uint8_t value) {
    switch (port - _settings.base) {
    case kData:
        if (_lcr & kDlab) {
            _divisor = uint16_t((_divisor & 0xff00) | value);
            break;
        }
        if (_tx.size() < depth())
            _tx.push_back(value);
        _thrPending = false;
        break;
    case kEnable:
        if (_lcr & kDlab) {
            _divisor = uint16_t((_divisor & 0x00ff) | value << 8);
            break;
        }
        // Enabling the transmitter's interrupt with it empty gives one.
        if ((value & kEmpty) && !(_ier & kEmpty) && _tx.empty())
            _thrPending = true;
        _ier = value & 0x0f;
        break;
    case kIdentify: // FCR: turning the FIFOs on or off clears them, as bits 1 and 2 do
        if ((value ^ _fcr) & 0x01) {
            _rx.clear();
            _tx.clear();
        }
        if (value & 0x02)
            _rx.clear();
        if (value & 0x04)
            _tx.clear();
        _fcr = value & 0xc9;
        break;
    case kLine:
        _lcr = value;
        break;
    case kModem:
        _mcr = value & 0x1f;
        noteModem();
        break;
    case kScratch:
        _scratch = value;
        break;
    default:
        break;
    }
    update();
}

} // namespace reluva::pc
