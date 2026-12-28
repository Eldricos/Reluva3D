// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/pc/tandy_video.h"

#include "emulation/pc/cp437_font.h"

#include <algorithm>

namespace reluva::pc {

namespace {

// The gate array's registers (the PCjr's technical reference) *(published)*.
constexpr size_t kModeControl1 = 0x00; // bit 0 high bandwidth, 1 graphics, 2 black and white, 3 video on, 4 16 colours
constexpr size_t kPaletteMask = 0x01;
constexpr size_t kBorder = 0x02;
constexpr size_t kModeControl2 =
    0x03; // the PCjr's: bit 1 blink, 3 two colours; the Tandy's: 3 640 by 200 in 4, 4 16 colours
constexpr size_t kPalette = 0x10;

constexpr uint32_t kFrameCycles = TandyVideo::kLineCycles * TandyVideo::kLines;
constexpr uint32_t kShownLines = 200;
// The vertical sync's lines *(guessed)*: a few past the bottom border.
constexpr uint32_t kRetraceFrom = 224;
constexpr uint32_t kRetraceTo = 228;
// The master clock is the 640-dot modes' dot clock: so many of a line's cycles are shown.
constexpr uint32_t kShownCycles = 640;

// CGA's 16 colours, from the four bits IRGB: two thirds for each of red,
// green and blue, a third more with intensity, and colour 6's green
// halved, brown (IBM's CGA reference) *(published)*.
std::array<uint8_t, 3> cgaColour(int i) {
    const auto part = [&](int bit) { return uint8_t((i >> bit & 1) * 0xaa + (i >> 3 & 1) * 0x55); };
    std::array<uint8_t, 3> c = {part(2), part(1), part(0)};
    if (i == 6)
        c[1] = 0x55;
    return c;
}

// Each mode's registers as the machine's BIOS sets them *(guessed)*: the
// PCjr's mode controls, the Tandy's 3D8h and mode control, the palette
// mask, and whether it takes 32K.
struct ModeRegisters {
    uint8_t pcjr1;
    uint8_t pcjr2;
    uint8_t tandySelect;
    uint8_t tandyControl;
    uint8_t mask;
    bool wide;
};

ModeRegisters registersOf(uint8_t mode) {
    switch (mode) {
    case 0: // 40 columns, black and white, then in colour
        return {0x0c, 0x02, 0x2c, 0x00, 0x0f, false};
    case 1:
        return {0x08, 0x02, 0x28, 0x00, 0x0f, false};
    case 2:
        return {0x0d, 0x02, 0x2d, 0x00, 0x0f, false};
    case 4:
        return {0x0a, 0x00, 0x0a, 0x00, 0x03, false};
    case 5:
        return {0x0e, 0x00, 0x0e, 0x00, 0x03, false};
    case 6:
        return {0x0b, 0x08, 0x1e, 0x00, 0x01, false};
    case 8:
        return {0x1a, 0x00, 0x1a, 0x10, 0x0f, false};
    case 9:
        return {0x1b, 0x00, 0x1b, 0x10, 0x0f, true};
    case 0x0a:
        return {0x0b, 0x00, 0x1b, 0x08, 0x03, true};
    default: // 3 and 7: 80 columns in colour
        return {0x09, 0x02, 0x29, 0x00, 0x0f, false};
    }
}

} // namespace

TandyVideo::TandyVideo(Scheduler &scheduler, const Settings &settings) : _scheduler(scheduler), _settings(settings) {
    for (int i = 0; i < 16; ++i)
        _gate[kPalette + size_t(i)] = uint8_t(i);
    _gate[kPaletteMask] = 0x0f;
    scheduleFrame();
}

void TandyVideo::map(PortBus &bus) {
    bus.map(0x3d4, 2, this);
    bus.map(0x3d8, 3, this);
    bus.map(0x3de, 2, this);
}

void TandyVideo::setMode(uint8_t mode, bool keep) {
    const ModeRegisters r = registersOf(mode);
    _gate[kModeControl1] = _settings.pcjr ? r.pcjr1 : 0x00;
    _gate[kModeControl2] = _settings.pcjr ? r.pcjr2 : r.tandyControl;
    _modeSelect = r.tandySelect;
    _gate[kPaletteMask] = r.mask;
    _gate[kBorder] = 0;
    // The CRTC's characters across and the cell, for text and the cursor.
    const bool forty = mode <= 1 || mode == 4 || mode == 5 || mode == 8 || mode == 9;
    _crtc = {};
    _crtc[1] = forty ? 40 : 80;
    _crtc[6] = 25;
    _crtc[9] = 7;
    _crtc[0x0a] = 6;
    _crtc[0x0b] = 7;
    _pages = r.wide ? 0xf6 : mode >= 4 ? 0x7f : 0x3f;
    for (int i = 0; i < 16; ++i)
        _gate[kPalette + size_t(i)] = uint8_t(i);
    // CGA's default colour select: palette 1, bright, in mode 4 and 5; white in mode 6.
    _colourSelect = mode == 6 ? 0x0f : 0x30;
    if (kind() == Kind::kFour || kind() == Kind::kTwo || kind() == Kind::kHigh4)
        colourSelect(_colourSelect);
    if (!keep && !_memory.empty()) {
        const uint32_t from = pageAddress(crtPage(), r.wide);
        const uint32_t bytes = r.wide ? 2 * kPageBytes : kPageBytes;
        if (uint64_t(from) + bytes <= _memory.size())
            std::fill_n(_memory.begin() + from, bytes, 0);
    }
}

bool TandyVideo::wide() const {
    return _pages & 0x80;
}

uint32_t TandyVideo::pageAddress(int page, bool wide) const {
    return _settings.pagesAt + uint32_t(wide ? page & 6 : page) * kPageBytes;
}

// In the 16K modes the window's second half is its first again *(guessed)*.
uint32_t TandyVideo::windowAddress(uint32_t offset) const {
    return pageAddress(cpuPage(), wide()) + (offset & (wide() ? 0x7fff : 0x3fff));
}

void TandyVideo::setPages(int crt, int cpu) {
    _pages = uint8_t((_pages & 0xc0) | (cpu & 7) << 3 | (crt & 7));
}

void TandyVideo::setPalette(int index, uint8_t colour) {
    _gate[kPalette + size_t(index & 15)] = colour & 0x0f;
}

// CGA's colour select, made the palette's: in 4 colours the background
// and the three of palette 0 or 1, intensity in bit 4; in 2, the
// foreground; in text, the border *(guessed)*. Mode 5, black and white,
// has cyan, red and white (IBM's CGA reference).
void TandyVideo::colourSelect(uint8_t value) {
    _colourSelect = value;
    const auto bright = uint8_t(value & 0x10 ? 0x08 : 0);
    switch (kind()) {
    case Kind::kFour:
    case Kind::kHigh4: {
        const bool mono = _settings.pcjr ? _gate[kModeControl1] & 0x04 : _modeSelect & 0x04;
        const std::array<uint8_t, 3> colours = mono           ? std::array<uint8_t, 3>{3, 4, 7}
                                               : value & 0x20 ? std::array<uint8_t, 3>{3, 5, 7}
                                                              : std::array<uint8_t, 3>{2, 4, 6};
        _gate[kPalette] = value & 0x0f;
        for (size_t i = 0; i < 3; ++i)
            _gate[kPalette + 1 + i] = uint8_t(colours[i] | bright);
        break;
    }
    case Kind::kTwo:
        _gate[kPalette] = 0;
        _gate[kPalette + 1] = value & 0x0f;
        break;
    default:
        _gate[kBorder] = value & 0x0f;
        break;
    }
}

void TandyVideo::cgaPalette(uint8_t bh, uint8_t bl) {
    if (bh == 0)
        colourSelect(uint8_t((_colourSelect & 0x20) | (bl & 0x1f)));
    else if (bh == 1)
        colourSelect(uint8_t((_colourSelect & 0x1f) | (bl & 1) << 5));
}

// The mode from the gate array's mode controls, the Tandy's 3D8h for
// what the PCjr has in its first *(inferred)*.
TandyVideo::Kind TandyVideo::kind() const {
    const uint8_t control = _gate[kModeControl2];
    const uint8_t mode = _settings.pcjr ? _gate[kModeControl1] : _modeSelect;
    if (!(mode & 0x02))
        return Kind::kText;
    const bool sixteen = _settings.pcjr ? mode & 0x10 : control & 0x10;
    if (sixteen)
        return mode & 0x01 ? Kind::kMedium16 : Kind::kLow16;
    if (_settings.pcjr)
        return control & 0x08 ? Kind::kTwo : mode & 0x01 ? Kind::kHigh4 : Kind::kFour;
    return control & 0x08 ? Kind::kHigh4 : mode & 0x10 ? Kind::kTwo : Kind::kFour;
}

void TandyVideo::scheduleFrame() {
    const uint64_t now = _scheduler.now();
    uint64_t next = now - now % kFrameCycles + uint64_t(kShownLines) * kLineCycles;
    if (next <= now)
        next += kFrameCycles;
    _frameEvent = _scheduler.schedule(next, [this](uint64_t) { frameDue(); });
}

void TandyVideo::frameDue() {
    ++_frames;
    if (onFrame)
        onFrame();
    scheduleFrame();
}

// Each pixel's colour through the palette, after the mask. The lines in
// banks of 8K: two in CGA's modes and 160 by 200, the line's number's low
// bit the bank; four in the 32K modes, its low two bits. The leftmost
// pixel is a byte's top bits; in 640 by 200 in 4 colours, each pair of
// bytes is 8 pixels, the first byte their low bits *(inferred)*.
Vga::Frame TandyVideo::frame() const {
    Vga::Frame f;
    for (int i = 0; i < 16; ++i)
        f.colours[size_t(i)] = cgaColour(i);
    const bool on = _settings.pcjr ? _gate[kModeControl1] & 0x08 : _modeSelect & 0x08;
    if (!on || _memory.empty())
        return f;
    const Kind k = kind();
    if (k == Kind::kText) {
        textFrame(f, pageAddress(crtPage(), false));
        return f;
    }
    const bool four = k == Kind::kMedium16 || k == Kind::kHigh4;
    const uint32_t base = pageAddress(crtPage(), four);
    if (uint64_t(base) + (four ? 2 : 1) * kPageBytes > _memory.size())
        return f;
    const uint8_t *page = _memory.data() + base;
    f.width = k == Kind::kLow16 ? 160 : k == Kind::kFour || k == Kind::kMedium16 ? 320 : 640;
    f.height = 200;
    const uint32_t stride = four ? 160 : 80;
    const uint8_t mask = _gate[kPaletteMask];
    f.pixels.resize(size_t(f.width) * size_t(f.height));
    for (int y = 0; y < f.height; ++y) {
        const uint8_t *row = page + (four ? uint32_t(y & 3) * 0x2000 + uint32_t(y >> 2) * stride
                                          : uint32_t(y & 1) * 0x2000 + uint32_t(y >> 1) * stride);
        for (int x = 0; x < f.width; ++x) {
            int c = 0;
            switch (k) {
            case Kind::kFour:
                c = row[x >> 2] >> (6 - 2 * (x & 3)) & 3;
                break;
            case Kind::kTwo:
                c = row[x >> 3] >> (7 - (x & 7)) & 1;
                break;
            case Kind::kHigh4: {
                const uint8_t *pair = row + (x >> 3) * 2;
                const int bit = 7 - (x & 7);
                c = (pair[0] >> bit & 1) | (pair[1] >> bit & 1) << 1;
                break;
            }
            default: // 16 colours, two pixels a byte
                c = row[x >> 1] >> (x & 1 ? 0 : 4) & 0x0f;
                break;
            }
            f.pixels[size_t(y * f.width + x)] = _gate[kPalette + size_t(c & mask)];
        }
    }
    return f;
}

// Text: a character and its attribute in each two bytes from the CRTC's
// start, 8 by 8 from the ROM's font, the attributes through the palette,
// with the cursor and the blink every 8 and 16 frames, as CGA's.
void TandyVideo::textFrame(Vga::Frame &f, uint32_t base) const {
    if (uint64_t(base) + kPageBytes > _memory.size())
        return;
    const std::span<const uint8_t> font = cp437Font(8);
    const int columns = _crtc[1] ? _crtc[1] : 80;
    const int cell = (_crtc[9] & 0x1f) + 1;
    f.width = columns * 8;
    f.height = 200;
    f.pixels.assign(size_t(f.width) * size_t(f.height), 0);
    const uint8_t *text = _memory.data() + base;
    const uint32_t start = uint32_t(_crtc[0x0c]) << 8 | _crtc[0x0d];
    const uint32_t cursor = uint32_t(_crtc[0x0e]) << 8 | _crtc[0x0f];
    const bool blink = _settings.pcjr ? _gate[kModeControl2] & 0x02 : _modeSelect & 0x20;
    const bool hidden = (_frames / 16) % 2 == 1;
    const bool cursorOn = !(_crtc[0x0a] & 0x20) && (_frames / 8) % 2 == 0;
    const uint8_t mask = _gate[kPaletteMask];
    for (int row = 0; row * cell < f.height; ++row)
        for (int column = 0; column < columns; ++column) {
            const uint32_t at = start + uint32_t(row * columns + column);
            const uint8_t ch = text[(at * 2) & 0x3fff];
            const uint8_t attribute = text[(at * 2 + 1) & 0x3fff];
            const uint8_t back = _gate[kPalette + size_t((blink ? attribute >> 4 & 7 : attribute >> 4) & mask)];
            const uint8_t fore = _gate[kPalette + size_t(attribute & 0x0f & mask)];
            const uint8_t shown = blink && (attribute & 0x80) && hidden ? back : fore;
            for (int y = 0; y < cell && row * cell + y < f.height; ++y) {
                const uint8_t bits = y < 8 ? font[size_t(ch) * 8 + size_t(y)] : 0;
                const bool cursorRow =
                    cursorOn && at == cursor && y >= (_crtc[0x0a] & 0x1f) && y <= (_crtc[0x0b] & 0x1f);
                uint8_t *out = f.pixels.data() + size_t(row * cell + y) * size_t(f.width) + size_t(column * 8);
                for (int x = 0; x < 8; ++x)
                    out[x] = cursorRow || (bits & (0x80 >> x)) ? (cursorRow ? fore : shown) : back;
            }
        }
}

uint8_t TandyVideo::in(uint16_t port) {
    switch (port) {
    case 0x3d5:
        return _crtcIndex < _crtc.size() ? _crtc[_crtcIndex] : 0xff;
    case 0x3da: { // the status: bit 0 not displaying, bit 3 the vertical retrace
        _gateData = false;
        const uint64_t at = _scheduler.now() % kFrameCycles;
        const uint64_t line = at / kLineCycles;
        const bool blank = line >= kShownLines || at % kLineCycles >= kShownCycles;
        const bool retrace = line >= kRetraceFrom && line < kRetraceTo;
        return uint8_t((blank ? 0x01 : 0) | (retrace ? 0x08 : 0));
    }
    case 0x3df:
        return _pages;
    default:
        return 0xff;
    }
}

void TandyVideo::out(uint16_t port, uint8_t value) {
    switch (port) {
    case 0x3d4:
        _crtcIndex = value;
        break;
    case 0x3d5:
        if (_crtcIndex < _crtc.size())
            _crtc[_crtcIndex] = value;
        break;
    case 0x3d8:
        if (!_settings.pcjr)
            _modeSelect = value;
        break;
    case 0x3d9:
        if (!_settings.pcjr)
            colourSelect(value);
        break;
    case 0x3da:
        if (_settings.pcjr && _gateData)
            _gate[_gateIndex & 0x1f] = value;
        else
            _gateIndex = value & 0x1f;
        if (_settings.pcjr)
            _gateData = !_gateData;
        break;
    case 0x3de:
        if (!_settings.pcjr)
            _gate[_gateIndex & 0x1f] = value;
        break;
    case 0x3df:
        _pages = value;
        break;
    default:
        break;
    }
}

void TandyVideo::sync(SavedState &s) {
    s.part("tandy video");
    Scheduler::Id id = _frameEvent.value_or(Scheduler::Id{});
    _scheduler.sync(s, id, [this](uint64_t) { frameDue(); });
    if (s.isLoading())
        _frameEvent = _scheduler.waiting(id) ? std::optional<Scheduler::Id>(id) : std::nullopt;
    s.io(_frames);
    s.io(_crtc);
    s.io(_crtcIndex);
    s.io(_gate);
    s.io(_gateIndex);
    s.io(_gateData);
    s.io(_modeSelect);
    s.io(_pages);
    s.io(_colourSelect);
}

} // namespace reluva::pc
