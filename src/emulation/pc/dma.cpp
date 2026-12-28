// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/pc/dma.h"

#include <algorithm>

namespace reluva::pc {

namespace {

// Each channel's page register, as an offset from 80h (IBM's AT technical
// reference): 87h, 83h, 81h, 82h for 0 to 3; 8Fh, 8Bh, 89h, 8Ah for 4 to 7.
constexpr std::array<int, 8> kPage = {7, 3, 1, 2, 0xf, 0xb, 9, 0xa};

constexpr uint8_t kAutoInit = 0x10;
constexpr uint8_t kDown = 0x20;

} // namespace

void Dma::map(PortBus &bus) {
    bus.map(0x00, 16, this);
    for (uint16_t p = 0xc0; p <= 0xde; p += 2) // the second's registers on even ports: its A0 is the bus's A1
        bus.map(p, 1, this);
    bus.map(0x80, 16, this);
}

bool Dma::masked(int channel) const {
    return channel < 0 || channel > 7 || _controllers[size_t(channel / 4)].channels[size_t(channel % 4)].masked;
}

size_t Dma::remaining(int channel) const {
    if (channel < 0 || channel > 7)
        return 0;
    const Channel &c = _controllers[size_t(channel / 4)].channels[size_t(channel % 4)];
    if (c.ended)
        return 0;
    return (size_t(c.count) + 1) * (channel >= 4 ? 2 : 1);
}

size_t Dma::read(int channel, uint8_t *to, size_t bytes) {
    return move(channel, to, nullptr, bytes);
}

size_t Dma::write(int channel, const uint8_t *from, size_t bytes) {
    return move(channel, nullptr, from, bytes);
}

size_t Dma::move(int channel, uint8_t *to, const uint8_t *from, size_t bytes) {
    if (channel < 0 || channel > 7)
        return 0;
    const int kind = to ? 2 : 1; // the mode's bits 2-3: 1 a write transfer (into memory), 2 a read
    Controller &controller = _controllers[size_t(channel / 4)];
    Channel &c = controller.channels[size_t(channel % 4)];
    // The command's bit 2 turns the whole controller off.
    if (c.masked || c.ended || ((c.mode >> 2) & 3) != kind || (controller.command & 0x04))
        return 0;
    const bool words = channel >= 4;
    const size_t unit = words ? 2 : 1;
    const uint32_t page = _pages[size_t(kPage[size_t(channel)])];
    size_t moved = 0;
    while (moved + unit <= bytes) {
        // An 8-bit channel's address wraps in its 64K page, a word channel's
        // in its 128K, the page's bit 0 not used (IBM's AT technical reference).
        const uint32_t at = words ? ((page & 0xfe) << 16) | (uint32_t(c.address) << 1) : (page << 16) | c.address;
        for (size_t i = 0; i < unit; ++i) {
            const size_t addr = at + i;
            if (to)
                to[moved + i] = addr < _memory.size() ? _memory[addr] : 0xff;
            else if (addr < _memory.size())
                _memory[addr] = from[moved + i];
        }
        moved += unit;
        c.address = uint16_t(c.mode & kDown ? c.address - 1 : c.address + 1);
        if (c.count-- == 0) { // past the last: the terminal count
            controller.status |= uint8_t(1 << (channel % 4));
            if (c.mode & kAutoInit) {
                c.address = c.baseAddress;
                c.count = c.baseCount;
            } else {
                c.ended = true;
                c.masked = true; // as the 8237 masks a channel at its terminal count without auto-initialising
                break;
            }
        }
    }
    return moved;
}

uint8_t Dma::in(uint16_t port) {
    if (port >= 0x80 && port < 0x90)
        return _pages[port - 0x80];
    if (port < 0x10)
        return controllerIn(_controllers[0], port);
    return controllerIn(_controllers[1], (port - 0xc0) >> 1);
}

void Dma::out(uint16_t port, uint8_t value) {
    if (port >= 0x80 && port < 0x90) {
        _pages[port - 0x80] = value;
        return;
    }
    if (port < 0x10)
        controllerOut(_controllers[0], port, value);
    else
        controllerOut(_controllers[1], (port - 0xc0) >> 1, value);
}

// The 8237A's registers by their address lines A0-A3 (Intel's datasheet).
uint8_t Dma::controllerIn(Controller &c, int index) {
    if (index < 8) { // the current address (even) or count (odd), a byte at a time
        const Channel &ch = c.channels[size_t(index >> 1)];
        const uint16_t v = index & 1 ? ch.count : ch.address;
        const uint8_t b = uint8_t(c.flipFlop ? v >> 8 : v);
        c.flipFlop = !c.flipFlop;
        return b;
    }
    switch (index) {
    case 8: { // the status: the terminal counts, cleared by reading it
        const uint8_t s = c.status;
        c.status &= 0xf0;
        return s;
    }
    case 13:
        return c.temporary;
    default:
        return 0xff;
    }
}

void Dma::controllerOut(Controller &c, int index, uint8_t value) {
    if (index < 8) { // the base and current address or count together
        Channel &ch = c.channels[size_t(index >> 1)];
        uint16_t &base = index & 1 ? ch.baseCount : ch.baseAddress;
        base = c.flipFlop ? uint16_t((base & 0x00ff) | (value << 8)) : uint16_t((base & 0xff00) | value);
        (index & 1 ? ch.count : ch.address) = base;
        c.flipFlop = !c.flipFlop;
        if (index & 1)
            ch.ended = false;
        return;
    }
    switch (index) {
    case 8:
        c.command = value;
        return;
    case 9: // a software request: the device asks itself here
        c.status = uint8_t((c.status & ~(0x10 << (value & 3))) | ((value & 4 ? 0x10 : 0) << (value & 3)));
        return;
    case 10:
        c.channels[size_t(value & 3)].masked = (value & 4) != 0;
        if (!(value & 4))
            c.channels[size_t(value & 3)].ended = false;
        return;
    case 11: {
        Channel &ch = c.channels[size_t(value & 3)];
        ch.mode = uint8_t(value & 0xfc);
        ch.ended = false;
        return;
    }
    case 12:
        c.flipFlop = false;
        return;
    case 13: // master clear: as at a reset
        c.flipFlop = false;
        c.command = 0;
        c.status = 0;
        c.temporary = 0;
        for (Channel &ch : c.channels)
            ch.masked = true;
        return;
    case 14:
        for (Channel &ch : c.channels) {
            ch.masked = false;
            ch.ended = false;
        }
        return;
    case 15:
        for (size_t i = 0; i < 4; ++i)
            c.channels[i].masked = (value >> i & 1) != 0;
        return;
    default:
        return;
    }
}

void Dma::sync(SavedState &s) {
    s.part("dma");
    for (Controller &c : _controllers) {
        for (Channel &ch : c.channels) {
            s.io(ch.baseAddress);
            s.io(ch.baseCount);
            s.io(ch.address);
            s.io(ch.count);
            s.io(ch.mode);
            s.io(ch.masked);
            s.io(ch.ended);
        }
        s.io(c.flipFlop);
        s.io(c.command);
        s.io(c.status);
        s.io(c.temporary);
    }
    s.io(_pages);
}

} // namespace reluva::pc
