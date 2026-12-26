// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/dos/bios.h"

#include <algorithm>
#include <cctype>
#include <string>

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

uint8_t peek8(Cpu &cpu, uint32_t at) {
    return at < cpu.memory().size() ? cpu.memory()[at] : 0xff;
}

uint16_t peek16(Cpu &cpu, uint32_t at) {
    return uint16_t(peek8(cpu, at) | peek8(cpu, at + 1) << 8);
}

void poke8(Cpu &cpu, uint32_t at, uint8_t v) {
    if (at < cpu.memory().size())
        cpu.memory()[at] = v;
}

void poke16(Cpu &cpu, uint32_t at, uint16_t v) {
    poke8(cpu, at, uint8_t(v));
    poke8(cpu, at + 1, uint8_t(v >> 8));
}

void poke32(Cpu &cpu, uint32_t at, uint32_t v) {
    poke16(cpu, at, uint16_t(v));
    poke16(cpu, at + 2, uint16_t(v >> 16));
}

uint16_t low(Cpu &cpu, int r) {
    return uint16_t(cpu.reg[r]);
}

void setLow(Cpu &cpu, int r, uint16_t v) {
    cpu.reg[r] = (cpu.reg[r] & 0xffff0000u) | v;
}

uint8_t high8(Cpu &cpu, int r) {
    return uint8_t(cpu.reg[r] >> 8);
}

void setAl(Cpu &cpu, uint8_t v) {
    cpu.reg[Cpu::EAX] = (cpu.reg[Cpu::EAX] & 0xffffff00u) | v;
}

void setAh(Cpu &cpu, uint8_t v) {
    cpu.reg[Cpu::EAX] = (cpu.reg[Cpu::EAX] & 0xffff00ffu) | uint32_t(v) << 8;
}

void carry(Cpu &cpu, bool set) {
    cpu.eflags = set ? cpu.eflags | Cpu::CF : cpu.eflags & ~Cpu::CF;
}

bool textMode(uint8_t mode) {
    return mode <= 3 || mode == 7;
}

uint8_t columnsOf(uint8_t mode) {
    return mode <= 1 || mode == 4 || mode == 5 || mode == 0x0d || mode == 0x13 ? 40 : 80;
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

void Bios::start(Cpu &cpu) const {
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
}

bool Bios::realInterrupt(Cpu &cpu, uint8_t vector) {
    _real = true;
    const bool done = interrupt(cpu, vector);
    _real = false;
    return done;
}

bool Bios::interrupt(Cpu &cpu, uint8_t vector) {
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
void Bios::irq(Cpu &cpu, int line) {
    switch (line) {
    case 0: {
        uint32_t ticks = uint32_t(peek16(cpu, kTicks)) | uint32_t(peek16(cpu, kTicks + 2)) << 16;
        if (++ticks >= kTicksPerDay) {
            ticks = 0;
            poke8(cpu, kMidnight, 1);
        }
        poke32(cpu, kTicks, ticks);
        break;
    }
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

bool Bios::pushKey(Cpu &cpu, uint16_t key) {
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
void Bios::key(Cpu &cpu, uint8_t scancode) {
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

bool Bios::keyboard(Cpu &cpu) {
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
            if (_real) { // nothing waits in a call from protected mode
                setLow(cpu, Cpu::EAX, 0);
                return true;
            }
            // Again until a key comes, interrupts on, as the BIOS waits with STI.
            cpu.eip -= 2;
            cpu.eflags |= Cpu::IF;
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
            cpu.eflags &= ~Cpu::ZF;
        } else {
            cpu.eflags |= Cpu::ZF;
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

bool Bios::clock(Cpu &cpu) {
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
        setCmos(2, uint8_t(cpu.reg[Cpu::ECX]));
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
        setCmos(9, uint8_t(cpu.reg[Cpu::ECX]));
        setCmos(8, high8(cpu, Cpu::EDX));
        setCmos(7, uint8_t(cpu.reg[Cpu::EDX]));
        carry(cpu, false);
        return true;
    default:
        carry(cpu, true);
        return false;
    }
}

bool Bios::system(Cpu &cpu) const {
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
    case 0x4f: // the keyboard's intercept: the key is the BIOS's
        carry(cpu, true);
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

void Bios::textCell(Cpu &cpu, uint8_t page, uint8_t row, uint8_t column, char c, uint8_t attribute,
                    bool keepAttribute) {
    const uint8_t mode = peek8(cpu, kVideoMode);
    const uint32_t base = mode == 7 ? 0xb0000 : 0xb8000;
    const uint32_t at = base + page * uint32_t(peek16(cpu, kPageSize)) + (row * peek16(cpu, kColumns) + column) * 2u;
    poke8(cpu, at, uint8_t(c));
    if (!keepAttribute)
        poke8(cpu, at + 1, attribute);
}

void Bios::scroll(Cpu &cpu, int lines, uint8_t attribute, uint8_t top, uint8_t left, uint8_t bottom, uint8_t right) {
    const uint8_t mode = peek8(cpu, kVideoMode);
    if (!textMode(mode))
        return;
    const uint32_t base = (mode == 7 ? 0xb0000 : 0xb8000) + peek8(cpu, kActivePage) * uint32_t(peek16(cpu, kPageSize));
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

void Bios::teletype(Cpu &cpu, char c) {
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
    if (output)
        output(std::string(1, c));
}

bool Bios::video(Cpu &cpu) {
    const uint16_t ax = low(cpu, Cpu::EAX);
    const uint8_t al = uint8_t(ax);
    const uint32_t mask = _real ? 0xffffu : 0xffffffffu;
    const uint8_t page = high8(cpu, Cpu::EBX);
    switch (ax >> 8) {
    case 0x00: { // set the mode: its bit 7 keeps the screen
        const uint8_t mode = al & 0x7f;
        poke8(cpu, kVideoMode, mode);
        poke16(cpu, kColumns, columnsOf(mode));
        poke16(cpu, kPageSize, mode == 0x13 ? 0 : textMode(mode) ? (columnsOf(mode) == 40 ? 0x800 : 0x1000) : 0x4000);
        poke8(cpu, kRows, 24);
        poke8(cpu, kActivePage, 0);
        poke16(cpu, kPageStart, 0);
        for (uint32_t p = 0; p < 8; ++p)
            poke16(cpu, kCursor + p * 2, 0);
        if (textMode(mode) && !(al & 0x80))
            scroll(cpu, 0, 0x07, 0, 0, 24, uint8_t(columnsOf(mode) - 1));
        if (onSetMode)
            onSetMode(mode);
        // What a VGA BIOS gives back in AL *(published)*.
        setAl(cpu, mode <= 7 && mode != 6 ? 0x30 : mode == 6 ? 0x3f : 0x20);
        return true;
    }
    case 0x01:
        poke16(cpu, kCursorShape, low(cpu, Cpu::ECX));
        return true;
    case 0x02:
        poke16(cpu, kCursor + (page & 7) * 2u, low(cpu, Cpu::EDX));
        return true;
    case 0x03:
        setLow(cpu, Cpu::EDX, peek16(cpu, kCursor + (page & 7) * 2u));
        setLow(cpu, Cpu::ECX, peek16(cpu, kCursorShape));
        return true;
    case 0x05:
        poke8(cpu, kActivePage, al & 7);
        poke16(cpu, kPageStart, uint16_t((al & 7) * peek16(cpu, kPageSize)));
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
        const uint32_t cell = (mode == 7 ? 0xb0000 : 0xb8000) + (page & 7) * uint32_t(peek16(cpu, kPageSize)) +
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
                         uint8_t(cpu.reg[Cpu::EBX]), (ax >> 8) == 0x0a);
            }
        if (output)
            output(std::string(count, char(al)));
        return true;
    }
    case 0x0e:
        teletype(cpu, char(al));
        return true;
    case 0x0f:
        setAl(cpu, peek8(cpu, kVideoMode));
        setAh(cpu, uint8_t(peek16(cpu, kColumns)));
        cpu.reg[Cpu::EBX] = (cpu.reg[Cpu::EBX] & 0xffff00ffu) | uint32_t(peek8(cpu, kActivePage)) << 8;
        return true;
    case 0x10: { // the DAC's colours, through its ports
        const uint16_t bx = low(cpu, Cpu::EBX);
        const uint16_t cx = low(cpu, Cpu::ECX);
        const uint32_t table = cpu.segmentBase(Cpu::kEs) + (cpu.reg[Cpu::EDX] & mask);
        switch (al) {
        case 0x00: // the attribute controller's: there's none to set
        case 0x01:
        case 0x02:
        case 0x03:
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
            cpu.reg[Cpu::EDX] = (cpu.reg[Cpu::EDX] & 0xffff00ffu) | uint32_t(in(0x3c9)) << 8;
            cpu.reg[Cpu::ECX] = (cpu.reg[Cpu::ECX] & 0xffff00ffu) | uint32_t(in(0x3c9)) << 8;
            cpu.reg[Cpu::ECX] = (cpu.reg[Cpu::ECX] & 0xffffff00u) | in(0x3c9);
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
    case 0x12: // the EGA's information: colour, 256 KB
        if (uint8_t(cpu.reg[Cpu::EBX]) != 0x10)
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
    default:
        return false; // VESA's 4Fh among them: AL isn't 4Fh, so there's no VESA BIOS
    }
}

} // namespace reluva::dos
