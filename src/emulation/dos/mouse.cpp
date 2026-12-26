// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/dos/mouse.h"

#include <algorithm>
#include <cstdlib>

namespace reluva::dos {

namespace {

using x86::Cpu;

uint16_t low(const Cpu &cpu, int r) {
    return uint16_t(cpu.reg[size_t(r)]);
}

void setLow(Cpu &cpu, int r, uint16_t v) {
    cpu.reg[size_t(r)] = (cpu.reg[size_t(r)] & 0xffff0000u) | v;
}

} // namespace

void Mouse::reset() {
    _x = _screenWidth / 2;
    _y = _screenHeight / 2;
    _minX = 0;
    _maxX = _screenWidth - 1;
    _minY = 0;
    _maxY = _screenHeight - 1;
    _shown = -1;
    _mickeysX = _mickeysY = 0;
    _mickeysPerEightX = 8;
    _mickeysPerEightY = 16;
    std::fill(std::begin(_presses), std::end(_presses), 0);
    std::fill(std::begin(_releases), std::end(_releases), 0);
    _handler = {};
    _pending = 0;
    _totalX = _totalY = 0;
}

std::optional<Mouse::Event> Mouse::takeEvent() {
    const uint16_t wanted = _pending & _handler.mask;
    if (!wanted || !_handler.selector)
        return std::nullopt;
    _pending = 0;
    return Event{_handler.selector,
                 _handler.offset,
                 wanted,
                 uint16_t(_buttons & 7),
                 uint16_t(_x),
                 uint16_t(_y),
                 uint16_t(int16_t(_totalX)),
                 uint16_t(int16_t(_totalY))};
}

void Mouse::clamp() {
    _x = std::clamp(_x, std::min(_minX, _maxX), std::max(_minX, _maxX));
    _y = std::clamp(_y, std::min(_minY, _maxY), std::max(_minY, _maxY));
}

void Mouse::setScreen(int width, int height) {
    _screenWidth = width;
    _screenHeight = height;
}

void Mouse::move(double x, double y) {
    // A real mouse moves by mickeys within the program's range; the host's
    // pointer is a place, so it's put where the program's own would be
    // under it. On the screen, in units of a pixel or, where the range
    // across is a few screens wide, of a part of one: Fable's 0 to 2559 on
    // a screen 640 wide is four to a pixel, its own pointer a quarter of
    // the driver's. A range larger than the screen at that scale is a dial
    // rather than a place (Fable's title menu, 0 to 1023 down): the whole
    // of it across the screen.
    const int scale = std::max(1, (std::abs(_maxX - _minX) + 1 + _screenWidth / 2) / _screenWidth);
    const auto place = [&](double at, int pixels, int from, int to) {
        at = std::clamp(at, 0.0, 1.0);
        const int lowest = std::min(from, to);
        const int span = std::abs(to - from);
        if (span + 1 > pixels * scale)
            return lowest + int(at * span + 0.5);
        return int(at * (pixels * scale - 1) + 0.5);
    };
    const int nx = place(x, _screenWidth, _minX, _maxX);
    const int ny = place(y, _screenHeight, _minY, _maxY);
    // The motion in mickeys, at 0Fh's ratio, its fractions kept.
    _fractionX += double(nx - _x) * _mickeysPerEightX / 8.0;
    _fractionY += double(ny - _y) * _mickeysPerEightY / 8.0;
    const int mx = int(_fractionX);
    const int my = int(_fractionY);
    _fractionX -= mx;
    _fractionY -= my;
    _mickeysX += mx;
    _mickeysY += my;
    _totalX += mx;
    _totalY += my;
    if (mx || my || nx != _x || ny != _y)
        _pending |= 0x01;
    _x = nx;
    _y = ny;
    clamp();
}

void Mouse::setButtons(uint8_t buttons) {
    for (int b = 0; b < 3; ++b) {
        const bool was = _buttons & (1 << b);
        const bool is = buttons & (1 << b);
        if (is && !was) {
            ++_presses[b];
            _pending |= uint16_t(2 << (2 * b));
            _pressX[b] = uint16_t(_x);
            _pressY[b] = uint16_t(_y);
        } else if (was && !is) {
            ++_releases[b];
            _pending |= uint16_t(4 << (2 * b));
            _releaseX[b] = uint16_t(_x);
            _releaseY[b] = uint16_t(_y);
        }
    }
    _buttons = buttons;
}

// Microsoft's mouse driver's functions *(published)*.
bool Mouse::interrupt(Cpu &cpu, bool real) {
    const uint16_t ax = low(cpu, Cpu::EAX);
    const uint16_t bx = low(cpu, Cpu::EBX);
    const int cx = int16_t(low(cpu, Cpu::ECX));
    const int dx = int16_t(low(cpu, Cpu::EDX));
    switch (ax) {
    case 0x0000: // reset: there, with two buttons
    case 0x0021:
        reset();
        setLow(cpu, Cpu::EAX, 0xffff);
        setLow(cpu, Cpu::EBX, 2);
        return true;
    case 0x0001:
        if (_shown < 0)
            ++_shown;
        return true;
    case 0x0002:
        --_shown;
        return true;
    case 0x0003: // the buttons and where it is
        setLow(cpu, Cpu::EBX, _buttons & 7);
        setLow(cpu, Cpu::ECX, uint16_t(_x));
        setLow(cpu, Cpu::EDX, uint16_t(_y));
        return true;
    case 0x0004:
        _x = cx;
        _y = dx;
        clamp();
        return true;
    case 0x0005: // a button's presses since last asked, and where the last was
    case 0x0006: {
        const int b = std::min<int>(bx, 2);
        const bool press = ax == 5;
        setLow(cpu, Cpu::EAX, _buttons & 7);
        setLow(cpu, Cpu::EBX, press ? _presses[b] : _releases[b]);
        setLow(cpu, Cpu::ECX, press ? _pressX[b] : _releaseX[b]);
        setLow(cpu, Cpu::EDX, press ? _pressY[b] : _releaseY[b]);
        (press ? _presses[b] : _releases[b]) = 0;
        return true;
    }
    case 0x0007:
        _minX = cx;
        _maxX = dx;
        clamp();
        return true;
    case 0x0008:
        _minY = cx;
        _maxY = dx;
        clamp();
        return true;
    case 0x0009: // the graphics cursor's shape, and 0Ah's text cursor: there's none drawn
    case 0x000a:
        return true;
    case 0x000b: // the motion since last asked
        setLow(cpu, Cpu::ECX, uint16_t(_mickeysX));
        setLow(cpu, Cpu::EDX, uint16_t(_mickeysY));
        _mickeysX = _mickeysY = 0;
        return true;
    case 0x000c:    // the event handler, at ES:EDX, for the conditions in CX; a mask of 0 none
        if (real) { // a real-mode handler can't be called: none runs
            _handler = {};
        } else {
            _handler = {uint16_t(cx), cpu.sreg[Cpu::kEs], cpu.reg[Cpu::EDX]};
            if (_handler.mask == 0)
                _handler = {};
        }
        _pending = 0;
        return true;
    case 0x000f:
        if (cx > 0)
            _mickeysPerEightX = cx;
        if (dx > 0)
            _mickeysPerEightY = dx;
        return true;
    case 0x001a: // the sensitivity: taken
    case 0x001d: // the page
        return true;
    case 0x001b:
        setLow(cpu, Cpu::EBX, 50);
        setLow(cpu, Cpu::ECX, 50);
        setLow(cpu, Cpu::EDX, 50);
        return true;
    case 0x0024: // the driver's version, 8.05, a PS/2 mouse on IRQ 12
        setLow(cpu, Cpu::EBX, 0x0805);
        setLow(cpu, Cpu::ECX, 0x040c);
        return true;
    default:
        if (onUnsupported)
            onUnsupported(ax);
        return true;
    }
}

} // namespace reluva::dos
