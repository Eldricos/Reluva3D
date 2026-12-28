// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/pc/vga.h"

#include "emulation/pc/cp437_font.h"

#include <algorithm>
#include <cstring>

namespace reluva::pc {

namespace {

constexpr uint32_t kWindow = 0xa0000;
constexpr uint32_t kWindowBytes = 0x10000;

// The VGA BIOS's registers for its modes *(published)*: the CRTC's 19h,
// the sequencer's 5, the graphics controller's 9, the attribute
// controller's 15h, and the miscellaneous output.
struct ModeRegisters {
    std::array<uint8_t, 0x19> crtc;
    std::array<uint8_t, 5> sequencer;
    std::array<uint8_t, 9> graphics;
    std::array<uint8_t, 0x15> attribute;
    uint8_t misc;
};

constexpr ModeRegisters kMode13 = {
    {0x5f, 0x4f, 0x50, 0x82, 0x54, 0x80, 0xbf, 0x1f, 0x00, 0x41, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x9c, 0x8e, 0x8f, 0x28, 0x40, 0x96, 0xb9, 0xa3, 0xff},
    {0x03, 0x01, 0x0f, 0x00, 0x0e},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x05, 0x0f, 0xff},
    {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a,
     0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x41, 0x00, 0x0f, 0x00, 0x00},
    0x63,
};

constexpr ModeRegisters kMode3 = {
    {0x5f, 0x4f, 0x50, 0x82, 0x55, 0x81, 0xbf, 0x1f, 0x00, 0x4f, 0x0d, 0x0e, 0x00,
     0x00, 0x00, 0x00, 0x9c, 0x8e, 0x8f, 0x28, 0x1f, 0x96, 0xb9, 0xa3, 0xff},
    {0x03, 0x00, 0x03, 0x00, 0x02},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x0e, 0x00, 0xff},
    {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x14, 0x07, 0x38, 0x39, 0x3a,
     0x3b, 0x3c, 0x3d, 0x3e, 0x3f, 0x0c, 0x00, 0x0f, 0x08, 0x00},
    0x67,
};

// Modes 0 and 1: mode 3's, but 40 characters across at half the dot clock.
constexpr ModeRegisters kMode1 = {
    {0x2d, 0x27, 0x28, 0x90, 0x2b, 0xa0, 0xbf, 0x1f, 0x00, 0x4f, 0x0d, 0x0e, 0x00,
     0x00, 0x00, 0x00, 0x9c, 0x8e, 0x8f, 0x14, 0x1f, 0x96, 0xb9, 0xa3, 0xff},
    {0x03, 0x08, 0x03, 0x00, 0x02},
    kMode3.graphics,
    kMode3.attribute,
    0x67,
};

// Mode 7: monochrome text at B0000h, its attributes as the MDA's shades.
constexpr ModeRegisters kMode7 = {
    kMode3.crtc,
    kMode3.sequencer,
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x0a, 0x00, 0xff},
    {0x00, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x10, 0x18, 0x18,
     0x18, 0x18, 0x18, 0x18, 0x18, 0x0e, 0x00, 0x0f, 0x08, 0x00},
    0xa6,
};

// The 16-colour modes' registers, from IBM's table of the VGA's modes
// (their sizes, character boxes, rates and double scanning) and its
// registers' definitions *(inferred)*: the timing of the 70 Hz modes
// above, or of 480 lines at 60 Hz; 8-dot characters, byte addressing,
// the four planes enabled, write mode 0, the graphics controller at
// A0000h for 64K.
constexpr std::array<uint8_t, 5> kPlanarSequencer = {0x03, 0x01, 0x0f, 0x00, 0x06};
constexpr std::array<uint8_t, 9> kPlanarGraphics = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x0f, 0xff};
// 350 and 480 lines: the EGA's 64 colours, as text has them.
constexpr std::array<uint8_t, 0x15> kPlanarAttribute = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x14,
                                                        0x07, 0x38, 0x39, 0x3a, 0x3b, 0x3c, 0x3d,
                                                        0x3e, 0x3f, 0x01, 0x00, 0x0f, 0x00, 0x00};
// 200 lines: the bright colours at 10h-17h, a 200-line EGA monitor's intensity in bit 4.
constexpr std::array<uint8_t, 0x15> kAttribute200 = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x10, 0x11, 0x12,
                                                     0x13, 0x14, 0x15, 0x16, 0x17, 0x01, 0x00, 0x0f, 0x00, 0x00};

// 320 by 200: mode 1's 40 columns at half the dot clock, each line twice.
constexpr ModeRegisters kModeD = {
    {0x2d, 0x27, 0x28, 0x90, 0x2b, 0x80, 0xbf, 0x1f, 0x00, 0xc0, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x9c, 0x8e, 0x8f, 0x14, 0x00, 0x96, 0xb9, 0xe3, 0xff},
    {0x03, 0x09, 0x0f, 0x00, 0x06},
    kPlanarGraphics,
    kAttribute200,
    0x63,
};

// 640 by 200: mode 3's timing, each line twice.
constexpr ModeRegisters kModeE = {
    {0x5f, 0x4f, 0x50, 0x82, 0x54, 0x80, 0xbf, 0x1f, 0x00, 0xc0, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x9c, 0x8e, 0x8f, 0x28, 0x00, 0x96, 0xb9, 0xe3, 0xff},
    kPlanarSequencer,
    kPlanarGraphics,
    kAttribute200,
    0x63,
};

// 640 by 350 at 70 Hz: 449 lines, 350 shown.
constexpr ModeRegisters kMode10 = {
    {0x5f, 0x4f, 0x50, 0x82, 0x54, 0x80, 0xbf, 0x1f, 0x00, 0x40, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x83, 0x85, 0x5d, 0x28, 0x00, 0x63, 0xba, 0xe3, 0xff},
    kPlanarSequencer,
    kPlanarGraphics,
    kPlanarAttribute,
    0xa3,
};

// 640 by 480 at 60 Hz: 525 lines, 480 shown, the sync from 490 to 492.
constexpr ModeRegisters kMode12 = {
    {0x5f, 0x4f, 0x50, 0x82, 0x54, 0x80, 0x0b, 0x3e, 0x00, 0x40, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0xea, 0x8c, 0xdf, 0x28, 0x00, 0xe7, 0x04, 0xe3, 0xff},
    kPlanarSequencer,
    kPlanarGraphics,
    kPlanarAttribute,
    0xe3,
};

// CGA's graphics modes as a VGA keeps them: mode 0Dh's 320 by 200 (640
// in mode 6), the memory at B8000h for 32K, odd and even bytes apart
// as the CGA's two banks of lines, and its palettes in the attribute
// controller: in mode 4 the BIOS's default, cyan, magenta and white,
// bright; in mode 5 cyan, red and white; in mode 6 white *(inferred)*.
constexpr ModeRegisters kMode4 = {
    {0x2d, 0x27, 0x28, 0x90, 0x2b, 0x80, 0xbf, 0x1f, 0x00, 0xc1, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x9c, 0x8e, 0x8f, 0x14, 0x00, 0x96, 0xb9, 0xa2, 0xff},
    {0x03, 0x09, 0x03, 0x00, 0x02},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x30, 0x0f, 0x00, 0xff},
    {0x00, 0x13, 0x15, 0x17, 0x02, 0x04, 0x06, 0x07, 0x10, 0x11, 0x12,
     0x13, 0x14, 0x15, 0x16, 0x17, 0x01, 0x00, 0x03, 0x00, 0x00},
    0x63,
};
constexpr ModeRegisters kMode5 = {
    kMode4.crtc,
    kMode4.sequencer,
    kMode4.graphics,
    {0x00, 0x13, 0x14, 0x17, 0x02, 0x04, 0x06, 0x07, 0x10, 0x11, 0x12,
     0x13, 0x14, 0x15, 0x16, 0x17, 0x01, 0x00, 0x03, 0x00, 0x00},
    0x63,
};
constexpr ModeRegisters kMode6 = {
    {0x5f, 0x4f, 0x50, 0x82, 0x54, 0x80, 0xbf, 0x1f, 0x00, 0xc1, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x9c, 0x8e, 0x8f, 0x28, 0x00, 0x96, 0xb9, 0xc2, 0xff},
    {0x03, 0x01, 0x01, 0x00, 0x06},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0d, 0x00, 0xff},
    {0x00, 0x17, 0x17, 0x17, 0x17, 0x17, 0x17, 0x17, 0x17, 0x17, 0x17,
     0x17, 0x17, 0x17, 0x17, 0x17, 0x01, 0x00, 0x01, 0x00, 0x00},
    0x63,
};

// 640 by 480 in two colours: mode 12h's timing, the one plane shown, white on black.
constexpr ModeRegisters kMode11 = {
    kMode12.crtc,
    kPlanarSequencer,
    kPlanarGraphics,
    {0x00, 0x3f, 0x3f, 0x3f, 0x3f, 0x3f, 0x3f, 0x3f, 0x3f, 0x3f, 0x3f,
     0x3f, 0x3f, 0x3f, 0x3f, 0x3f, 0x01, 0x00, 0x01, 0x00, 0x00},
    0xe3,
};

const ModeRegisters &registersOf(uint8_t mode) {
    switch (mode) {
    case 4:
        return kMode4;
    case 5:
        return kMode5;
    case 6:
        return kMode6;
    case 0x11:
        return kMode11;
    case 0x13:
        return kMode13;
    case 0x0d:
        return kModeD;
    case 0x0e:
        return kModeE;
    case 0x10:
        return kMode10;
    case 0x12:
        return kMode12;
    case 0:
    case 1:
        return kMode1;
    case 7:
        return kMode7;
    default:
        return kMode3;
    }
}

// In the 200-line modes the BIOS's DAC has bit 4 as intensity, as the
// 200-line EGA monitor took it, with colour 6 brown *(guessed)*.
std::array<uint8_t, 3> colour200(uint8_t i) {
    const auto part = [&](int primary) { return uint8_t((i >> primary & 1) * 0x2a + (i >> 4 & 1) * 0x15); };
    std::array<uint8_t, 3> c = {part(2), part(1), part(0)};
    if ((i & 0x17) == 0x06)
        c[1] = 0x15;
    return c;
}

// The EGA's 64 colours, as the VGA BIOS puts them in the DAC for its
// 16-colour modes: bits 0-2 blue, green and red at two thirds, bits 3-5
// the same at a third *(published)*. In mode 7, shades of grey.
std::array<uint8_t, 3> egaColour(uint8_t i, bool mono) {
    if (mono) {
        const uint8_t grey = uint8_t((i & 0x08 ? 0x2a : 0) + (i & 0x10 ? 0x15 : 0));
        return {grey, grey, grey};
    }
    const auto part = [&](int primary, int secondary) {
        return uint8_t((i >> primary & 1) * 0x2a + (i >> secondary & 1) * 0x15);
    };
    return {part(2, 5), part(1, 4), part(0, 3)};
}

// VESA's monitor timings for VBE's modes past VGA's *(published)*: 60 Hz.
constexpr Vga::Timing kTiming480 = {25175000, 800, 640, 525, 480, 490, 492};
constexpr Vga::Timing kTiming600 = {40000000, 1056, 800, 628, 600, 601, 605};
constexpr Vga::Timing kTiming768 = {65000000, 1344, 1024, 806, 768, 771, 777};
constexpr Vga::Timing kTiming1024 = {108000000, 1688, 1280, 1066, 1024, 1025, 1028};

// 8 bits from the DAC's 6, as a DAC's output reaches full scale.
uint8_t eightBits(uint8_t six) {
    return uint8_t((six << 2) | (six >> 4));
}

// The timing a VGA mode's registers make: its totals and retrace from
// the CRTC, its clock from the miscellaneous output, 8 or 9 dots a
// character from the sequencer (IBM's VGA reference).
Vga::Timing timingOf(const std::array<uint8_t, 0x19> &crtc, uint8_t misc, uint8_t clocking) {
    const uint32_t dotsPerCharacter = (clocking & 1) ? 8 : 9;
    // The clocking mode's bit 3 halves the dot clock (modes 0, 1 and 0Dh).
    const uint32_t clock = ((misc >> 2 & 3) == 1 ? 28322000 : 25175000) / ((clocking & 0x08) ? 2 : 1);
    const uint8_t overflow = crtc[7];
    const uint32_t total = crtc[6] | (overflow & 0x01) << 8 | (overflow & 0x20) << 4;
    const uint32_t display = crtc[0x12] | (overflow & 0x02) << 7 | (overflow & 0x40) << 3;
    const uint32_t retrace = crtc[0x10] | (overflow & 0x04) << 6 | (overflow & 0x80) << 2;
    // The retrace ends at the next line whose low 4 bits are register 11h's.
    uint32_t end = (retrace & ~0xfu) | (crtc[0x11] & 0xf);
    if (end <= retrace)
        end += 0x10;
    return {
        clock, (crtc[0] + 5u) * dotsPerCharacter, (crtc[1] + 1u) * dotsPerCharacter, total + 2, display + 1, retrace,
        end};
}

} // namespace

std::vector<uint8_t> Vga::Frame::rgb() const {
    if (!direct.empty())
        return direct;
    std::vector<uint8_t> out(pixels.size() * 3);
    for (size_t i = 0; i < pixels.size(); ++i)
        std::copy_n(colours[pixels[i]].begin(), 3, out.begin() + long(i * 3));
    return out;
}

Vga::Vga(Scheduler &scheduler, const Settings &settings) : _scheduler(scheduler), _settings(settings) {
    // As the BIOS leaves it: mode 3, the DAC's colours black.
    setMode(3, true);
}

void Vga::map(PortBus &bus) {
    bus.map(0x3c0, 16, this);
    bus.map(0x3d4, 2, this);
    bus.map(0x3da, 1, this);
}

std::span<uint8_t> Vga::window() const {
    if (_memory.size() < kWindow + kWindowBytes)
        return {};
    return _memory.subspan(kWindow, kWindowBytes);
}

std::span<uint8_t> Vga::cardMemory() const {
    if (_memory.size() < uint64_t(_settings.linearAddress) + _settings.memoryBytes)
        return {};
    return _memory.subspan(_settings.linearAddress, _settings.memoryBytes);
}

void Vga::clear() {
    std::fill(_planes.begin(), _planes.end(), 0);
    if (const std::span<uint8_t> w = window(); !w.empty())
        std::fill(w.begin(), w.end(), 0);
    if (const std::span<uint8_t> m = cardMemory(); !m.empty())
        std::fill(m.begin(), m.end(), 0);
}

// A banked mode's window holds its bank's 64K: the card's memory has it
// back before another bank comes, and before the picture is read.
void Vga::flushWindow() {
    const std::span<uint8_t> w = window();
    const std::span<uint8_t> m = cardMemory();
    if (_kind != Kind::kBanked || w.empty() || m.empty() || uint64_t(_bank + 1) * kWindowBytes > m.size())
        return;
    std::copy(w.begin(), w.end(), m.begin() + long(_bank * kWindowBytes));
}

void Vga::loadWindow() {
    const std::span<uint8_t> w = window();
    const std::span<uint8_t> m = cardMemory();
    if (_kind != Kind::kBanked || w.empty() || m.empty() || uint64_t(_bank + 1) * kWindowBytes > m.size())
        return;
    std::copy_n(m.begin() + long(_bank * kWindowBytes), kWindowBytes, w.begin());
}

void Vga::setTiming(const Timing &timing) {
    _timing = timing;
    _timingFrom = _scheduler.now();
    scheduleFrame();
}

uint64_t Vga::dots() const {
    const uint64_t cycles = _scheduler.now() - _timingFrom;
    return cycles / kClockRate * _timing.pixelClock + cycles % kClockRate * _timing.pixelClock / kClockRate;
}

void Vga::scheduleFrame() {
    if (_frameEvent)
        _scheduler.cancel(*_frameEvent);
    _frameEvent.reset();
    if (!_timing.pixelClock)
        return;
    const uint64_t frame = uint64_t(_timing.horizontalTotal) * _timing.verticalTotal;
    const uint64_t retrace = uint64_t(_timing.retraceStart) * _timing.horizontalTotal;
    const uint64_t now = dots();
    uint64_t next = now - now % frame + retrace;
    if (next <= now)
        next += frame;
    // The first cycle at or past that dot.
    const uint64_t cycles = next / _timing.pixelClock * kClockRate +
                            (next % _timing.pixelClock * kClockRate + _timing.pixelClock - 1) / _timing.pixelClock;
    _frameEvent = _scheduler.schedule(_timingFrom + cycles, [this](uint64_t) { frameDue(); });
}

void Vga::frameDue() {
    ++_frames;
    if (onFrame)
        onFrame();
    scheduleFrame();
}

double Vga::refreshRate() const {
    return _timing.pixelClock ? double(_timing.pixelClock) / (double(_timing.horizontalTotal) * _timing.verticalTotal)
                              : 0;
}

void Vga::setMode(uint8_t mode, bool keep) {
    flushWindow();
    const ModeRegisters &r = registersOf(mode);
    _crtc = r.crtc;
    _sequencer = r.sequencer;
    _graphics = r.graphics;
    _attribute = r.attribute;
    _misc = r.misc;
    _attributeIndex = 0x20;
    _attributeData = false;
    _pelMask = 0xff;
    _bank = 0;
    _start = 0;
    _startHigh = 0;
    _bits = 8;
    _width = 0;
    _height = 0;
    const bool sixteen = mode == 0x0d || mode == 0x0e || mode == 0x10 || mode == 0x11 || mode == 0x12;
    _kind = mode == 0x13             ? Kind::kChained
            : sixteen                ? Kind::kPlanar
            : mode <= 3 || mode == 7 ? Kind::kText
            : mode >= 4 && mode <= 6 ? Kind::kCga
                                     : Kind::kOther;
    if (_kind == Kind::kText || _kind == Kind::kCga || sixteen)
        for (uint8_t i = 0; i < 64; ++i)
            _dac[i] = mode == 0x0d || mode == 0x0e || _kind == Kind::kCga ? colour200(i) : egaColour(i, mode == 7);
    if (_kind == Kind::kText)
        loadFont(0, cp437Font(16), 16);
    if (!keep)
        clear();
    updatePlanar();
    setTiming(timingOf(_crtc, _misc, _sequencer[1]));
}

Vga::Kind Vga::kind() const {
    return _kind == Kind::kChained && !(_sequencer[4] & 0x08) ? Kind::kUnchained : _kind;
}

// Chain 4 puts byte A in plane A & 3, at A with its low bits clear, as
// the CRTC's doubleword mode reads it back *(inferred)*: so the window's
// bytes move to the planes when a program turns chain 4 off, and back
// when it turns it on.
void Vga::updatePlanar() {
    const bool planar = (_graphics[6] & 0x01) && !(_sequencer[4] & 0x08) && (_graphics[6] >> 2 & 3) <= 1 &&
                        _kind != Kind::kBanked && _kind != Kind::kLinear;
    if (planar == _planar)
        return;
    _planar = planar;
    if (const std::span<uint8_t> w = window(); !w.empty())
        for (uint32_t a = 0; a < kWindowBytes; ++a) {
            uint8_t &p = _planes[(a & 3) * kPlaneBytes + (a & ~3u)];
            if (planar)
                p = w[a];
            else
                w[a] = p;
        }
    if (onPlanar)
        onPlanar(planar);
}

// The graphics controller's reads and writes, as IBM's reference has
// them *(published)*: a read loads the four latches; read mode 0 gives
// the read map's byte, 1 the colour compare's. A write's data, by the
// write mode, goes through the logical operation with the latches and
// the bit mask to each plane the map mask enables.
uint8_t Vga::planarLoad(uint32_t offset) {
    offset &= kPlaneBytes - 1;
    for (size_t p = 0; p < 4; ++p)
        _latch[p] = _planes[p * kPlaneBytes + offset];
    if (!(_graphics[5] & 0x08))
        return _latch[_graphics[4] & 3];
    // Each bit is 1 where every plane the don't-care enables equals its colour compare bit.
    uint8_t same = 0xff;
    for (size_t p = 0; p < 4; ++p)
        if (_graphics[7] >> p & 1)
            same &= uint8_t(~(_latch[p] ^ ((_graphics[2] >> p & 1) ? 0xff : 0x00)));
    return same;
}

void Vga::planarStore(uint32_t offset, uint8_t value) {
    offset &= kPlaneBytes - 1;
    const int mode = _graphics[5] & 3;
    const int turn = _graphics[3] & 7;
    const auto rotated = uint8_t(turn ? (value >> turn | value << (8 - turn)) : value);
    const uint8_t mask = mode == 3 ? uint8_t(_graphics[8] & rotated) : _graphics[8];
    for (size_t p = 0; p < 4; ++p) {
        if (!(_sequencer[2] >> p & 1))
            continue;
        uint8_t &to = _planes[p * kPlaneBytes + offset];
        const uint8_t latch = _latch[p];
        if (mode == 1) {
            to = latch;
            continue;
        }
        const uint8_t fill = (_graphics[0] >> p & 1) ? 0xff : 0x00;
        uint8_t d = mode == 0   ? ((_graphics[1] >> p & 1) ? fill : rotated)
                    : mode == 2 ? uint8_t((value >> p & 1) ? 0xff : 0x00)
                                : fill;
        switch (_graphics[3] >> 3 & 3) {
        case 1:
            d &= latch;
            break;
        case 2:
            d |= latch;
            break;
        case 3:
            d ^= latch;
            break;
        default:
            break;
        }
        to = uint8_t((d & mask) | (latch & ~mask));
    }
}

void Vga::loadFont(int first, std::span<const uint8_t> glyphs, int height) {
    if (height <= 0 || height > 32)
        return;
    for (size_t i = 0; i < glyphs.size() / size_t(height) && first + int(i) < 256; ++i) {
        uint8_t *cell = _font.data() + size_t(first + int(i)) * 32;
        std::fill_n(cell, 32, 0);
        std::copy_n(glyphs.begin() + long(i * size_t(height)), height, cell);
    }
}

void Vga::setVbeMode(int width, int height, int bits, bool linear, bool keep) {
    flushWindow();
    setMode(0x13, true); // the VGA's registers for a 256-colour mode underneath
    _kind = linear ? Kind::kLinear : Kind::kBanked;
    _width = width;
    _height = height;
    _bits = bits;
    _scanLine = uint32_t(width) * uint32_t((bits + 7) / 8);
    if (!keep)
        clear();
    updatePlanar();
    loadWindow();
    setTiming(height <= 400   ? timingOf(_crtc, _misc, _sequencer[1])
              : height <= 480 ? kTiming480
              : height <= 600 ? kTiming600
              : height <= 768 ? kTiming768
                              : kTiming1024);
}

bool Vga::setBank(uint32_t bank) {
    if (_kind != Kind::kBanked || uint64_t(bank + 1) * kWindowBytes > _settings.memoryBytes)
        return false;
    flushWindow();
    _bank = bank;
    loadWindow();
    return true;
}

void Vga::setScanLine(uint32_t bytes) {
    _scanLine = bytes;
}

void Vga::setDisplayStart(uint32_t x, uint32_t y) {
    _start = uint32_t(uint64_t(y) * _scanLine + uint64_t(x) * uint32_t((_bits + 7) / 8));
}

uint32_t Vga::displayX() const {
    return _scanLine ? _start % _scanLine / uint32_t((_bits + 7) / 8) : 0;
}

uint32_t Vga::displayY() const {
    return _scanLine ? _start / _scanLine : 0;
}

// VBE's protected-mode display start writes the start as the CRTC takes
// it, in 4 bytes, through 0Ch, 0Dh and Reluva's own 19h for the bits past
// them *(published)* for the unit.
void Vga::startFromCrtc() {
    _start = (uint32_t(_startHigh) << 16 | uint32_t(_crtc[0x0c]) << 8 | _crtc[0x0d]) * 4;
}

// 15 bits: xRRRRRGG GGGBBBBB; 16: RRRRRGGG GGGBBBBB; 24: blue, green, red
// bytes *(published)*, each widened to 8 bits by repeating its top bits.
void Vga::directFrame(Frame &f, std::span<const uint8_t> memory) const {
    const uint32_t bytes = uint32_t((_bits + 7) / 8);
    f.direct.resize(size_t(_width) * size_t(_height) * 3);
    for (int y = 0; y < _height; ++y)
        for (int x = 0; x < _width; ++x) {
            const uint64_t at = uint64_t(_start) + uint64_t(y) * _scanLine + uint64_t(x) * bytes;
            uint8_t *out = f.direct.data() + (size_t(y) * size_t(_width) + size_t(x)) * 3;
            if (at + bytes > memory.size()) {
                out[0] = out[1] = out[2] = 0;
                continue;
            }
            const uint8_t *p = memory.data() + at;
            if (_bits == 24) {
                out[0] = p[2];
                out[1] = p[1];
                out[2] = p[0];
                continue;
            }
            const uint32_t v = uint32_t(p[0] | p[1] << 8);
            const bool six = _bits == 16; // green's
            const uint32_t red = six ? v >> 11 : (v >> 10) & 0x1f;
            const uint32_t green = six ? (v >> 5) & 0x3f : (v >> 5) & 0x1f;
            const uint32_t blue = v & 0x1f;
            out[0] = uint8_t(red << 3 | red >> 2);
            out[1] = six ? uint8_t(green << 2 | green >> 4) : uint8_t(green << 3 | green >> 2);
            out[2] = uint8_t(blue << 3 | blue >> 2);
        }
}

void Vga::setColour(uint8_t index, uint8_t red, uint8_t green, uint8_t blue) {
    _dac[index] = {uint8_t(red & 0x3f), uint8_t(green & 0x3f), uint8_t(blue & 0x3f)};
}

Vga::Frame Vga::frame() const {
    Frame f;
    for (size_t i = 0; i < 256; ++i)
        f.colours[i] = {eightBits(_dac[i][0]), eightBits(_dac[i][1]), eightBits(_dac[i][2])};
    // The screen off (the sequencer's bit 5), or the palette's address
    // source taken by the program (the attribute controller's bit 5
    // clear): it shows nothing *(published)*.
    if ((_sequencer[1] & 0x20) || !(_attributeIndex & 0x20))
        return f;
    if (_planar) {
        planarFrame(f);
    } else if (_kind == Kind::kChained) {
        const std::span<uint8_t> w = window();
        if (w.empty())
            return f;
        // Each character clock is 4 pixels of 256 colours, each line shown
        // (max scan line + 1) times, twice more with double scanning.
        const int scans = ((_crtc[9] & 0x1f) + 1) * ((_crtc[9] & 0x80) ? 2 : 1);
        const Timing t = timingOf(_crtc, _misc, _sequencer[1]);
        f.width = int((_crtc[1] + 1u) * 4);
        f.height = int(t.verticalDisplay) / scans;
        const bool dword = _crtc[0x14] & 0x40;
        const bool byteMode = _crtc[0x17] & 0x40;
        const uint32_t unit = dword ? 4 : byteMode ? 1 : 2; // the CRTC's address, in chain 4's bytes
        const uint32_t stride = _crtc[0x13] * 2u * unit;
        const uint32_t start = (uint32_t(_crtc[0x0c]) << 8 | _crtc[0x0d]) * unit;
        f.pixels.resize(size_t(f.width) * size_t(f.height));
        for (int y = 0; y < f.height; ++y)
            for (int x = 0; x < f.width; ++x)
                f.pixels[size_t(y * f.width + x)] =
                    w[(start + uint32_t(y) * stride + uint32_t(x)) & (kWindowBytes - 1)];
    } else if (_kind == Kind::kBanked || _kind == Kind::kLinear) {
        std::span<uint8_t> m = cardMemory();
        if (m.empty())
            return f;
        std::vector<uint8_t> banked;
        if (_kind == Kind::kBanked) { // the window's bank as the program has it now
            banked.assign(m.begin(), m.end());
            const std::span<uint8_t> w = window();
            if (!w.empty() && uint64_t(_bank + 1) * kWindowBytes <= banked.size())
                std::copy(w.begin(), w.end(), banked.begin() + long(_bank * kWindowBytes));
            m = banked;
        }
        f.width = _width;
        f.height = _height;
        if (_bits > 8) {
            directFrame(f, m);
            return f;
        }
        f.pixels.resize(size_t(_width) * size_t(_height));
        for (int y = 0; y < _height; ++y) {
            const uint64_t row = uint64_t(_start) + uint64_t(y) * _scanLine;
            for (int x = 0; x < _width; ++x) {
                const uint64_t at = row + uint64_t(x);
                f.pixels[size_t(y * _width + x)] = at < m.size() ? m[at] : 0;
            }
        }
    } else if (_kind == Kind::kText) {
        textFrame(f);
    } else if (_kind == Kind::kCga) {
        cgaFrame(f);
    } else {
        return f;
    }
    for (uint8_t &p : f.pixels)
        p &= _pelMask;
    return f;
}

// The attribute controller's palette: a 4-bit colour to the DAC's index.
uint8_t Vga::paletteIndex(int colour) const {
    const uint8_t select = _attribute[0x14];
    const uint8_t p = _attribute[size_t(colour & 0x0f)];
    // The palette's bits 4 and 5 from the colour select's 0 and 1 when the mode control's bit 7 says.
    const uint8_t low = (_attribute[0x10] & 0x80) ? uint8_t((p & 0x0f) | (select & 3) << 4) : uint8_t(p & 0x3f);
    return uint8_t(low | (select & 0x0c) << 4);
}

// A picture from the planes. Each character clock fetches a byte of each
// plane at the CRTC's address: in 256 colours (the attribute
// controller's bit 6) 4 pixels, one a plane, as Mode X has them; else 8,
// each pixel's 4 bits one from each plane, the most significant bit
// first, masked by the colour plane enable and through the palette (IBM's
// reference).
void Vga::planarFrame(Frame &f) const {
    const bool wide = _attribute[0x10] & 0x40;
    const int scans = ((_crtc[9] & 0x1f) + 1) * ((_crtc[9] & 0x80) ? 2 : 1);
    const Timing t = timingOf(_crtc, _misc, _sequencer[1]);
    const int perClock = wide ? 4 : 8;
    f.width = int((_crtc[1] + 1u) * uint32_t(perClock));
    f.height = int(t.verticalDisplay) / scans;
    const bool dword = _crtc[0x14] & 0x40;
    const bool byteMode = _crtc[0x17] & 0x40;
    const uint32_t unit = dword ? 4 : byteMode ? 1 : 2; // memory's bytes to the CRTC's address
    const uint32_t start = uint32_t(_crtc[0x0c]) << 8 | _crtc[0x0d];
    const uint32_t stride = _crtc[0x13] * 2u;
    std::array<uint8_t, 16> palette{};
    for (int i = 0; i < 16; ++i)
        palette[size_t(i)] = paletteIndex(i & _attribute[0x12]);
    f.pixels.resize(size_t(f.width) * size_t(f.height));
    for (int y = 0; y < f.height; ++y)
        for (int x = 0; x < f.width; ++x) {
            const uint32_t at = ((start + uint32_t(y) * stride + uint32_t(x / perClock)) * unit) & (kPlaneBytes - 1);
            uint8_t v;
            if (wide) {
                v = _planes[size_t(x & 3) * kPlaneBytes + at];
            } else {
                const int bit = 7 - (x & 7);
                int c = 0;
                for (size_t p = 0; p < 4; ++p)
                    c |= (_planes[p * kPlaneBytes + at] >> bit & 1) << p;
                v = palette[size_t(c)];
            }
            f.pixels[size_t(y * f.width + x)] = v;
        }
}

// CGA's graphics from B8000h: the even lines in the first 8K, the odd in
// the next, 80 bytes a line from the CRTC's start (in words), the
// leftmost pixel in a byte's top bits; 2 bits a pixel, or 1 in mode 6,
// each through the attribute controller's palette (IBM's CGA and VGA
// references).
void Vga::cgaFrame(Frame &f) const {
    if (_memory.size() < 0xc0000)
        return;
    const bool wide = !(_graphics[5] & 0x20); // mode 6: no interleave of 2-bit pixels
    f.width = int((_crtc[1] + 1u) * 8);
    f.height = 200;
    const uint32_t start = (uint32_t(_crtc[0x0c]) << 8 | _crtc[0x0d]) * 2;
    const uint32_t stride = _crtc[0x13] * 2u;
    const uint8_t *memory = _memory.data() + 0xb8000;
    f.pixels.resize(size_t(f.width) * size_t(f.height));
    for (int y = 0; y < f.height; ++y) {
        const uint32_t row = (y & 1 ? 0x2000u : 0u) + ((start + uint32_t(y >> 1) * stride) & 0x1fff);
        for (int x = 0; x < f.width; ++x) {
            int c;
            if (wide) {
                c = memory[(row + uint32_t(x >> 3)) & 0x3fff] >> (7 - (x & 7)) & 1;
            } else {
                c = memory[(row + uint32_t(x >> 2)) & 0x3fff] >> (6 - 2 * (x & 3)) & 3;
            }
            f.pixels[size_t(y * f.width + x)] = paletteIndex(c & _attribute[0x12]);
        }
    }
}

// A text mode's picture: each character's dots from the font, in its
// attribute's colours through the attribute controller's palette, with
// the cursor, and the blink at the VGA's rates: the cursor's every 8
// frames, the characters' every 16 *(published)*.
void Vga::textFrame(Frame &f) const {
    const uint32_t base = (_graphics[6] >> 2 & 3) == 2 ? 0xb0000 : 0xb8000;
    if (_memory.size() < base + 0x8000)
        return;
    const int dotsWide = (_sequencer[1] & 1) ? 8 : 9;
    const int columns = _crtc[1] + 1;
    const int cell = (_crtc[9] & 0x1f) + 1;
    f.width = columns * dotsWide;
    f.height = int(timingOf(_crtc, _misc, _sequencer[1]).verticalDisplay);
    f.pixels.assign(size_t(f.width) * size_t(f.height), 0);
    const uint32_t start = uint32_t(_crtc[0x0c]) << 8 | _crtc[0x0d]; // in characters
    const uint32_t cursor = uint32_t(_crtc[0x0e]) << 8 | _crtc[0x0f];
    const uint32_t stride = _crtc[0x13] * 2u;
    const int cursorTop = _crtc[0x0a] & 0x1f;
    const int cursorBottom = _crtc[0x0b] & 0x1f;
    const bool cursorOn = !(_crtc[0x0a] & 0x20) && cursorTop <= cursorBottom && (_frames / 8) % 2 == 0;
    const bool blink = _attribute[0x10] & 0x08;
    const bool blinkHidden = (_frames / 16) % 2 == 1;
    const bool lineGraphics = _attribute[0x10] & 0x04;
    const auto colour = [&](int index) { return paletteIndex(index); };
    const uint8_t *text = _memory.data() + base;
    for (int row = 0; row * cell < f.height; ++row) {
        for (int column = 0; column < columns; ++column) {
            const uint32_t at = start + uint32_t(row) * stride + uint32_t(column);
            const uint8_t ch = text[(at * 2) & 0x7fff];
            const uint8_t attribute = text[(at * 2 + 1) & 0x7fff];
            const int back = blink ? (attribute >> 4) & 7 : attribute >> 4;
            const uint8_t backColour = colour(back);
            const uint8_t cursorColour = colour(attribute & 0x0f); // the cursor doesn't blink with its character
            const uint8_t foreColour = blink && (attribute & 0x80) && blinkHidden ? backColour : cursorColour;
            for (int y = 0; y < cell && row * cell + y < f.height; ++y) {
                const uint8_t bits = _font[size_t(ch) * 32 + size_t(y)];
                // The ninth dot: the eighth's again for the line characters, else the background.
                const bool ninth = lineGraphics && ch >= 0xc0 && ch <= 0xdf && (bits & 1);
                const bool cursorRow = cursorOn && at == cursor && y >= cursorTop && y <= cursorBottom;
                uint8_t *out = f.pixels.data() + size_t(row * cell + y) * size_t(f.width) + size_t(column * dotsWide);
                for (int x = 0; x < dotsWide; ++x) {
                    const bool on = x < 8 ? (bits & (0x80 >> x)) != 0 : ninth;
                    out[x] = cursorRow ? cursorColour : on ? foreColour : backColour;
                }
            }
        }
    }
}

uint8_t Vga::in(uint16_t port) {
    switch (port) {
    case 0x3c0:
        return _attributeIndex;
    case 0x3c1:
        return (_attributeIndex & 0x1f) < _attribute.size() ? _attribute[_attributeIndex & 0x1f] : 0;
    case 0x3c2: // input status 0: the monitor's sense, a colour one
        return 0x10;
    case 0x3c4:
        return _sequencerIndex;
    case 0x3c5:
        return _sequencerIndex < _sequencer.size() ? _sequencer[_sequencerIndex] : 0;
    case 0x3c6:
        return _pelMask;
    case 0x3c7: // the DAC's state: 0 after a write index, 3 after a read index
        return _reading ? 0x03 : 0x00;
    case 0x3c8:
        return _writeIndex;
    case 0x3c9: {
        const uint8_t v = _dac[_readIndex][_readPart];
        if (++_readPart == 3) {
            _readPart = 0;
            ++_readIndex;
        }
        return v;
    }
    case 0x3cc:
        return _misc;
    case 0x3ce:
        return _graphicsIndex;
    case 0x3cf:
        return _graphicsIndex < _graphics.size() ? _graphics[_graphicsIndex] : 0;
    case 0x3d4:
        return _crtcIndex;
    case 0x3d5:
        if (_crtcIndex == 0x19)
            return _startHigh;
        if (_crtcIndex == 0x1a)
            return uint8_t(_bank);
        return _crtcIndex < _crtc.size() ? _crtc[_crtcIndex] : 0;
    case 0x3da: { // input status 1: bit 3 the vertical retrace, bit 0 not displaying
        _attributeData = false;
        if (!_timing.pixelClock)
            return 0;
        const uint64_t at = dots();
        const uint64_t line = at / _timing.horizontalTotal % _timing.verticalTotal;
        const uint64_t dot = at % _timing.horizontalTotal;
        const bool retrace = line >= _timing.retraceStart && line < _timing.retraceEnd;
        const bool blank = dot >= _timing.horizontalDisplay || line >= _timing.verticalDisplay;
        return uint8_t((retrace ? 0x08 : 0) | (blank ? 0x01 : 0));
    }
    default:
        return 0xff;
    }
}

void Vga::out(uint16_t port, uint8_t value) {
    switch (port) {
    case 0x3c0:
        if (!_attributeData)
            _attributeIndex = value & 0x3f;
        else if ((_attributeIndex & 0x1f) < _attribute.size())
            _attribute[_attributeIndex & 0x1f] = value;
        _attributeData = !_attributeData;
        break;
    case 0x3c2:
        _misc = value;
        if (_kind == Kind::kChained || _kind == Kind::kText || _kind == Kind::kPlanar || _kind == Kind::kCga)
            setTiming(timingOf(_crtc, _misc, _sequencer[1]));
        break;
    case 0x3c4:
        _sequencerIndex = value;
        break;
    case 0x3c5:
        if (_sequencerIndex < _sequencer.size())
            _sequencer[_sequencerIndex] = value;
        updatePlanar();
        break;
    case 0x3c6:
        _pelMask = value;
        break;
    case 0x3c7:
        _readIndex = value;
        _readPart = 0;
        _reading = true;
        break;
    case 0x3c8:
        _writeIndex = value;
        _writePart = 0;
        _reading = false;
        break;
    case 0x3c9:
        _writing[_writePart] = value & 0x3f;
        if (++_writePart == 3) { // the colour changes when its third part comes
            _dac[_writeIndex] = _writing;
            _writePart = 0;
            ++_writeIndex;
        }
        break;
    case 0x3ce:
        _graphicsIndex = value;
        break;
    case 0x3cf:
        if (_graphicsIndex < _graphics.size())
            _graphics[_graphicsIndex] = value;
        updatePlanar();
        break;
    case 0x3d4:
        _crtcIndex = value;
        break;
    case 0x3d5:
        // Reluva's own registers in a VBE mode, for VBE's protected-mode
        // code: 19h the start's high bits, 1Ah the window's bank.
        if (_crtcIndex == 0x19 || _crtcIndex == 0x1a) {
            if (_kind != Kind::kBanked && _kind != Kind::kLinear)
                break;
            if (_crtcIndex == 0x1a) {
                setBank(value);
                break;
            }
            _startHigh = value;
            startFromCrtc();
            break;
        }
        if (_crtcIndex >= _crtc.size())
            break;
        // Registers 0-7 are locked while register 11h's bit 7 is set, but 7's line compare bit.
        if (_crtcIndex <= 7 && (_crtc[0x11] & 0x80)) {
            if (_crtcIndex == 7)
                _crtc[7] = uint8_t((_crtc[7] & ~0x10) | (value & 0x10));
            break;
        }
        _crtc[_crtcIndex] = value;
        if ((_kind == Kind::kBanked || _kind == Kind::kLinear) && (_crtcIndex == 0x0c || _crtcIndex == 0x0d))
            startFromCrtc();
        // The cursor and the start address (0Ah-0Fh) aren't the timing's: a text program moves them all the time.
        if ((_kind == Kind::kChained || _kind == Kind::kText || _kind == Kind::kPlanar || _kind == Kind::kCga) &&
            (_crtcIndex < 0x0a || _crtcIndex > 0x0f))
            setTiming(timingOf(_crtc, _misc, _sequencer[1]));
        break;
    default:
        break;
    }
}

// Its memory and the window at A0000h are the processor's, saved with it.
void Vga::sync(SavedState &s) {
    s.part("vga");
    s.io(_kind);
    s.io(_timing.pixelClock);
    s.io(_timing.horizontalTotal);
    s.io(_timing.horizontalDisplay);
    s.io(_timing.verticalTotal);
    s.io(_timing.verticalDisplay);
    s.io(_timing.retraceStart);
    s.io(_timing.retraceEnd);
    s.io(_timingFrom);
    Scheduler::Id id = _frameEvent.value_or(Scheduler::Id{});
    bool has = _frameEvent.has_value();
    s.io(has);
    _scheduler.sync(s, id, [this](uint64_t) { frameDue(); });
    if (s.isLoading())
        _frameEvent = has && _scheduler.waiting(id) ? std::optional<Scheduler::Id>(id) : std::nullopt;
    s.io(_frames);
    s.memory(_planes.data(), _planes.size());
    s.io(_latch);
    s.io(_planar);
    s.io(_font);
    s.io(_crtc);
    s.io(_sequencer);
    s.io(_graphics);
    s.io(_attribute);
    s.io(_crtcIndex);
    s.io(_sequencerIndex);
    s.io(_graphicsIndex);
    s.io(_attributeIndex);
    s.io(_attributeData);
    s.io(_misc);
    s.io(_dac);
    s.io(_writeIndex);
    s.io(_readIndex);
    s.io(_writePart);
    if (_writePart > 2)
        s.fail("a colour past the DAC's three");
    s.io(_readPart);
    if (_readPart > 2)
        s.fail("a colour past the DAC's three");
    s.io(_writing);
    s.io(_reading);
    s.io(_pelMask);
    s.io(_width);
    s.io(_height);
    s.io(_bits);
    s.io(_bank);
    s.io(_scanLine);
    s.io(_start);
    s.io(_startHigh);
}

} // namespace reluva::pc
