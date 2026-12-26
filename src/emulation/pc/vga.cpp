// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/pc/vga.h"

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
    const uint32_t clock = (misc >> 2 & 3) == 1 ? 28322000 : 25175000;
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
    _frameEvent = _scheduler.schedule(_timingFrom + cycles, [this](uint64_t) {
        ++_frames;
        if (onFrame)
            onFrame();
        scheduleFrame();
    });
}

double Vga::refreshRate() const {
    return _timing.pixelClock ? double(_timing.pixelClock) / (double(_timing.horizontalTotal) * _timing.verticalTotal)
                              : 0;
}

void Vga::setMode(uint8_t mode, bool keep) {
    flushWindow();
    const ModeRegisters &r = mode == 0x13 ? kMode13 : kMode3;
    _crtc = r.crtc;
    _sequencer = r.sequencer;
    _graphics = r.graphics;
    _attribute = r.attribute;
    _misc = r.misc;
    _attributeIndex = 0x20;
    _attributeData = false;
    _pelMask = 0xff;
    _bank = 0;
    _startX = 0;
    _startY = 0;
    _width = 0;
    _height = 0;
    _kind = mode == 0x13 ? Kind::kChained : mode <= 3 || mode == 7 ? Kind::kText : Kind::kOther;
    if (!keep)
        clear();
    setTiming(timingOf(_crtc, _misc, _sequencer[1]));
}

void Vga::setVbeMode(int width, int height, bool linear, bool keep) {
    flushWindow();
    setMode(0x13, true); // the VGA's registers for a 256-colour mode underneath
    _kind = linear ? Kind::kLinear : Kind::kBanked;
    _width = width;
    _height = height;
    _scanLine = uint32_t(width);
    if (!keep)
        clear();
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
    _startX = x;
    _startY = y;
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
    if (_kind == Kind::kChained && !(_sequencer[4] & 0x08))
        return f; // unchained: Mode X's planes, not drawn here
    if (_kind == Kind::kChained) {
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
        f.pixels.resize(size_t(_width) * size_t(_height));
        for (int y = 0; y < _height; ++y) {
            const uint64_t row = (uint64_t(_startY) + uint64_t(y)) * _scanLine + _startX;
            for (int x = 0; x < _width; ++x) {
                const uint64_t at = row + uint64_t(x);
                f.pixels[size_t(y * _width + x)] = at < m.size() ? m[at] : 0;
            }
        }
    } else {
        return f;
    }
    for (uint8_t &p : f.pixels)
        p &= _pelMask;
    return f;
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
        if (_kind == Kind::kChained || _kind == Kind::kText)
            setTiming(timingOf(_crtc, _misc, _sequencer[1]));
        break;
    case 0x3c4:
        _sequencerIndex = value;
        break;
    case 0x3c5:
        if (_sequencerIndex < _sequencer.size())
            _sequencer[_sequencerIndex] = value;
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
        break;
    case 0x3d4:
        _crtcIndex = value;
        break;
    case 0x3d5:
        if (_crtcIndex >= _crtc.size())
            break;
        // Registers 0-7 are locked while register 11h's bit 7 is set, but 7's line compare bit.
        if (_crtcIndex <= 7 && (_crtc[0x11] & 0x80)) {
            if (_crtcIndex == 7)
                _crtc[7] = uint8_t((_crtc[7] & ~0x10) | (value & 0x10));
            break;
        }
        _crtc[_crtcIndex] = value;
        if (_kind == Kind::kChained || _kind == Kind::kText)
            setTiming(timingOf(_crtc, _misc, _sequencer[1]));
        break;
    default:
        break;
    }
}

} // namespace reluva::pc
