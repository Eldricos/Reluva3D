// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/dos/bios.h"

#include "emulation/pc/cp437_font.h"

#include <algorithm>
#include <cstring>
#include <utility>
#include <array>
#include <cctype>
#include <span>
#include <string>
#include <vector>

namespace reluva::dos {

namespace {

using Cpu = x86::Cpu;

// The BIOS data area's fields, by their linear address.
constexpr uint32_t kEquipment = 0x410;
constexpr uint32_t kMemorySize = 0x413; // KiB below 640K
constexpr uint32_t kShiftFlags = 0x417;
constexpr uint32_t kShiftPressed = 0x418;
constexpr uint32_t kKeyHead = 0x41a;
constexpr uint32_t kKeyTail = 0x41c;
constexpr uint32_t kVideoMode = 0x449;
constexpr uint32_t kColumns = 0x44a;
constexpr uint32_t kPageSize = 0x44c;
constexpr uint32_t kPageStart = 0x44e;
constexpr uint32_t kCursor = 0x450; // a word for each of 8 pages: row high, column low
constexpr uint32_t kCursorShape = 0x460;
constexpr uint32_t kActivePage = 0x462;
constexpr uint32_t kCrtPort = 0x463;
constexpr uint32_t kTicks = 0x46c;
constexpr uint32_t kMidnight = 0x470;
constexpr uint32_t kKeyStart = 0x480;
constexpr uint32_t kKeyEnd = 0x482;
constexpr uint32_t kRows = 0x484; // less one
constexpr uint32_t kCharHeight = 0x485;
constexpr uint16_t kBufferStart = 0x1e; // the keyboard's buffer, as offsets from 400h
constexpr uint16_t kBufferEnd = 0x3e;
// The fonts in the ROM, in segment F000h, past the DPMI host's stubs:
// 8 by 16, 8 by 14, 8 by 8 (its second half for 1Fh), and an empty list
// for the alternate 9-dot ones.
constexpr uint16_t kFont16 = 0xa000;
constexpr uint16_t kFont14 = 0xb000;
constexpr uint16_t kFont8 = 0xc000;
constexpr uint16_t kNoAlternates = 0xd000;
constexpr uint32_t kTicksPerDay = 0x1800b0; // the timer's 18.2 a second

// Shift flags (417h).
constexpr uint8_t kRightShift = 0x01;
constexpr uint8_t kLeftShift = 0x02;
constexpr uint8_t kCtrl = 0x04;
constexpr uint8_t kAlt = 0x08;
constexpr uint8_t kScrollLock = 0x10;
constexpr uint8_t kNumLock = 0x20;
constexpr uint8_t kCapsLock = 0x40;
constexpr uint8_t kInsert = 0x80;

// Set 1's scancodes 00h-39h on a US keyboard, and with Shift held.
constexpr std::string_view kPlain = std::string_view("\0\x1b"
                                                     "1234567890-=\b\tqwertyuiop[]\r\0asdfghjkl;'`\0\\zxcvbnm,./\0*\0 ",
                                                     0x3a);
constexpr std::string_view kShifted =
    std::string_view("\0\x1b"
                     "!@#$%^&*()_+\b\tQWERTYUIOP{}\r\0ASDFGHJKL:\"~\0|ZXCVBNM<>?\0*\0 ",
                     0x3a);
// The keypad's 47h-53h with Num Lock: its digits.
constexpr std::string_view kKeypad = "789-456+1230.";

uint8_t peek8(Caller &cpu, uint32_t at) {
    return at < cpu.memory().size() ? cpu.memory()[at] : 0xff;
}

uint16_t peek16(Caller &cpu, uint32_t at) {
    return uint16_t(peek8(cpu, at) | peek8(cpu, at + 1) << 8);
}

void poke8(Caller &cpu, uint32_t at, uint8_t v) {
    if (at < cpu.memory().size())
        cpu.memory()[at] = v;
}

void poke16(Caller &cpu, uint32_t at, uint16_t v) {
    poke8(cpu, at, uint8_t(v));
    poke8(cpu, at + 1, uint8_t(v >> 8));
}

void poke32(Caller &cpu, uint32_t at, uint32_t v) {
    poke16(cpu, at, uint16_t(v));
    poke16(cpu, at + 2, uint16_t(v >> 16));
}

uint16_t low(Caller &cpu, int r) {
    return uint16_t(cpu.reg(r));
}

void setLow(Caller &cpu, int r, uint16_t v) {
    cpu.reg(r) = (cpu.reg(r) & 0xffff0000u) | v;
}

uint8_t high8(Caller &cpu, int r) {
    return uint8_t(cpu.reg(r) >> 8);
}

void setAl(Caller &cpu, uint8_t v) {
    cpu.reg(Cpu::EAX) = (cpu.reg(Cpu::EAX) & 0xffffff00u) | v;
}

void setAh(Caller &cpu, uint8_t v) {
    cpu.reg(Cpu::EAX) = (cpu.reg(Cpu::EAX) & 0xffff00ffu) | uint32_t(v) << 8;
}

void carry(Caller &cpu, bool set) {
    cpu.flags() = set ? cpu.flags() | Cpu::CF : cpu.flags() & ~Cpu::CF;
}

bool textMode(uint8_t mode) {
    return mode <= 3 || mode == 7;
}

uint8_t columnsOf(uint8_t mode) {
    if (mode == 8)
        return 20;
    return mode <= 1 || mode == 4 || mode == 5 || mode == 9 || mode == 0x0d || mode == 0x13 ? 40 : 80;
}

// 4F0Ah's table, in the ROM past the fonts: four offsets, an empty list
// of ports and memory (the VGA's own ports aren't listed), then the
// three functions' 32-bit code, each ending in a near return
// *(published)*. The code writes the VGA's registers, Reluva's own CRTC
// 19h and 1Ah among them, so it runs wherever a program copies it.
constexpr uint16_t kVbeProtected = 0xe000;
constexpr std::array<uint8_t, 17> kVbeSetWindow = {
    0x50, 0x52,             // push eax, edx
    0x66, 0xba, 0xd4, 0x03, // mov dx, 3D4h
    0xb0, 0x1a, 0xee,       // the bank's register
    0x42,                   // inc edx
    0x8a, 0x04, 0x24, 0xee, // the bank, DL, from the stack
    0x5a, 0x58, 0xc3,       // pop edx, eax; ret
};
// DX:CX: the start in 4 bytes, as the CRTC takes it *(published)*.
constexpr std::array<uint8_t, 33> kVbeSetStart = {
    0x50, 0x52,                                     // push eax, edx
    0x66, 0xba, 0xd4, 0x03,                         // mov dx, 3D4h
    0xb0, 0x0d, 0xee, 0x42, 0x88, 0xc8, 0xee, 0x4a, // 0Dh: CL
    0xb0, 0x0c, 0xee, 0x42, 0x88, 0xe8, 0xee, 0x4a, // 0Ch: CH
    0xb0, 0x19, 0xee, 0x42, 0x8a, 0x04, 0x24, 0xee, // 19h: DL, from the stack
    0x5a, 0x58, 0xc3,                               // pop edx, eax; ret
};
// CX entries from DX, from ES:EDI's blue, green, red and pad bytes.
constexpr std::array<uint8_t, 41> kVbeSetPalette = {
    0x50, 0x51, 0x52, 0x57,       // push eax, ecx, edx, edi
    0x0f, 0xb7, 0xc9,             // movzx ecx, cx
    0x88, 0xd0,                   // mov al, dl
    0x66, 0xba, 0xc8, 0x03, 0xee, // the first entry, to 3C8h
    0x42,                         // inc edx: 3C9h
    0xe3, 0x13,                   // jecxz the end
    0x26, 0x8a, 0x47, 0x02, 0xee, // red: es:[edi+2]
    0x26, 0x8a, 0x47, 0x01, 0xee, // green
    0x26, 0x8a, 0x07, 0xee,       // blue
    0x83, 0xc7, 0x04,             // add edi, 4
    0xe2, 0xed,                   // loop
    0x5f, 0x5a, 0x59, 0x58, 0xc3, // pop edi, edx, ecx, eax; ret
};

std::vector<uint8_t> vbeProtectedTable() {
    std::vector<uint8_t> t(8);
    const auto add = [&t](std::span<const uint8_t> code, size_t entry) {
        t[entry] = uint8_t(t.size());
        t[entry + 1] = uint8_t(t.size() >> 8);
        for (const uint8_t byte : code)
            t.push_back(byte);
    };
    t[6] = uint8_t(t.size());
    t.insert(t.end(), {0xff, 0xff, 0xff, 0xff}); // no ports, no memory
    add(kVbeSetWindow, 0);
    add(kVbeSetStart, 2);
    add(kVbeSetPalette, 4);
    return t;
}

} // namespace

uint8_t Bios::in(uint16_t port) {
    return _ports ? uint8_t(_ports->in(port, 1)) : 0xff;
}

void Bios::out(uint16_t port, uint8_t value) {
    if (_ports)
        _ports->out(port, value, 1);
}

uint8_t Bios::cmos(uint8_t index) {
    out(0x70, index);
    return in(0x71);
}

void Bios::setCmos(uint8_t index, uint8_t value) {
    out(0x70, index);
    out(0x71, value);
}

void Bios::start(Caller &cpu) const {
    // A floppy drive, a coprocessor, an 80-column colour display.
    poke16(cpu, kEquipment, 0x0023);
    poke16(cpu, kMemorySize, uint16_t(std::min<uint32_t>(_settings.memoryKiB, 640)));
    poke8(cpu, kShiftFlags, 0);
    poke8(cpu, kShiftPressed, 0);
    poke16(cpu, kKeyHead, kBufferStart);
    poke16(cpu, kKeyTail, kBufferStart);
    poke16(cpu, kKeyStart, kBufferStart);
    poke16(cpu, kKeyEnd, kBufferEnd);
    poke8(cpu, kVideoMode, 3);
    poke16(cpu, kColumns, 80);
    poke16(cpu, kPageSize, 0x1000);
    poke16(cpu, kPageStart, 0);
    for (uint32_t page = 0; page < 8; ++page)
        poke16(cpu, kCursor + page * 2, 0);
    poke16(cpu, kCursorShape, 0x0607);
    poke8(cpu, kActivePage, 0);
    poke16(cpu, kCrtPort, 0x3d4);
    poke8(cpu, kRows, 24);
    poke16(cpu, kCharHeight, 16);
    const pc::Cmos::DateTime &t = _settings.start;
    const uint64_t seconds = uint64_t(t.hour) * 3600 + uint64_t(t.minute) * 60 + uint64_t(t.second);
    poke32(cpu, kTicks, uint32_t(seconds * kTicksPerDay / 86400));
    poke8(cpu, kMidnight, 0);
    for (const auto &[offset, height] : {std::pair{kFont16, 16}, {kFont14, 14}, {kFont8, 8}}) {
        const std::span<const uint8_t> font = pc::cp437Font(height);
        const uint32_t at = 0xf0000u + offset;
        if (at + font.size() <= cpu.memory().size()) {
            std::copy(font.begin(), font.end(), cpu.memory().data() + at);
            cpu.noteWrite(at, uint32_t(font.size()));
        }
    }
    poke16(cpu, 0xf0000u + kNoAlternates, 0);
    const std::vector<uint8_t> table = vbeProtectedTable();
    for (size_t i = 0; i < table.size(); ++i)
        poke8(cpu, 0xf0000u + kVbeProtected + uint32_t(i), table[i]);
    // The screen as the start leaves it: blank, grey on black.
    for (uint32_t cell = 0; cell < (_tandy ? 0x2000u : 0x4000u); ++cell)
        poke16(cpu, textMemory(3) + cell * 2, 0x0720);
}

void Bios::write(Caller &cpu, std::string_view text) {
    for (const char c : text) {
        if (c == '\t') {
            const uint16_t at = peek16(cpu, kCursor + peek8(cpu, kActivePage) * 2u);
            for (int i = (at & 0xff) % 8; i < 8; ++i)
                teletype(cpu, ' ', false);
        } else {
            teletype(cpu, c, false);
        }
    }
    placeCursor(cpu);
}

// The attribute controller's register `index`, written and read through
// its flip-flop, the palette given back to the screen after.
void Bios::attribute(uint8_t index, uint8_t value) {
    in(0x3da);
    out(0x3c0, index);
    out(0x3c0, value);
    out(0x3c0, 0x20);
}

uint8_t Bios::attribute(uint8_t index) {
    in(0x3da);
    out(0x3c0, index);
    const uint8_t v = in(0x3c1);
    in(0x3da);
    out(0x3c0, 0x20);
    return v;
}

// 10h's 0Bh, as IBM's BIOS has it: BH 0, BL the background (in text
// modes the border, in mode 6 the foreground), its bit 4 the
// foreground's intensity in modes 4 and 5; BH 1, BL's bit 0 the palette, green, red and brown or cyan,
// magenta and white *(published)*. Colour 16 and up are the bright ones.
void Bios::cgaPalette(uint8_t mode, uint8_t bh, uint8_t bl) {
    const bool graphics = mode >= 4 && mode <= 6;
    if (bh == 0) {
        const auto colour = uint8_t((bl & 7) | (bl & 8 ? 0x10 : 0));
        if (!graphics) {
            attribute(0x11, colour);
            return;
        }
        if (mode == 6) { // the foreground, in 640 by 200
            attribute(1, colour);
            return;
        }
        attribute(0, colour);
        for (uint8_t i = 1; i < 4; ++i)
            attribute(i, uint8_t((attribute(i) & ~0x10) | (bl & 0x10)));
        return;
    }
    if (bh != 1 || mode == 6 || !graphics)
        return;
    const uint8_t bright = attribute(1) & 0x10;
    for (uint8_t i = 1; i < 4; ++i)
        attribute(i, uint8_t((i * 2 + (bl & 1)) | bright));
}

// Where text memory is: on the PCjr and the Tandy, the processor's page
// behind the window at B8000h, which the BIOS writes as memory.
uint32_t Bios::textMemory(uint8_t mode) const {
    if (_tandy)
        return _tandy->windowAddress(0);
    return mode == 7 ? 0xb0000 : 0xb8000;
}

// 10h's functions the PCjr's and Tandy's BIOS have of their own, or
// differently (the PCjr's technical reference) *(published)*: 05h's
// 80h-83h, the page register read and set, BH the page shown and BL the
// processor's; 0Bh as on CGA; 10h's 00h-02h, the gate array's palette
// registers and border; and none of the EGA's and VGA's 12h and 1Ah,
// which leave the registers as they were.
bool Bios::tandyVideo(Caller &cpu) {
    const uint16_t ax = low(cpu, Cpu::EAX);
    const auto al = uint8_t(ax);
    const uint8_t bh = high8(cpu, Cpu::EBX);
    const auto bl = uint8_t(cpu.reg(Cpu::EBX));
    switch (ax >> 8) {
    case 0x05:
        if (!(al & 0x80))
            return false;
        if (al == 0x80) {
            setLow(cpu, Cpu::EBX, uint16_t(_tandy->crtPage() << 8 | _tandy->cpuPage()));
            return true;
        }
        _tandy->setPages(al & 2 ? bh : _tandy->crtPage(), al & 1 ? bl : _tandy->cpuPage());
        return true;
    case 0x0b:
        _tandy->cgaPalette(bh, bl);
        return true;
    case 0x10: {
        const uint32_t table = cpu.base(Cpu::kEs) + (cpu.reg(Cpu::EDX) & (_real ? 0xffffu : 0xffffffffu));
        if (al == 0x00)
            _tandy->setPalette(bl, bh);
        else if (al == 0x01)
            _tandy->setBorder(bh);
        else if (al == 0x02)
            for (int i = 0; i < 17; ++i)
                if (i < 16)
                    _tandy->setPalette(i, peek8(cpu, table + uint32_t(i)));
                else
                    _tandy->setBorder(peek8(cpu, table + 16));
        else
            return false;
        return true;
    }
    case 0x12:
    case 0x1a:
        return true;
    default:
        return false;
    }
}

void Bios::crtc(uint8_t index, uint8_t value) {
    out(0x3d4, index);
    out(0x3d5, value);
}

// The CRTC's cursor at the active page's, as the BIOS keeps it in
// characters from the start of the text memory.
void Bios::placeCursor(Caller &cpu) {
    if ((!_vga && !_tandy) || !textMode(peek8(cpu, kVideoMode)))
        return;
    const uint8_t page = peek8(cpu, kActivePage);
    const uint16_t at = peek16(cpu, kCursor + page * 2u);
    const uint32_t cell = peek16(cpu, kPageStart) / 2u + (at >> 8) * uint32_t(peek16(cpu, kColumns)) + (at & 0xff);
    crtc(0x0e, uint8_t(cell >> 8));
    crtc(0x0f, uint8_t(cell));
}

// A cursor's lines as a program gives them, in a CGA's 8-line cell, made
// the font's: one that reaches line 4 or past is moved to the cell's
// bottom by as far as it was from line 7, as a VGA BIOS's emulation does
// *(guessed)*. Bit 5 hides it.
void Bios::setCursorShape(uint16_t shape) {
    if (!_vga && !_tandy)
        return;
    int top = shape >> 8 & 0x1f;
    int bottom = shape & 0x1f;
    out(0x3d4, 0x09);
    const int height = (in(0x3d5) & 0x1f) + 1;
    if (height > 8 && top <= 7 && bottom <= 7 && bottom >= 4) {
        if (top >= 4)
            top = height - 2 - (bottom - top);
        bottom = height - 2;
    }
    crtc(0x0a, uint8_t((shape >> 8 & 0x20) | top));
    crtc(0x0b, uint8_t(bottom));
}

void Bios::start(x86::Cpu &cpu) const {
    CpuCaller caller(cpu);
    start(caller);
}

void Bios::write(x86::Cpu &cpu, std::string_view text) {
    CpuCaller caller(cpu);
    write(caller, text);
}

bool Bios::interrupt(x86::Cpu &cpu, uint8_t vector) {
    CpuCaller caller(cpu, true);
    return serve(caller, vector, false);
}

bool Bios::realInterrupt(x86::Cpu &cpu, uint8_t vector) {
    CpuCaller caller(cpu);
    return serve(caller, vector, true);
}

bool Bios::serve(Caller &cpu, uint8_t vector, bool real) {
    const bool wasReal = std::exchange(_real, real);
    const bool done = serveVector(cpu, vector);
    _real = wasReal;
    return done;
}

bool Bios::serveVector(Caller &cpu, uint8_t vector) {
    if (isIrq(vector)) {
        irq(cpu, vector < kSlaveBase ? vector - kMasterBase : vector - kSlaveBase + 8);
        return true;
    }
    bool known = true;
    switch (vector) {
    case 0x10:
        known = video(cpu);
        break;
    case 0x11:
        setLow(cpu, Cpu::EAX, peek16(cpu, kEquipment));
        break;
    case 0x12:
        setLow(cpu, Cpu::EAX, peek16(cpu, kMemorySize));
        break;
    case 0x15:
        known = system(cpu);
        break;
    case 0x16:
        known = keyboard(cpu);
        break;
    case 0x1a:
        known = clock(cpu);
        break;
    case 0x33: // the mouse driver's reset: none is installed
        if (low(cpu, Cpu::EAX) == 0) {
            setLow(cpu, Cpu::EAX, 0);
            setLow(cpu, Cpu::EBX, 0);
        }
        break;
    default:
        return false;
    }
    if (!known && onUnsupported)
        onUnsupported(vector, low(cpu, Cpu::EAX));
    return true;
}

// The hardware's interrupts. IRQ 0 counts the day's ticks; IRQ 1 takes a
// key into the buffer; IRQ 8 reads the CMOS's register C, so it can ask
// again. Each sends its end of interrupt, the slave's too for 8-15; IRQ 7
// and 15 only if they're in service, as they may be spurious.
void Bios::irq(Caller &cpu, int line) {
    switch (line) {
    case 0:
        tick(cpu);
        break;
    case 1:
        key(cpu, in(0x60));
        break;
    case 8:
        (void)cmos(0x0c);
        break;
    default:
        break;
    }
    const uint16_t pic = line < 8 ? 0x20 : 0xa0;
    if ((line & 7) == 7) {
        out(pic, 0x0b); // read ISR
        if (!(in(pic) & 0x80))
            return;
    }
    if (line >= 8)
        out(0xa0, 0x20);
    out(0x20, 0x20);
}

void Bios::tick(Caller &cpu) const {
    uint32_t ticks = uint32_t(peek16(cpu, kTicks)) | uint32_t(peek16(cpu, kTicks + 2)) << 16;
    if (++ticks >= kTicksPerDay) {
        ticks = 0;
        poke8(cpu, kMidnight, 1);
    }
    poke32(cpu, kTicks, ticks);
}

bool Bios::pushKey(Caller &cpu, uint16_t key) {
    const uint16_t tail = peek16(cpu, kKeyTail);
    uint16_t next = uint16_t(tail + 2);
    if (next >= peek16(cpu, kKeyEnd))
        next = peek16(cpu, kKeyStart);
    if (next == peek16(cpu, kKeyHead))
        return false; // full: the key is lost
    poke16(cpu, 0x400 + tail, key);
    poke16(cpu, kKeyTail, next);
    return true;
}

// A set 1 scancode from the keyboard: Shift, Ctrl and Alt and the locks
// kept in 417h and 418h, a key's ASCII code and scancode into the buffer.
void Bios::key(Caller &cpu, uint8_t scancode) {
    if (scancode == 0xe0) {
        _extended = true;
        return;
    }
    const bool extended = _extended;
    _extended = false;
    const bool released = scancode & 0x80;
    const uint8_t code = scancode & 0x7f;
    uint8_t flags = peek8(cpu, kShiftFlags);
    uint8_t pressed = peek8(cpu, kShiftPressed);
    const auto hold = [&](uint8_t bit) { flags = released ? flags & ~bit : flags | bit; };
    const auto toggle = [&](uint8_t bit, uint8_t pressedBit) {
        if (!released && !(pressed & pressedBit))
            flags ^= bit;
        pressed = released ? pressed & ~pressedBit : pressed | pressedBit;
    };
    switch (code) {
    case 0x2a: // the keyboard's own shift around gray keys isn't a key
    case 0x36:
        if (!extended)
            hold(code == 0x2a ? kLeftShift : kRightShift);
        break;
    case 0x1d:
        hold(kCtrl);
        break;
    case 0x38:
        hold(kAlt);
        break;
    case 0x3a:
        toggle(kCapsLock, 0x40);
        break;
    case 0x45:
        toggle(kNumLock, 0x20);
        break;
    case 0x46:
        toggle(kScrollLock, 0x10);
        break;
    default:
        break;
    }
    if (code == 0x52 && (extended || !(flags & kNumLock)))
        toggle(kInsert, 0x80);
    poke8(cpu, kShiftFlags, flags);
    poke8(cpu, kShiftPressed, pressed);
    if (released || code == 0x1d || code == 0x2a || code == 0x36 || code == 0x38 || code == 0x3a || code == 0x45 ||
        code == 0x46)
        return;
    const bool shift = flags & (kLeftShift | kRightShift);
    uint8_t ascii = 0;
    if (extended && code >= 0x47 && code <= 0x53) {
        ascii = 0xe0; // the gray keys: 00h for 00h's callers, E0h for 10h's
    } else if (extended && code == 0x35) {
        ascii = '/';
    } else if (extended && code == 0x1c) {
        ascii = '\r';
    } else if (code >= 0x47 && code <= 0x53) {
        if (((flags & kNumLock) != 0) != shift)
            ascii = uint8_t(kKeypad[code - 0x47]);
    } else if (code < kPlain.size()) {
        ascii = uint8_t(shift ? kShifted[code] : kPlain[code]);
        if ((flags & kCapsLock) && ascii < 0x80 && std::isalpha(ascii))
            ascii ^= 0x20;
        if (flags & kCtrl)
            ascii = std::isalpha(ascii) ? uint8_t(ascii & 0x1f) : code == 0x1c ? uint8_t('\n') : uint8_t(0);
        if (flags & kAlt)
            ascii = 0;
    }
    // F11 and F12's own scancodes (85h, 86h) for 10h's callers *(published)*.
    const uint8_t scan = code == 0x57 ? 0x85 : code == 0x58 ? 0x86 : code;
    pushKey(cpu, uint16_t(scan << 8 | ascii));
}

bool Bios::nextKey(Caller &cpu, uint16_t &key, bool take) {
    const uint16_t head = peek16(cpu, kKeyHead);
    if (head == peek16(cpu, kKeyTail))
        return false;
    key = peek16(cpu, 0x400 + head);
    if ((key & 0xff) == 0xe0) // the enhanced keys' E0h, as 00h has them
        key &= 0xff00;
    if (take) {
        uint16_t next = uint16_t(head + 2);
        if (next >= peek16(cpu, kKeyEnd))
            next = peek16(cpu, kKeyStart);
        poke16(cpu, kKeyHead, next);
    }
    return true;
}

void Bios::flushKeys(Caller &cpu) {
    poke16(cpu, kKeyHead, peek16(cpu, kKeyTail));
}

bool Bios::keyboard(Caller &cpu) {
    const uint8_t ah = high8(cpu, Cpu::EAX);
    const bool enhanced = ah >= 0x10;
    const auto next = [&](uint16_t &key) {
        const uint16_t head = peek16(cpu, kKeyHead);
        if (head == peek16(cpu, kKeyTail))
            return false;
        key = peek16(cpu, 0x400 + head);
        if (!enhanced && (key & 0xff) == 0xe0)
            key &= 0xff00;
        return true;
    };
    switch (ah) {
    case 0x00:
    case 0x10: {
        uint16_t key = 0;
        if (!next(key)) {
            // Again until a key comes, interrupts on, as the BIOS waits with
            // STI; a call from protected mode through DPMI waits for none.
            if (!cpu.retry())
                setLow(cpu, Cpu::EAX, 0);
            return true;
        }
        uint16_t head = uint16_t(peek16(cpu, kKeyHead) + 2);
        if (head >= peek16(cpu, kKeyEnd))
            head = peek16(cpu, kKeyStart);
        poke16(cpu, kKeyHead, head);
        setLow(cpu, Cpu::EAX, key);
        return true;
    }
    case 0x01:
    case 0x11: {
        uint16_t key = 0;
        if (next(key)) {
            setLow(cpu, Cpu::EAX, key);
            cpu.flags() &= ~Cpu::ZF;
        } else {
            cpu.flags() |= Cpu::ZF;
        }
        return true;
    }
    case 0x02:
        setAl(cpu, peek8(cpu, kShiftFlags));
        return true;
    case 0x12:
        setAl(cpu, peek8(cpu, kShiftFlags));
        setAh(cpu, uint8_t((peek8(cpu, kShiftPressed) & 0xf3) | (peek8(cpu, kShiftFlags) & 0x0c)));
        return true;
    case 0x03: // the typematic rate: taken
        return true;
    case 0x05:
        setAl(cpu, pushKey(cpu, low(cpu, Cpu::ECX)) ? 0 : 1);
        return true;
    default:
        return false;
    }
}

bool Bios::clock(Caller &cpu) {
    const uint8_t ah = high8(cpu, Cpu::EAX);
    switch (ah) {
    case 0x00:
        setLow(cpu, Cpu::ECX, peek16(cpu, kTicks + 2));
        setLow(cpu, Cpu::EDX, peek16(cpu, kTicks));
        setAl(cpu, peek8(cpu, kMidnight));
        poke8(cpu, kMidnight, 0);
        return true;
    case 0x01:
        poke16(cpu, kTicks + 2, low(cpu, Cpu::ECX));
        poke16(cpu, kTicks, low(cpu, Cpu::EDX));
        poke8(cpu, kMidnight, 0);
        return true;
    case 0x02: // the CMOS clock's time, in BCD as the BIOS keeps it
        setLow(cpu, Cpu::ECX, uint16_t(cmos(4) << 8 | cmos(2)));
        setLow(cpu, Cpu::EDX, uint16_t(cmos(0) << 8));
        carry(cpu, false);
        return true;
    case 0x03:
        setCmos(4, high8(cpu, Cpu::ECX));
        setCmos(2, uint8_t(cpu.reg(Cpu::ECX)));
        setCmos(0, high8(cpu, Cpu::EDX));
        carry(cpu, false);
        return true;
    case 0x04:
        setLow(cpu, Cpu::ECX, uint16_t(cmos(0x32) << 8 | cmos(9)));
        setLow(cpu, Cpu::EDX, uint16_t(cmos(8) << 8 | cmos(7)));
        carry(cpu, false);
        return true;
    case 0x05:
        setCmos(0x32, high8(cpu, Cpu::ECX));
        setCmos(9, uint8_t(cpu.reg(Cpu::ECX)));
        setCmos(8, high8(cpu, Cpu::EDX));
        setCmos(7, uint8_t(cpu.reg(Cpu::EDX)));
        carry(cpu, false);
        return true;
    default:
        carry(cpu, true);
        return false;
    }
}

bool Bios::system(Caller &cpu) const {
    const uint16_t ax = low(cpu, Cpu::EAX);
    switch (ax >> 8) {
    case 0x88: { // extended memory in KiB, at most 64 MB less 1K
        const uint32_t extended = _settings.memoryKiB > 1024 ? _settings.memoryKiB - 1024 : 0;
        setLow(cpu, Cpu::EAX, uint16_t(std::min<uint32_t>(extended, 0xffff)));
        carry(cpu, false);
        return true;
    }
    case 0x86: // wait CX:DX microseconds: the time a program waits for is the machine's own
        carry(cpu, false);
        return true;
    case 0x87: { // CX words between the bases of the descriptors at ES:SI's 10h and 18h *(published)*
        const uint32_t table = cpu.base(Cpu::kEs) + (cpu.reg(Cpu::ESI) & (_real ? 0xffffu : 0xffffffffu));
        const auto base = [&](uint32_t at) {
            return uint32_t(peek16(cpu, at + 2)) | uint32_t(peek8(cpu, at + 4)) << 16 |
                   uint32_t(peek8(cpu, at + 7)) << 24;
        };
        const uint32_t from = base(table + 0x10);
        const uint32_t to = base(table + 0x18);
        const uint32_t bytes = uint32_t(low(cpu, Cpu::ECX)) * 2;
        const std::span<uint8_t> memory = cpu.memory();
        const bool fits =
            bytes <= 0x10000 && uint64_t(from) + bytes <= memory.size() && uint64_t(to) + bytes <= memory.size();
        if (fits) {
            std::memmove(memory.data() + to, memory.data() + from, bytes);
            cpu.noteWrite(to, bytes);
        }
        setAh(cpu, fits ? 0 : 0x02); // 02h: an exception, as a move past memory would take
        carry(cpu, !fits);
        return true;
    }
    case 0x4f: // the keyboard's intercept: the key is the BIOS's
        carry(cpu, true);
        return true;
    case 0x84: // the joysticks: DX 0 the buttons, as the port's bits; 1 the four axes
        if (!_gamePort)
            break;
        if (low(cpu, Cpu::EDX) == 0) {
            setAl(cpu, _gamePort->buttonBits());
        } else if (low(cpu, Cpu::EDX) == 1) {
            setLow(cpu, Cpu::EAX, _gamePort->biosReading(0));
            setLow(cpu, Cpu::EBX, _gamePort->biosReading(1));
            setLow(cpu, Cpu::ECX, _gamePort->biosReading(2));
            setLow(cpu, Cpu::EDX, _gamePort->biosReading(3));
        } else {
            break;
        }
        carry(cpu, false);
        return true;
    case 0x90: // a device busy, or done
    case 0x91:
        setAh(cpu, 0);
        carry(cpu, false);
        return true;
    case 0x24: // A20: always on, through the keyboard controller
        if (ax == 0x2400 || ax == 0x2401) {
            setAh(cpu, 0);
        } else if (ax == 0x2402) {
            setAh(cpu, 0);
            setAl(cpu, 1);
        } else if (ax == 0x2403) {
            setAh(cpu, 0);
            setLow(cpu, Cpu::EBX, 1);
        } else {
            break;
        }
        carry(cpu, false);
        return true;
    default:
        break;
    }
    // Not supported, as a BIOS says it of a function it hasn't (C0h, E801h, E820h and others).
    setAh(cpu, 0x86);
    carry(cpu, true);
    return false;
}

void Bios::textCell(Caller &cpu, uint8_t page, uint8_t row, uint8_t column, char c, uint8_t attribute,
                    bool keepAttribute) {
    const uint8_t mode = peek8(cpu, kVideoMode);
    const uint32_t base = textMemory(mode);
    const uint32_t at = base + page * uint32_t(peek16(cpu, kPageSize)) + (row * peek16(cpu, kColumns) + column) * 2u;
    poke8(cpu, at, uint8_t(c));
    if (!keepAttribute)
        poke8(cpu, at + 1, attribute);
}

void Bios::scroll(Caller &cpu, int lines, uint8_t attribute, uint8_t top, uint8_t left, uint8_t bottom, uint8_t right) {
    const uint8_t mode = peek8(cpu, kVideoMode);
    if (!textMode(mode))
        return;
    const uint32_t base = textMemory(mode) + peek8(cpu, kActivePage) * uint32_t(peek16(cpu, kPageSize));
    const uint32_t columns = peek16(cpu, kColumns);
    const int height = bottom - top + 1;
    const int n = lines < 0 ? -lines : lines;
    const auto cell = [&](int row, int column) { return base + (uint32_t(row) * columns + uint32_t(column)) * 2; };
    // Up, row by row from the top; down, from the bottom; 0 or a window's height or more blanks it.
    for (int i = 0; i < height; ++i) {
        const int row = lines >= 0 ? top + i : bottom - i;
        const int source = lines >= 0 ? row + n : row - n;
        const bool blank = n == 0 || n >= height || source < top || source > bottom;
        for (int column = left; column <= right; ++column) {
            if (blank) {
                poke8(cpu, cell(row, column), ' ');
                poke8(cpu, cell(row, column) + 1, attribute);
            } else {
                poke16(cpu, cell(row, column), peek16(cpu, cell(source, column)));
            }
        }
    }
}

void Bios::teletype(Caller &cpu, char c, bool tell) {
    const uint8_t page = peek8(cpu, kActivePage);
    const uint16_t at = peek16(cpu, kCursor + page * 2u);
    int row = at >> 8;
    int column = at & 0xff;
    const int columns = peek16(cpu, kColumns);
    const int rows = peek8(cpu, kRows) + 1;
    switch (c) {
    case '\r':
        column = 0;
        break;
    case '\n':
        ++row;
        break;
    case '\b':
        column = std::max(column - 1, 0);
        break;
    case '\a':
        break;
    default:
        if (textMode(peek8(cpu, kVideoMode)))
            textCell(cpu, page, uint8_t(row), uint8_t(column), c, 0x07, true);
        if (++column >= columns) {
            column = 0;
            ++row;
        }
        break;
    }
    if (row >= rows) {
        scroll(cpu, 1, 0x07, 0, 0, uint8_t(rows - 1), uint8_t(columns - 1));
        row = rows - 1;
    }
    poke16(cpu, kCursor + page * 2u, uint16_t(row << 8 | column));
    if (output && tell)
        output(std::string(1, c));
}

bool Bios::video(Caller &cpu) {
    const uint16_t ax = low(cpu, Cpu::EAX);
    const uint8_t al = uint8_t(ax);
    const uint32_t mask = _real ? 0xffffu : 0xffffffffu;
    const uint8_t page = high8(cpu, Cpu::EBX);
    // The PCjr's and Tandy's own, 05h's ordinary pages left to the rest.
    if (_tandy &&
        ((ax >> 8) == 0x05 || (ax >> 8) == 0x0b || (ax >> 8) == 0x10 || (ax >> 8) == 0x12 || (ax >> 8) == 0x1a)) {
        if (tandyVideo(cpu))
            return true;
        if ((ax >> 8) != 0x05)
            return false;
    }
    switch (ax >> 8) {
    case 0x00: { // set the mode: its bit 7 keeps the screen
        const uint8_t mode = al & 0x7f;
        poke8(cpu, kVideoMode, mode);
        poke16(cpu, kColumns, columnsOf(mode));
        poke16(cpu, kPageSize,
               mode == 0x13                ? 0
               : textMode(mode)            ? (columnsOf(mode) == 40 ? 0x800 : 0x1000)
               : mode == 9 || mode == 0x0a ? 0x8000
                                           : 0x4000);
        // Rows less one, and the character's height, by IBM's table of modes.
        poke8(cpu, kRows, mode == 0x11 || mode == 0x12 ? 29 : 24);
        poke8(cpu, kActivePage, 0);
        poke16(cpu, kPageStart, 0);
        for (uint32_t p = 0; p < 8; ++p)
            poke16(cpu, kCursor + p * 2, 0);
        // The Tandy's mode first: it chooses the page the text is cleared in.
        if (_tandy)
            _tandy->setMode(mode, al & 0x80);
        if (textMode(mode) && !(al & 0x80))
            scroll(cpu, 0, 0x07, 0, 0, 24, uint8_t(columnsOf(mode) - 1));
        poke16(cpu, kCharHeight,
               mode == 0x0f || mode == 0x10                                   ? 14
               : mode >= 0x0d && mode <= 0x13 && mode != 0x11 && mode != 0x12 ? 8
                                                                              : 16);
        poke16(cpu, kCursorShape, 0x0607);
        if (_vga)
            _vga->setMode(mode, al & 0x80);
        _vbeMode = 0;
        if (onSetMode)
            onSetMode(mode);
        // What a VGA BIOS gives back in AL *(published)*.
        setAl(cpu, mode <= 7 && mode != 6 ? 0x30 : mode == 6 ? 0x3f : 0x20);
        return true;
    }
    case 0x01:
        poke16(cpu, kCursorShape, low(cpu, Cpu::ECX));
        if (textMode(peek8(cpu, kVideoMode)))
            setCursorShape(low(cpu, Cpu::ECX));
        return true;
    case 0x02:
        poke16(cpu, kCursor + (page & 7) * 2u, low(cpu, Cpu::EDX));
        placeCursor(cpu);
        return true;
    case 0x03:
        setLow(cpu, Cpu::EDX, peek16(cpu, kCursor + (page & 7) * 2u));
        setLow(cpu, Cpu::ECX, peek16(cpu, kCursorShape));
        return true;
    case 0x05:
        poke8(cpu, kActivePage, al & 7);
        poke16(cpu, kPageStart, uint16_t((al & 7) * peek16(cpu, kPageSize)));
        if ((_vga || _tandy) && textMode(peek8(cpu, kVideoMode))) {
            crtc(0x0c, uint8_t(peek16(cpu, kPageStart) >> 9));
            crtc(0x0d, uint8_t(peek16(cpu, kPageStart) >> 1));
        }
        placeCursor(cpu);
        return true;
    case 0x06:
    case 0x07: {
        const uint16_t cx = low(cpu, Cpu::ECX);
        const uint16_t dx = low(cpu, Cpu::EDX);
        const int lines = (ax >> 8) == 6 ? al : -int(al);
        scroll(cpu, lines, page, uint8_t(cx >> 8), uint8_t(cx), uint8_t(dx >> 8), uint8_t(dx));
        return true;
    }
    case 0x08: { // the character and attribute at the cursor
        const uint16_t at = peek16(cpu, kCursor + (page & 7) * 2u);
        const uint8_t mode = peek8(cpu, kVideoMode);
        if (!textMode(mode))
            return false;
        const uint32_t cell = textMemory(mode) + (page & 7) * uint32_t(peek16(cpu, kPageSize)) +
                              ((at >> 8) * peek16(cpu, kColumns) + (at & 0xff)) * 2u;
        setLow(cpu, Cpu::EAX, peek16(cpu, cell));
        return true;
    }
    case 0x09: // a character CX times at the cursor, which stays
    case 0x0a: {
        const uint16_t at = peek16(cpu, kCursor + (page & 7) * 2u);
        const uint16_t count = low(cpu, Cpu::ECX);
        const int columns = peek16(cpu, kColumns);
        if (textMode(peek8(cpu, kVideoMode)))
            for (int i = 0; i < count; ++i) {
                const int cell = (at & 0xff) + i;
                textCell(cpu, page & 7, uint8_t((at >> 8) + cell / columns), uint8_t(cell % columns), char(al),
                         uint8_t(cpu.reg(Cpu::EBX)), (ax >> 8) == 0x0a);
            }
        if (output)
            output(std::string(count, char(al)));
        return true;
    }
    case 0x0b: // CGA's palette, as a VGA BIOS keeps it in the attribute controller
        if (!_vga)
            return true;
        cgaPalette(peek8(cpu, kVideoMode), high8(cpu, Cpu::EBX), uint8_t(cpu.reg(Cpu::EBX)));
        return true;
    case 0x0e:
        teletype(cpu, char(al));
        placeCursor(cpu);
        return true;
    case 0x0f:
        setAl(cpu, peek8(cpu, kVideoMode));
        setAh(cpu, uint8_t(peek16(cpu, kColumns)));
        cpu.reg(Cpu::EBX) = (cpu.reg(Cpu::EBX) & 0xffff00ffu) | uint32_t(peek8(cpu, kActivePage)) << 8;
        return true;
    case 0x10: { // the DAC's colours, through its ports
        const uint16_t bx = low(cpu, Cpu::EBX);
        const uint16_t cx = low(cpu, Cpu::ECX);
        const uint32_t table = cpu.base(Cpu::kEs) + (cpu.reg(Cpu::EDX) & mask);
        switch (al) {
        case 0x00: // the attribute controller's palette register BL, its overscan, all 17, the blink
            attribute(uint8_t(bx), high8(cpu, Cpu::EBX));
            return true;
        case 0x01:
            attribute(0x11, high8(cpu, Cpu::EBX));
            return true;
        case 0x02:
            for (uint8_t i = 0; i < 17; ++i)
                attribute(i == 16 ? 0x11 : i, peek8(cpu, table + i));
            return true;
        case 0x03:
            attribute(0x10, uint8_t((attribute(0x10) & ~0x08) | (bx & 1) << 3));
            return true;
        case 0x07:
            cpu.reg(Cpu::EBX) = (cpu.reg(Cpu::EBX) & 0xffff00ffu) | uint32_t(attribute(uint8_t(bx) & 0x1f)) << 8;
            return true;
        case 0x08:
            cpu.reg(Cpu::EBX) = (cpu.reg(Cpu::EBX) & 0xffff00ffu) | uint32_t(attribute(0x11)) << 8;
            return true;
        case 0x09:
            for (uint8_t i = 0; i < 17; ++i)
                poke8(cpu, table + i, attribute(i == 16 ? 0x11 : i));
            return true;
        case 0x10:
            out(0x3c8, uint8_t(bx));
            out(0x3c9, high8(cpu, Cpu::EDX));
            out(0x3c9, high8(cpu, Cpu::ECX));
            out(0x3c9, uint8_t(cx));
            return true;
        case 0x12:
            out(0x3c8, uint8_t(bx));
            for (uint32_t i = 0; i < uint32_t(cx) * 3; ++i)
                out(0x3c9, peek8(cpu, table + i));
            return true;
        case 0x15:
            out(0x3c7, uint8_t(bx));
            cpu.reg(Cpu::EDX) = (cpu.reg(Cpu::EDX) & 0xffff00ffu) | uint32_t(in(0x3c9)) << 8;
            cpu.reg(Cpu::ECX) = (cpu.reg(Cpu::ECX) & 0xffff00ffu) | uint32_t(in(0x3c9)) << 8;
            cpu.reg(Cpu::ECX) = (cpu.reg(Cpu::ECX) & 0xffffff00u) | in(0x3c9);
            return true;
        case 0x17:
            out(0x3c7, uint8_t(bx));
            for (uint32_t i = 0; i < uint32_t(cx) * 3; ++i)
                poke8(cpu, table + i, in(0x3c9));
            return true;
        default:
            return false;
        }
    }
    case 0x11:
        return fonts(cpu);
    case 0x12: // the EGA's information: colour, 256 KB
        if (uint8_t(cpu.reg(Cpu::EBX)) != 0x10)
            return false;
        setLow(cpu, Cpu::EBX, 0x0003);
        setLow(cpu, Cpu::ECX, 0x0009);
        return true;
    case 0x1a: // the display combination: a VGA with a colour display
        if (al != 0)
            return false;
        setAl(cpu, 0x1a);
        setLow(cpu, Cpu::EBX, 0x0008);
        return true;
    case 0x4f:
        return _vga ? vesa(cpu) : false; // with no VGA, AL isn't 4Fh: there's no VESA BIOS
    default:
        return false;
    }
}

// 10h's 11h: the text modes' fonts loaded, the program's or the ROM's,
// and with 10h-14h the screen's rows made the font's; 30h, where the
// ROM's fonts are.
bool Bios::fonts(Caller &cpu) {
    const uint8_t al = uint8_t(cpu.reg(Cpu::EAX));
    const uint8_t bh = high8(cpu, Cpu::EBX);
    if (al == 0x30) {
        // 0 and 1 are what vectors 1Fh and 43h point at, the graphics
        // modes' 8 by 8 fonts: here the ROM's, as the BIOS sets them.
        const uint16_t upper = uint16_t(kFont8 + 128 * 8);
        const uint16_t offset = bh == 0 || bh == 4   ? upper
                                : bh == 1 || bh == 3 ? kFont8
                                : bh == 2            ? kFont14
                                : bh == 6            ? kFont16
                                                     : kNoAlternates;
        const uint16_t segment = 0xf000;
        setLow(cpu, Cpu::ECX, peek16(cpu, kCharHeight));
        cpu.reg(Cpu::EDX) = (cpu.reg(Cpu::EDX) & 0xffffff00u) | peek8(cpu, kRows);
        if (_real)
            cpu.setSegment(Cpu::kEs, segment, uint32_t(segment) << 4);
        setLow(cpu, Cpu::EBP, offset);
        return true;
    }
    if (al == 0x03) // the blocks shown: only the first is drawn
        return true;
    const uint8_t kind = al & 0x0f;
    if (!_vga || (al & 0xe0) || (kind != 0 && kind != 1 && kind != 2 && kind != 4))
        return false;
    int height = kind == 1 ? 14 : kind == 2 ? 8 : 16;
    if (kind == 0) {
        height = bh;
        const uint32_t count = low(cpu, Cpu::ECX);
        const uint32_t table = cpu.base(Cpu::kEs) + (cpu.reg(Cpu::EBP) & (_real ? 0xffffu : 0xffffffffu));
        if (height == 0 || height > 32 || uint64_t(table) + uint64_t(count) * uint32_t(height) > cpu.memory().size())
            return true;
        _vga->loadFont(int(low(cpu, Cpu::EDX)),
                       std::span<const uint8_t>(cpu.memory().data() + table, size_t(count) * size_t(height)), height);
    } else {
        _vga->loadFont(0, pc::cp437Font(height), height);
    }
    if (al & 0x10) {
        // As many rows as fit the mode's 400 lines, the pages as long as
        // they make, and the cursor the font's.
        const int rows = 400 / height;
        out(0x3d4, 0x09);
        crtc(0x09, uint8_t((in(0x3d5) & 0xe0) | (height - 1)));
        poke8(cpu, kRows, uint8_t(rows - 1));
        poke16(cpu, kCharHeight, uint16_t(height));
        poke16(cpu, kPageSize, uint16_t((rows * peek16(cpu, kColumns) * 2 + 0xff) & ~0xff));
        crtc(0x0a, uint8_t(height > 8 ? height - 3 : height - 2));
        crtc(0x0b, uint8_t(height > 8 ? height - 2 : height - 1));
    }
    return true;
}

namespace {

struct VbeMode {
    uint16_t number;
    uint16_t width;
    uint16_t height;
    uint8_t bits; // a pixel's
    uint32_t bytes() const { return uint32_t(width) * height * ((bits + 7u) / 8u); }
};

// VESA's numbers for its 256-colour and direct-colour modes
// *(published)*; its 24-bit ones packed, 3 bytes a pixel *(guessed)*:
// VESA's numbers don't say, and cards differed.
constexpr std::array<VbeMode, 20> kVbeModes = {{
    {0x100, 640, 400, 8},   {0x101, 640, 480, 8},    {0x103, 800, 600, 8},    {0x105, 1024, 768, 8},
    {0x107, 1280, 1024, 8}, {0x10d, 320, 200, 15},   {0x10e, 320, 200, 16},   {0x10f, 320, 200, 24},
    {0x110, 640, 480, 15},  {0x111, 640, 480, 16},   {0x112, 640, 480, 24},   {0x113, 800, 600, 15},
    {0x114, 800, 600, 16},  {0x115, 800, 600, 24},   {0x116, 1024, 768, 15},  {0x117, 1024, 768, 16},
    {0x118, 1024, 768, 24}, {0x119, 1280, 1024, 15}, {0x11a, 1280, 1024, 16}, {0x11b, 1280, 1024, 24},
}};

constexpr uint16_t kVbeOk = 0x004f;
constexpr uint16_t kVbeFailed = 0x014f;
constexpr uint16_t kVbeNotInMode = 0x034f; // invalid in the mode set
constexpr uint16_t kVbeLinear = 0x4000;    // 4F02h's BX: the linear frame buffer
constexpr uint16_t kVbeKeep = 0x8000;      // and: keep the screen's memory
constexpr uint32_t kVbeInfoModes = 0x22;   // where 4F00h puts its mode list in the caller's block
constexpr uint32_t kVbeInfoStrings = 0xe0; // and its strings, in the block's first 256 bytes
constexpr std::string_view kVbeOem = "Reluva VGA";

// A real-mode far pointer to `linear`, below 1 MB: its segment, then offset.
uint32_t farPointer(uint32_t linear) {
    return (linear >> 4) << 16 | (linear & 0xf);
}

const VbeMode *findMode(uint16_t number, uint32_t memory) {
    for (const VbeMode &m : kVbeModes)
        if (m.number == number && m.bytes() <= memory)
            return &m;
    return nullptr;
}

} // namespace

// VBE 2.0's functions *(published)*: AX gives 004Fh, or 01h failed or
// 03h not in this mode in AH.
bool Bios::vesa(Caller &cpu) {
    const uint16_t ax = low(cpu, Cpu::EAX);
    const uint16_t bx = low(cpu, Cpu::EBX);
    const uint16_t cx = low(cpu, Cpu::ECX);
    const uint16_t dx = low(cpu, Cpu::EDX);
    const uint32_t mask = _real ? 0xffffu : 0xffffffffu;
    const uint32_t block = cpu.base(Cpu::kEs) + (cpu.reg(Cpu::EDI) & mask);
    const uint32_t memory = _vga->memoryBytes();
    const VbeMode *mode = nullptr;
    for (const VbeMode &m : kVbeModes)
        if ((_vbeMode & 0x1ff) == m.number)
            mode = &m;
    uint16_t status = kVbeOk;
    switch (uint8_t(ax)) {
    case 0x00: { // the card's information
        const bool two = peek8(cpu, block) == 'V' && peek8(cpu, block + 1) == 'B' && peek8(cpu, block + 2) == 'E' &&
                         peek8(cpu, block + 3) == '2';
        for (uint32_t i = 0; i < (two ? 512u : 256u); ++i)
            poke8(cpu, block + i, 0);
        for (uint32_t i = 0; i < 4; ++i)
            poke8(cpu, block + i, uint8_t("VESA"[i]));
        poke16(cpu, block + 4, 0x0200);
        // The list and the strings in the caller's block, so they're
        // where a program can read them from real mode and from
        // protected mode alike *(inferred)*.
        uint32_t at = block + kVbeInfoModes;
        for (const VbeMode &m : kVbeModes)
            if (m.bytes() <= memory) {
                poke16(cpu, at, m.number);
                at += 2;
            }
        poke16(cpu, at, 0xffff);
        for (size_t i = 0; i < kVbeOem.size(); ++i)
            poke8(cpu, block + kVbeInfoStrings + uint32_t(i), uint8_t(kVbeOem[i]));
        const uint32_t oem = farPointer(block + kVbeInfoStrings);
        poke32(cpu, block + 0x06, oem);
        poke32(cpu, block + 0x0a, 0); // capabilities: a fixed 6-bit DAC, VGA's registers
        poke32(cpu, block + 0x0e, farPointer(block + kVbeInfoModes));
        poke16(cpu, block + 0x12, uint16_t(memory >> 16));
        if (two) {
            poke16(cpu, block + 0x14, 0x0100);
            poke32(cpu, block + 0x16, oem);
            poke32(cpu, block + 0x1a, oem);
            poke32(cpu, block + 0x1e, oem);
        }
        break;
    }
    case 0x01: { // a mode's information
        const VbeMode *m = findMode(cx & 0x1ff, memory);
        if (!m) {
            status = kVbeFailed;
            break;
        }
        for (uint32_t i = 0; i < 256; ++i)
            poke8(cpu, block + i, 0);
        // Supported, with its information, colour, graphics, not VGA's
        // registers, banked and linear.
        poke16(cpu, block + 0x00, 0x00bb);
        poke8(cpu, block + 0x02, 0x07); // window A: there, readable, writable
        poke16(cpu, block + 0x04, 64);  // its granularity and size in KB
        poke16(cpu, block + 0x06, 64);
        poke16(cpu, block + 0x08, 0xa000);
        poke16(cpu, block + 0x10, uint16_t(m->bytes() / m->height));
        poke16(cpu, block + 0x12, m->width);
        poke16(cpu, block + 0x14, m->height);
        poke8(cpu, block + 0x16, 8);
        poke8(cpu, block + 0x17, 16);
        poke8(cpu, block + 0x18, 1);
        poke8(cpu, block + 0x19, m->bits);
        poke8(cpu, block + 0x1a, 1);
        poke8(cpu, block + 0x1b, m->bits == 8 ? 4 : 6); // packed pixels, or direct colour
        poke8(cpu, block + 0x1d, uint8_t(std::min<uint32_t>(memory / m->bytes() - 1, 255)));
        poke8(cpu, block + 0x1e, 1);
        if (m->bits > 8) { // the colours' sizes and places, from bit 0: blue, green, red
            const uint8_t green = m->bits == 16 ? 6 : m->bits == 15 ? 5 : 8;
            const uint8_t blue = m->bits == 24 ? 8 : 5;
            poke8(cpu, block + 0x1f, blue);
            poke8(cpu, block + 0x20, uint8_t(blue + green));
            poke8(cpu, block + 0x21, green);
            poke8(cpu, block + 0x22, blue);
            poke8(cpu, block + 0x23, blue);
            poke8(cpu, block + 0x24, 0);
            poke8(cpu, block + 0x25, m->bits == 15 ? 1 : 0);
            poke8(cpu, block + 0x26, m->bits == 15 ? 15 : 0);
        }
        poke32(cpu, block + 0x28, _vga->linearAddress());
        break;
    }
    case 0x02: { // set a mode
        const uint16_t number = bx & 0x1ff;
        if (number < 0x100) { // a BIOS mode
            setLow(cpu, Cpu::EAX, uint16_t(number | (bx & kVbeKeep ? 0x80 : 0)));
            video(cpu);
            break;
        }
        const VbeMode *m = findMode(number, memory);
        if (!m) {
            status = kVbeFailed;
            break;
        }
        _vga->setVbeMode(m->width, m->height, m->bits, bx & kVbeLinear, bx & kVbeKeep);
        _vbeMode = bx & (0x1ff | kVbeLinear);
        poke8(cpu, kVideoMode, 0x13); // the data area's for programs that look: a 256-colour mode
        break;
    }
    case 0x03:
        setLow(cpu, Cpu::EBX, _vbeMode ? _vbeMode : peek8(cpu, kVideoMode));
        break;
    case 0x05: { // the bank at the window
        if (!mode || (_vbeMode & kVbeLinear)) {
            status = kVbeNotInMode;
            break;
        }
        if (uint8_t(bx) != 0) { // window B: there's none
            status = kVbeFailed;
            break;
        }
        if ((bx >> 8) == 1)
            setLow(cpu, Cpu::EDX, uint16_t(_vga->bank()));
        else if ((bx >> 8) != 0 || !_vga->setBank(dx))
            status = kVbeFailed;
        break;
    }
    case 0x06: { // the line's length
        if (!mode) {
            status = kVbeNotInMode;
            break;
        }
        // 00h sets the line in pixels and 02h in bytes; BX gives bytes
        // and CX pixels *(published)*.
        const uint8_t what = uint8_t(bx);
        const uint32_t pixel = (mode->bits + 7u) / 8u;
        if (what == 0x00 || what == 0x02) {
            const uint32_t bytes = what == 0x00 ? uint32_t(cx) * pixel : cx;
            if (bytes < uint32_t(mode->width) * pixel || bytes * mode->height > memory) {
                status = kVbeFailed;
                break;
            }
            _vga->setScanLine(bytes);
        } else if (what == 0x03) {
            const uint32_t most = std::min<uint32_t>(memory / mode->height, 0xffff);
            setLow(cpu, Cpu::EBX, uint16_t(most));
            setLow(cpu, Cpu::ECX, uint16_t(most / pixel));
            break;
        } else if (what != 0x01) {
            status = kVbeFailed;
            break;
        }
        const uint32_t line = _vga->scanLine();
        setLow(cpu, Cpu::EBX, uint16_t(line));
        setLow(cpu, Cpu::ECX, uint16_t(line / pixel));
        setLow(cpu, Cpu::EDX, uint16_t(std::min<uint32_t>(memory / line, 0xffff)));
        break;
    }
    case 0x07: { // the first pixel shown
        if (!mode) {
            status = kVbeNotInMode;
            break;
        }
        const uint8_t what = uint8_t(bx);
        if (what == 0x00 || what == 0x80) // 80h waits for the retrace: the picture is taken at it anyway
            _vga->setDisplayStart(cx, dx);
        else if (what == 0x01) {
            setLow(cpu, Cpu::EBX, 0);
            setLow(cpu, Cpu::ECX, uint16_t(_vga->displayX()));
            setLow(cpu, Cpu::EDX, uint16_t(_vga->displayY()));
        } else
            status = kVbeFailed;
        break;
    }
    case 0x08: // the DAC's width: 6 bits, as capabilities' bit 0 says it's fixed
        if (uint8_t(bx) > 1) {
            status = kVbeFailed;
            break;
        }
        if (uint8_t(bx) == 0 && (bx >> 8) != 6)
            status = kVbeFailed;
        cpu.reg(Cpu::EBX) = (cpu.reg(Cpu::EBX) & 0xffff00ffu) | 0x0600u;
        break;
    case 0x09: { // the palette, as blue, green, red and a pad byte an entry
        const uint8_t what = uint8_t(bx);
        if ((what != 0x00 && what != 0x01 && what != 0x80) || uint32_t(dx) + cx > 256) {
            status = kVbeFailed;
            break;
        }
        for (uint32_t i = 0; i < cx; ++i) {
            const uint32_t entry = block + i * 4;
            const uint8_t index = uint8_t(dx + i);
            if (what == 0x01) {
                out(0x3c7, index);
                const uint8_t red = in(0x3c9);
                const uint8_t green = in(0x3c9);
                poke8(cpu, entry + 0, in(0x3c9));
                poke8(cpu, entry + 1, green);
                poke8(cpu, entry + 2, red);
                poke8(cpu, entry + 3, 0);
            } else {
                out(0x3c8, index);
                out(0x3c9, peek8(cpu, entry + 2));
                out(0x3c9, peek8(cpu, entry + 1));
                out(0x3c9, peek8(cpu, entry + 0));
            }
        }
        break;
    }
    case 0x0a: // the protected-mode table: in the ROM, a real-mode pointer
        if (uint8_t(bx) != 0) {
            status = kVbeFailed;
            break;
        }
        // From protected mode ES is the caller's, as for 11h's 30h: a
        // program asks through DPMI's real-mode call *(inferred)*.
        if (_real)
            cpu.setSegment(Cpu::kEs, 0xf000, 0xf0000);
        setLow(cpu, Cpu::EDI, kVbeProtected);
        setLow(cpu, Cpu::ECX, uint16_t(vbeProtectedTable().size()));
        break;
    default: // 4F04h's state and the rest
        status = kVbeFailed;
        if (onUnsupported)
            onUnsupported(0x10, ax);
        break;
    }
    setLow(cpu, Cpu::EAX, status);
    return true;
}

void Bios::sync(SavedState &s) {
    s.part("bios");
    s.io(_vbeMode);
    s.io(_extended);
}

} // namespace reluva::dos
