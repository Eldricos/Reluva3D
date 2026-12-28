// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/dos/mouse.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace reluva::dos {

namespace {

using x86::Cpu;

uint16_t low(Caller &cpu, int r) {
    return uint16_t(cpu.reg(r));
}

void setLow(Caller &cpu, int r, uint16_t v) {
    cpu.reg(r) = (cpu.reg(r) & 0xffff0000u) | v;
}

} // namespace

void Mouse::reset() {
    _s.x = _screenWidth / 2;
    _s.y = _screenHeight / 2;
    _s.minX = 0;
    _s.maxX = _screenWidth - 1;
    _s.minY = 0;
    _s.maxY = _screenHeight - 1;
    _s.shown = -1;
    _s.mickeysX = _s.mickeysY = 0;
    _s.mickeysPerEightX = 8;
    _s.mickeysPerEightY = 16;
    std::fill(std::begin(_s.presses), std::end(_s.presses), 0);
    std::fill(std::begin(_s.releases), std::end(_s.releases), 0);
    _s.handler = {};
    _s.pending = 0;
    _s.totalX = _s.totalY = 0;
}

std::optional<Mouse::Event> Mouse::takeEvent() {
    const uint16_t wanted = _s.pending & _s.handler.mask;
    if (!wanted || !_s.handler.selector)
        return std::nullopt;
    _s.pending = 0;
    return Event{_s.handler.selector,
                 _s.handler.offset,
                 wanted,
                 uint16_t(_buttons & 7),
                 uint16_t(_s.x),
                 uint16_t(_s.y),
                 uint16_t(int16_t(_s.totalX)),
                 uint16_t(int16_t(_s.totalY)),
                 _s.handler.realMode};
}

void Mouse::clamp() {
    _s.x = std::clamp(_s.x, std::min(_s.minX, _s.maxX), std::max(_s.minX, _s.maxX));
    _s.y = std::clamp(_s.y, std::min(_s.minY, _s.maxY), std::max(_s.minY, _s.maxY));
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
    // of it across the screen. So is one smaller than the screen, which
    // the program scales itself: Links LS's 0 to 639 by 0 to 199, the
    // driver's own, at 800 by 600.
    const int scale = std::max(1, (std::abs(_s.maxX - _s.minX) + 1 + _screenWidth / 2) / _screenWidth);
    const auto place = [&](double at, int pixels, int from, int to) {
        at = std::clamp(at, 0.0, 1.0);
        const int lowest = std::min(from, to);
        const int span = std::abs(to - from);
        if (span + 1 > pixels * scale || span + 1 < pixels)
            return lowest + int(at * span + 0.5);
        return int(at * (pixels * scale - 1) + 0.5);
    };
    const int nx = place(x, _screenWidth, _s.minX, _s.maxX);
    const int ny = place(y, _screenHeight, _s.minY, _s.maxY);
    // The motion in mickeys, at 0Fh's ratio, its fractions kept.
    _s.fractionX += double(nx - _s.x) * _s.mickeysPerEightX / 8.0;
    _s.fractionY += double(ny - _s.y) * _s.mickeysPerEightY / 8.0;
    const int mx = int(_s.fractionX);
    const int my = int(_s.fractionY);
    _s.fractionX -= mx;
    _s.fractionY -= my;
    _s.mickeysX += mx;
    _s.mickeysY += my;
    _s.totalX += mx;
    _s.totalY += my;
    if (mx || my || nx != _s.x || ny != _s.y)
        _s.pending |= 0x01;
    _s.x = nx;
    _s.y = ny;
    clamp();
}

void Mouse::setButtons(uint8_t buttons) {
    for (int b = 0; b < 3; ++b) {
        const bool was = _buttons & (1 << b);
        const bool is = buttons & (1 << b);
        if (is && !was) {
            ++_s.presses[b];
            _s.pending |= uint16_t(2 << (2 * b));
            _s.pressX[b] = uint16_t(_s.x);
            _s.pressY[b] = uint16_t(_s.y);
        } else if (was && !is) {
            ++_s.releases[b];
            _s.pending |= uint16_t(4 << (2 * b));
            _s.releaseX[b] = uint16_t(_s.x);
            _s.releaseY[b] = uint16_t(_s.y);
        }
    }
    _buttons = buttons;
}

// The event handler, at ES:EDX, for the conditions in `mask`; a mask of
// 0 none. A protected-mode program's handler in real mode is called
// through DPMI, if it's a real-mode callback.
void Mouse::interrupt0c(Caller &cpu, bool real, uint16_t mask) {
    const uint32_t offset = real ? cpu.reg(Cpu::EDX) & 0xffff : cpu.reg(Cpu::EDX);
    _s.handler =
        mask == 0 ? Handler{} : Handler{mask, cpu.segment(Cpu::kEs), offset, cpu.base(Cpu::kEs), real && !_realProgram};
    _s.pending = 0;
}

bool Mouse::interrupt(Cpu &cpu, bool real) {
    CpuCaller caller(cpu);
    return serve(caller, real);
}

// Microsoft's mouse driver's functions *(published)*.
bool Mouse::serve(Caller &cpu, bool real) {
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
        if (_s.shown < 0)
            ++_s.shown;
        return true;
    case 0x0002:
        --_s.shown;
        return true;
    case 0x0003: // the buttons and where it is
        setLow(cpu, Cpu::EBX, _buttons & 7);
        setLow(cpu, Cpu::ECX, uint16_t(_s.x));
        setLow(cpu, Cpu::EDX, uint16_t(_s.y));
        return true;
    case 0x0004:
        _s.x = cx;
        _s.y = dx;
        clamp();
        return true;
    case 0x0005: // a button's presses since last asked, and where the last was
    case 0x0006: {
        const int b = std::min<int>(bx, 2);
        const bool press = ax == 5;
        setLow(cpu, Cpu::EAX, _buttons & 7);
        setLow(cpu, Cpu::EBX, press ? _s.presses[b] : _s.releases[b]);
        setLow(cpu, Cpu::ECX, press ? _s.pressX[b] : _s.releaseX[b]);
        setLow(cpu, Cpu::EDX, press ? _s.pressY[b] : _s.releaseY[b]);
        (press ? _s.presses[b] : _s.releases[b]) = 0;
        return true;
    }
    case 0x0007:
        _s.minX = cx;
        _s.maxX = dx;
        clamp();
        return true;
    case 0x0008:
        _s.minY = cx;
        _s.maxY = dx;
        clamp();
        return true;
    case 0x0009: // the graphics cursor's shape, and 0Ah's text cursor: there's none drawn
        _s.hotSpotX = bx;
        _s.hotSpotY = uint16_t(cx);
        return true;
    case 0x000a:
        return true;
    case 0x000b: // the motion since last asked
        setLow(cpu, Cpu::ECX, uint16_t(_s.mickeysX));
        setLow(cpu, Cpu::EDX, uint16_t(_s.mickeysY));
        _s.mickeysX = _s.mickeysY = 0;
        return true;
    case 0x000c:
        interrupt0c(cpu, real, uint16_t(cx));
        return true;
    case 0x000f:
        if (cx > 0)
            _s.mickeysPerEightX = cx;
        if (dx > 0)
            _s.mickeysPerEightY = dx;
        return true;
    case 0x0010: // an area the cursor is hidden in: there's none drawn
    case 0x001c: // the interrupt rate
    case 0x0022: // the language
        return true;
    case 0x0013: // the double-speed threshold, 0 its default
        _s.sensitivity[2] = dx > 0 ? uint16_t(dx) : 50;
        return true;
    case 0x0014: { // swaps the event handler for ES:EDX's, for the conditions in CX
        const Handler was = _s.handler;
        interrupt0c(cpu, real, uint16_t(cx));
        setLow(cpu, Cpu::ECX, was.mask);
        cpu.setSegment(Cpu::kEs, was.selector, was.base);
        cpu.reg(Cpu::EDX) = real ? (cpu.reg(Cpu::EDX) & 0xffff0000u) | (was.offset & 0xffff) : was.offset;
        return true;
    }
    case 0x0015: // the state's size, for 16h's buffer
        setLow(cpu, Cpu::EBX, uint16_t(sizeof(State)));
        return true;
    case 0x0016: // the state saved to ES:EDX, and 17h's restored from it
    case 0x0017: {
        const uint32_t at = cpu.base(Cpu::kEs) + (real ? uint32_t(dx & 0xffff) : cpu.reg(Cpu::EDX));
        const std::span<uint8_t> memory = cpu.memory();
        if (uint64_t(at) + sizeof(State) > memory.size())
            return true;
        if (ax == 0x16) {
            std::memcpy(memory.data() + at, &_s, sizeof(State));
            cpu.noteWrite(at, uint32_t(sizeof(State)));
        } else {
            std::memcpy(&_s, memory.data() + at, sizeof(State));
            clamp();
        }
        return true;
    }
    case 0x001a: // the sensitivity: across, down, and the double-speed threshold
        _s.sensitivity[0] = bx;
        _s.sensitivity[1] = uint16_t(cx);
        _s.sensitivity[2] = uint16_t(dx);
        return true;
    case 0x001b:
        setLow(cpu, Cpu::EBX, _s.sensitivity[0]);
        setLow(cpu, Cpu::ECX, _s.sensitivity[1]);
        setLow(cpu, Cpu::EDX, _s.sensitivity[2]);
        return true;
    case 0x001d: // the page
        _s.page = bx;
        return true;
    case 0x001e:
        setLow(cpu, Cpu::EBX, _s.page);
        return true;
    case 0x0023: // the language: English
        setLow(cpu, Cpu::EBX, 0);
        return true;
    case 0x0026: // the largest place: the screen's, the driver on
        setLow(cpu, Cpu::EBX, 0);
        setLow(cpu, Cpu::ECX, uint16_t(_screenWidth - 1));
        setLow(cpu, Cpu::EDX, uint16_t(_screenHeight - 1));
        return true;
    case 0x002a: // the show counter, the hot spot, and a PS/2 mouse
        setLow(cpu, Cpu::EAX, uint16_t(int16_t(_s.shown)));
        setLow(cpu, Cpu::EBX, _s.hotSpotX);
        setLow(cpu, Cpu::ECX, _s.hotSpotY);
        setLow(cpu, Cpu::EDX, 4);
        return true;
    case 0x0031: // the range
        setLow(cpu, Cpu::EAX, uint16_t(_s.minX));
        setLow(cpu, Cpu::EBX, uint16_t(_s.minY));
        setLow(cpu, Cpu::ECX, uint16_t(_s.maxX));
        setLow(cpu, Cpu::EDX, uint16_t(_s.maxY));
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

void Mouse::sync(SavedState &s) {
    s.part("mouse");
    s.io(_realProgram);
    s.io(_screenWidth);
    s.io(_screenHeight);
    s.io(_s.x);
    s.io(_s.y);
    s.io(_s.minX);
    s.io(_s.maxX);
    s.io(_s.minY);
    s.io(_s.maxY);
    s.io(_s.shown);
    s.io(_s.handler.mask);
    s.io(_s.handler.selector);
    s.io(_s.handler.offset);
    s.io(_s.handler.base);
    s.io(_s.handler.realMode);
    s.io(_s.pending);
    s.io(_s.totalX);
    s.io(_s.totalY);
    s.io(_s.mickeysX);
    s.io(_s.mickeysY);
    s.io(_s.mickeysPerEightX);
    s.io(_s.mickeysPerEightY);
    s.io(_s.fractionX);
    s.io(_s.fractionY);
    for (int i = 0; i < 3; ++i) {
        s.io(_s.presses[i]);
        s.io(_s.releases[i]);
        s.io(_s.pressX[i]);
        s.io(_s.pressY[i]);
        s.io(_s.releaseX[i]);
        s.io(_s.releaseY[i]);
        s.io(_s.sensitivity[i]);
    }
    s.io(_s.hotSpotX);
    s.io(_s.hotSpotY);
    s.io(_s.page);
}

} // namespace reluva::dos
