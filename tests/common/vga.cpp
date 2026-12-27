// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The VGA and VBE 2.0 (src/emulation/pc/vga.cpp, the BIOS's 10h): the
// card by its ports, as a program reaches it, and x86 code on the
// processor setting modes and colours by the BIOS, waiting for the
// retrace and drawing.
//
//   reluva-tests common.unit.vga

#include "emulation/dos/bios.h"
#include "emulation/dos/dpmi.h"
#include "emulation/dos/files.h"
#include "emulation/dos/interrupt21.h"
#include "emulation/pc/board.h"
#include "emulation/pc/cp437_font.h"
#include "emulation/pc/vga.h"
#include "emulation/x86/cpu.h"
#include "tests/support/test.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

using namespace reluva;

namespace {

using Cpu = x86::Cpu;
using dos::Dpmi;
using pc::kClockRate;
using pc::Vga;

constexpr uint32_t kCode = 0x200000;
constexpr uint32_t kData = 0x210000;
constexpr uint32_t kStack = 0x300000;
constexpr uint32_t kBlock = 0x50000; // a caller's block, below 1 MB
constexpr uint32_t kLinear = 0xe00000;

// The card alone, on its scheduler and some memory.
struct Card {
    pc::Scheduler scheduler;
    std::vector<uint8_t> memory = std::vector<uint8_t>(2u << 20);
    Vga vga{scheduler, Vga::Settings{0x100000, 1u << 20}};
    Card() {
        vga.attach(memory);
        vga.setMode(0x13);
    }
    // To `dots` of the mode's pixel clock from now.
    void advanceDots(uint64_t dots) { scheduler.advanceTo(scheduler.now() + dots * kClockRate / 25175000 + 1); }
    uint8_t pixel(const Vga::Frame &f, int x, int y) const { return f.pixels[size_t(y * f.width + x)]; }
};

void testDac() {
    Card c;
    c.vga.out(0x3c8, 10);
    for (const uint8_t v : {63, 32, 0, 1, 2, 3})
        c.vga.out(0x3c9, v);
    CHECK((c.vga.colour(10) == std::array<uint8_t, 3>{63, 32, 0}));
    CHECK((c.vga.colour(11) == std::array<uint8_t, 3>{1, 2, 3}));
    CHECK(c.vga.in(0x3c7) == 0x00 && c.vga.in(0x3c8) == 12);
    c.vga.out(0x3c8, 12); // a colour changes only with its third part
    c.vga.out(0x3c9, 5);
    c.vga.out(0x3c9, 5);
    CHECK((c.vga.colour(12) == std::array<uint8_t, 3>{42, 0, 21})); // the EGA's, as at the start
    c.vga.out(0x3c7, 10);
    CHECK(c.vga.in(0x3c7) == 0x03);
    std::vector<uint8_t> read;
    for (int i = 0; i < 6; ++i)
        read.push_back(c.vga.in(0x3c9));
    CHECK((read == std::vector<uint8_t>{63, 32, 0, 1, 2, 3}));
    c.vga.out(0x3c8, 13); // values past 6 bits keep their low 6
    for (const uint8_t v : {0xff, 0x40, 0x21})
        c.vga.out(0x3c9, v);
    CHECK((c.vga.colour(13) == std::array<uint8_t, 3>{63, 0, 33}));
    const Vga::Frame f = c.vga.frame();
    CHECK((f.colours[10] == std::array<uint8_t, 3>{255, 130, 0})); // 6 bits to 8, to full scale
}

void testMode13() {
    Card c;
    CHECK(c.vga.kind() == Vga::Kind::kChained);
    CHECK(std::fabs(c.vga.refreshRate() - 70.086) < 0.001);
    c.memory[0xa0000 + 320 * 10 + 20] = 5;
    c.memory[0xa0000 + 320 * 199 + 319] = 6;
    c.vga.setColour(5, 63, 0, 0);
    Vga::Frame f = c.vga.frame();
    CHECK(f.width == 320 && f.height == 200 && f.pixels.size() == 64000);
    CHECK(c.pixel(f, 20, 10) == 5 && c.pixel(f, 319, 199) == 6 && c.pixel(f, 0, 0) == 0);
    const std::vector<uint8_t> rgb = f.rgb();
    CHECK(rgb[size_t(320 * 10 + 20) * 3] == 255 && rgb[size_t(320 * 10 + 20) * 3 + 1] == 0);
    // The start address, in 4 pixels: a line on is 80.
    c.vga.out(0x3d4, 0x0c);
    c.vga.out(0x3d5, 0x00);
    c.vga.out(0x3d4, 0x0d);
    c.vga.out(0x3d5, 80);
    f = c.vga.frame();
    CHECK(c.pixel(f, 20, 9) == 5);
    // The PEL mask.
    c.vga.out(0x3c6, 0x04);
    CHECK(c.pixel(c.vga.frame(), 20, 9) == 4);
    c.vga.out(0x3c6, 0xff);
    // The screen off, by the sequencer's clocking mode.
    c.vga.out(0x3c4, 0x01);
    c.vga.out(0x3c5, 0x21);
    CHECK(c.vga.frame().pixels.empty());
    c.vga.out(0x3c5, 0x01);
    CHECK(!c.vga.frame().pixels.empty());
    // Chain 4 off: the bytes move to the planes, and the CRTC's doubleword
    // mode shows them as before, now from the planes.
    const std::vector<uint8_t> chained = c.vga.frame().pixels;
    c.vga.out(0x3c4, 0x04);
    c.vga.out(0x3c5, 0x06);
    CHECK(c.vga.kind() == Vga::Kind::kUnchained && c.vga.planar());
    CHECK(c.vga.plane(0)[320 * 10 + 20] == 5 && c.vga.frame().pixels == chained);
    c.vga.out(0x3c5, 0x0e);
    CHECK(!c.vga.planar() && c.vga.frame().pixels == chained);
    // The attribute controller's index without bit 5 blanks the screen;
    // reading 3DAh puts its flip-flop back to the index.
    c.vga.out(0x3c0, 0x11);
    CHECK(c.vga.frame().pixels.empty());
    c.vga.in(0x3da);
    c.vga.out(0x3c0, 0x20);
    CHECK(!c.vga.frame().pixels.empty());
    c.vga.out(0x3c0, 0x31); // data now: the index stays
    CHECK(!c.vga.frame().pixels.empty());
    // A text mode shows its characters, the others nothing; setting one clears memory.
    c.vga.setMode(3);
    CHECK(c.vga.kind() == Vga::Kind::kText && c.vga.frame().width == 720 && c.memory[0xa0000 + 3220] == 0);
    c.vga.setMode(0x11);
    CHECK(c.vga.kind() == Vga::Kind::kOther && c.vga.frame().pixels.empty());
}

void graphics(Card &c, uint8_t index, uint8_t value) {
    c.vga.out(0x3ce, index);
    c.vga.out(0x3cf, value);
}

void sequencer(Card &c, uint8_t index, uint8_t value) {
    c.vga.out(0x3c4, index);
    c.vga.out(0x3c5, value);
}

void crtc(Card &c, uint8_t index, uint8_t value) {
    c.vga.out(0x3d4, index);
    c.vga.out(0x3d5, value);
}

// The 16-colour modes: each pixel a bit of each plane, through the
// palette; the graphics controller's four write modes, set/reset, the
// bit mask, the logical operations and the latches, and its two read
// modes.
void testPlanar() {
    Card c;
    c.vga.setMode(0x12);
    CHECK(c.vga.kind() == Vga::Kind::kPlanar && c.vga.planar());
    CHECK(std::fabs(c.vga.refreshRate() - 25175000.0 / (800.0 * 525)) < 0.001);
    Vga::Frame f = c.vga.frame();
    CHECK(f.width == 640 && f.height == 480);
    // Write mode 0, every plane: the first pixel colour 15, the palette's 3Fh.
    c.vga.planarStore(0, 0x80);
    CHECK(c.vga.plane(3)[0] == 0x80 && c.pixel(c.vga.frame(), 0, 0) == 0x3f && c.pixel(c.vga.frame(), 1, 0) == 0);
    // Set/reset to red through the bit mask's second pixel, the rest the latches'.
    c.vga.planarLoad(0);
    graphics(c, 1, 0x0f);
    graphics(c, 0, 0x04);
    graphics(c, 8, 0x40);
    c.vga.planarStore(0, 0x00);
    f = c.vga.frame();
    CHECK(c.pixel(f, 0, 0) == 0x3f && c.pixel(f, 1, 0) == 0x04 && c.pixel(f, 2, 0) == 0);
    graphics(c, 1, 0x00);
    graphics(c, 8, 0xff);
    // Read mode 0 gives the read map's byte; 1 where the planes are the colour compare's.
    graphics(c, 4, 2);
    CHECK(c.vga.planarLoad(0) == 0xc0);
    graphics(c, 5, 0x08);
    graphics(c, 2, 0x04);
    graphics(c, 7, 0x0f);
    CHECK(c.vga.planarLoad(0) == 0x40);
    graphics(c, 7, 0x04); // only red looked at
    CHECK(c.vga.planarLoad(0) == 0xc0);
    // Write mode 1: the latches, as a copy within the planes.
    graphics(c, 5, 0x01);
    c.vga.planarLoad(0);
    c.vga.planarStore(1, 0x55);
    f = c.vga.frame();
    CHECK(c.pixel(f, 8, 0) == 0x3f && c.pixel(f, 9, 0) == 0x04);
    // Write mode 2: the data's bits are the colour, through the bit mask.
    graphics(c, 5, 0x02);
    graphics(c, 8, 0x01);
    c.vga.planarLoad(2);
    c.vga.planarStore(2, 0x02);
    CHECK(c.pixel(c.vga.frame(), 23, 0) == 0x02 && c.pixel(c.vga.frame(), 22, 0) == 0);
    // Write mode 3: set/reset's colour, the data rotated and the bit mask choosing the pixels.
    graphics(c, 5, 0x03);
    graphics(c, 8, 0xff);
    graphics(c, 0, 0x01);
    graphics(c, 3, 0x04); // rotated right 4
    c.vga.planarLoad(3);
    c.vga.planarStore(3, 0x0f);
    f = c.vga.frame();
    CHECK(c.pixel(f, 24, 0) == 0x01 && c.pixel(f, 27, 0) == 0x01 && c.pixel(f, 28, 0) == 0);
    // XOR with the latches, in plane 0 alone.
    graphics(c, 5, 0x00);
    graphics(c, 3, 0x18);
    sequencer(c, 2, 0x01);
    c.vga.planarLoad(0);
    c.vga.planarStore(0, 0xff);
    CHECK(c.vga.plane(0)[0] == 0x7f && c.vga.plane(1)[0] == 0x80);
    graphics(c, 3, 0x00);
    sequencer(c, 2, 0x0f);
    // The colour plane enable masks the colour before the palette.
    c.vga.out(0x3c0, 0x12);
    c.vga.out(0x3c0, 0x02);
    c.vga.out(0x3c0, 0x20);
    CHECK(c.pixel(c.vga.frame(), 1, 0) == 0 && c.pixel(c.vga.frame(), 0, 0) == 0x02);
    // The others: 320 by 200 at half the dot clock, the 200-line DAC; 640 by 350.
    c.vga.setMode(0x0d);
    f = c.vga.frame();
    CHECK(f.width == 320 && f.height == 200 && std::fabs(c.vga.refreshRate() - 70.086) < 0.01);
    CHECK((c.vga.colour(6) == std::array<uint8_t, 3>{42, 21, 0}) &&
          (c.vga.colour(0x14) == std::array<uint8_t, 3>{63, 21, 21}));
    c.vga.setMode(0x0e);
    CHECK(c.vga.frame().width == 640 && c.vga.frame().height == 200);
    c.vga.setMode(0x10);
    f = c.vga.frame();
    CHECK(f.width == 640 && f.height == 350 && std::fabs(c.vga.refreshRate() - 70.086) < 0.01);
    CHECK((c.vga.colour(0x14) == std::array<uint8_t, 3>{42, 21, 0}));
    // A text mode gives the window back.
    c.vga.setMode(3);
    CHECK(!c.vga.planar());
}

// Mode X: mode 13h unchained, byte addressing, a pixel a plane.
void testModeX() {
    Card c;
    sequencer(c, 4, 0x06);
    crtc(c, 0x14, 0x00);
    crtc(c, 0x17, 0xe3);
    CHECK(c.vga.kind() == Vga::Kind::kUnchained);
    sequencer(c, 2, 0x01);
    c.vga.planarStore(0, 7);
    sequencer(c, 2, 0x0e);
    c.vga.planarStore(0, 9);
    sequencer(c, 2, 0x04);
    c.vga.planarStore(80 + 1, 3);
    Vga::Frame f = c.vga.frame();
    CHECK(f.width == 320 && f.height == 200);
    CHECK(c.pixel(f, 0, 0) == 7 && c.pixel(f, 1, 0) == 9 && c.pixel(f, 3, 0) == 9 && c.pixel(f, 4, 0) == 0);
    CHECK(c.pixel(f, 6, 1) == 3);
    // A page flip: the start address in bytes.
    crtc(c, 0x0d, 80);
    CHECK(c.pixel(c.vga.frame(), 6, 0) == 3);
}

// Text: each character's dots from the font in its attribute's colours,
// through the attribute controller's palette to the DAC's EGA colours;
// the ninth dot; the cursor; the blink; a font loaded; 40 columns and
// mode 7.
void testText() {
    Card c;
    c.vga.setMode(3);
    uint8_t *text = c.memory.data() + 0xb8000;
    const std::span<const uint8_t> font = pc::cp437Font(16);
    text[0] = 'A';
    text[1] = 0x1e; // yellow on blue
    text[2] = 0xc4; // ─, which runs into the ninth dot
    text[3] = 0x07;
    text[4] = 0xb3; // │: not a line character for the ninth dot
    text[5] = 0x07;
    text[6] = 'B';
    text[7] = 0x8f; // blinking white
    Vga::Frame f = c.vga.frame();
    CHECK(f.width == 720 && f.height == 400 && f.pixels.size() == 720u * 400u);
    CHECK((f.colours[0x3e] == std::array<uint8_t, 3>{255, 255, 85}) &&
          (f.colours[1] == std::array<uint8_t, 3>{0, 0, 170}));
    CHECK((f.colours[0x14] == std::array<uint8_t, 3>{170, 85, 0})); // brown: colour 6 is 14h in the palette
    bool same = true;
    for (int y = 0; y < 13; ++y) // above the cursor
        for (int x = 0; x < 9; ++x) {
            const bool on = x < 8 && (font[size_t('A') * 16 + size_t(y)] & (0x80 >> x));
            same = same && c.pixel(f, x, y) == (on ? 0x3e : 0x01);
        }
    CHECK(same);
    const int line = 7; // the box characters' single line, at 16 rows
    CHECK(c.pixel(f, 9 + 7, line) == 0x07 && c.pixel(f, 9 + 8, line) == 0x07 && c.pixel(f, 18 + 8, 0) == 0);
    CHECK(c.pixel(f, 18 + 3, 0) == 0x07 && c.pixel(f, 18 + 3, 15) == 0x07); // │ from top to bottom
    // The cursor at cell 0's lines 13 and 14 (0Dh and 0Eh), then hidden and moved.
    CHECK(c.pixel(f, 0, 13) == 0x3e && c.pixel(f, 8, 14) == 0x3e && c.pixel(f, 8, 12) == 0x01);
    c.vga.out(0x3d4, 0x0f);
    c.vga.out(0x3d5, 3);
    f = c.vga.frame();
    CHECK(c.pixel(f, 8, 13) == 0x01 && c.pixel(f, 27, 13) == 0x3f && c.pixel(f, 28, 13) == 0x3f);
    // The blink: every 16 frames the blinking characters, every 8 the cursor.
    const auto toFrame = [&](uint64_t n) {
        while (c.vga.frames() < n)
            c.advanceDots(800 * 449 / 4);
    };
    toFrame(8);
    f = c.vga.frame();
    CHECK(c.pixel(f, 27, 13) == 0x00); // the cursor off
    toFrame(16);
    f = c.vga.frame();
    bool hidden = true;
    for (int y = 0; y < 13; ++y)
        for (int x = 27; x < 36; ++x)
            hidden = hidden && c.pixel(f, x, y) == 0x00;
    CHECK(hidden && c.pixel(f, 27, 13) == 0x3f); // B gone, the cursor back
    // The attribute controller's bit 3 off: no blink, sixteen backgrounds.
    c.vga.in(0x3da);
    c.vga.out(0x3c0, 0x30);
    c.vga.out(0x3c0, 0x04);
    f = c.vga.frame();
    CHECK(c.pixel(f, 35, 0) == 0x38); // background 8, dark grey, through palette entry 8
    // A program's font: 'A' as a bar.
    const std::vector<uint8_t> bar(16, 0xff);
    c.vga.loadFont('A', bar, 16);
    CHECK(c.vga.font()[size_t('A') * 32] == 0xff && c.vga.font()[size_t('A') * 32 + 16] == 0);
    f = c.vga.frame();
    CHECK(c.pixel(f, 1, 0) == 0x3e && c.pixel(f, 8, 0) == 0x01);
    // 8-line cells: 50 rows; 40 columns; mode 7 at B0000h in greys.
    c.vga.out(0x3d4, 0x09);
    c.vga.out(0x3d5, 0x47);
    text[160] = 0xdb; // █ on the second row
    text[161] = 0x07;
    f = c.vga.frame();
    CHECK(c.pixel(f, 0, 8) == 0x07 && c.pixel(f, 0, 7) != 0x07);
    c.vga.setMode(1);
    text[0] = 0xdb;
    text[1] = 0x07;
    f = c.vga.frame();
    CHECK(f.width == 360 && f.height == 400 && c.pixel(f, 0, 0) == 0x07);
    c.vga.setMode(7);
    c.memory[0xb0000] = 0xdb;
    c.memory[0xb0001] = 0x0f;
    f = c.vga.frame();
    CHECK(c.pixel(f, 0, 0) == 0x18 && (f.colours[0x18] == std::array<uint8_t, 3>{255, 255, 255}));
}

// The font: 256 characters at each height, Unifont's letters, and the
// box-drawing ones drawn so they meet the cells beside them.
void testFont() {
    for (const int h : {16, 14, 8}) {
        const std::span<const uint8_t> f = pc::cp437Font(h);
        CHECK(f.size() == 256u * size_t(h));
        const auto row = [&](int c, int y) { return f[size_t(c * h + y)]; };
        const int line = h / 2 - 1;
        bool ok = row(' ', 0) == 0 && row(0xdb, 0) == 0xff && row(0xdb, h - 1) == 0xff;
        bool letters = false;
        for (int y = 0; y < h; ++y)
            letters = letters || row('A', y) != 0;
        ok = ok && letters;
        // ─ ┼ ═: lines to both edges; │ ║ from top to bottom.
        ok = ok && row(0xc4, line) == 0xff && row(0xc5, line) == 0xff && row(0xcd, line - 1) == 0xff;
        ok = ok && row(0xcd, line + 1) == 0xff && row(0xcd, line) == 0;
        ok = ok && row(0xb3, 0) == 0x10 && row(0xb3, h - 1) == 0x10 && row(0xba, 0) == 0x28 && row(0xba, h - 1) == 0x28;
        // ╔: its outer line's corner at dot 2, its inner's at dot 4, a row further.
        ok = ok && row(0xc9, line - 1) == 0x3f && row(0xc9, line + 1) == 0x2f && row(0xc9, 0) == 0;
        ok = ok && row(0xc9, h - 1) == 0x28;
        // ╬: four corners, no line through.
        ok = ok && row(0xce, line) == 0x00 && row(0xce, line - 1) == 0xef && row(0xce, 0) == 0x28;
        CHECK(ok);
    }
    CHECK(pc::cp437Font(9).empty());
}

void testRetrace() {
    Card c;
    int frames = 0;
    c.vga.onFrame = [&] { ++frames; };
    // 800 dots a line, 449 lines; the vertical retrace from line 412 to 414.
    CHECK((c.vga.in(0x3da) & 0x09) == 0);
    c.advanceDots(700); // past 640: the horizontal blank
    CHECK((c.vga.in(0x3da) & 0x09) == 0x01);
    c.advanceDots(412 * 800 - 700);
    CHECK((c.vga.in(0x3da) & 0x09) == 0x09 && frames == 1);
    c.advanceDots(2 * 800);
    CHECK((c.vga.in(0x3da) & 0x08) == 0);
    c.scheduler.advanceTo(kClockRate); // a second
    CHECK(frames == 70 && c.vga.frames() == 70);
    // The CRTC's first 8 registers are locked by 11h's bit 7, as the BIOS leaves it.
    c.vga.out(0x3d4, 0x06);
    c.vga.out(0x3d5, 0x0b);
    CHECK(c.vga.in(0x3d5) == 0xbf);
    c.vga.out(0x3d4, 0x11);
    c.vga.out(0x3d5, 0x0e);
    c.vga.out(0x3d4, 0x06);
    c.vga.out(0x3d5, 0x0b); // 269 lines with the overflow's bit 8
    CHECK(c.vga.in(0x3d5) == 0x0b);
    CHECK(std::fabs(c.vga.refreshRate() - 25175000.0 / (800.0 * 269)) < 0.001);
}

struct Asm {
    std::vector<uint8_t> code;
    Asm &bytes(std::initializer_list<uint8_t> b) {
        code.insert(code.end(), b);
        return *this;
    }
    Asm &imm32(uint32_t v) {
        for (int i = 0; i < 4; ++i)
            code.push_back(uint8_t(v >> (8 * i)));
        return *this;
    }
    Asm &mov(Cpu::Reg r, uint32_t v) { return bytes({uint8_t(0xb8 + r)}).imm32(v); }
    Asm &intn(uint8_t n) { return bytes({0xcd, n}); }
    Asm &poke(uint32_t at, uint8_t v) { return bytes({0xc6, 0x05}).imm32(at).bytes({v}); } // mov byte [at], v
    Asm &count(uint32_t at) { return bytes({0xff, 0x05}).imm32(at); }                      // inc dword [at]
    // Waits for the vertical retrace to start, polling 3DAh.
    Asm &waitRetrace() {
        bytes({0x66, 0xba, 0xda, 0x03});              // mov dx, 3dah
        bytes({0xec, 0xa8, 0x08, 0x75, 0xfb});        // in al, dx; test al, 8; jnz back
        return bytes({0xec, 0xa8, 0x08, 0x74, 0xfb}); // in al, dx; test al, 8; jz back
    }
    Asm &exit() { return mov(Cpu::EAX, 0x4c00).intn(0x21); }
    Asm &call(uint32_t at) { return mov(Cpu::EAX, at).bytes({0xff, 0xd0}); } // call eax
};

struct Machine {
    Cpu cpu{16u << 20};
    pc::Board board;
    dos::Files files;
    dos::Interrupt21 dos{files};
    dos::Bios bios;
    Dpmi dpmi;
    Vga vga;
    std::vector<uint16_t> unsupported;

    explicit Machine(bool withVga = true)
        : board(pc::Board::Settings{10000000, {1996, 3, 4, 13, 45, 58}, 16 * 1024}),
          bios(dos::Bios::Settings{16 * 1024, {1996, 3, 4, 13, 45, 58}}),
          dpmi(dos, bios, Dpmi::Settings{.extendedEnd = kLinear}),
          vga(board.scheduler, Vga::Settings{kLinear, 2u << 20}) {
        board.attach(cpu, dpmi.hooks({}));
        bios.attach(&board.bus);
        if (withVga) {
            vga.attach(std::span<uint8_t>(cpu.memory().data(), cpu.memory().size()));
            vga.map(board.bus);
            bios.attachVga(&vga);
            // As the DOS machine gives the window to the planes.
            vga.onPlanar = [this](bool planar) {
                if (planar)
                    cpu.setDeviceMemory(
                        0xa0000, Vga::kPlaneBytes, [this](uint32_t o) { return vga.planarLoad(o); },
                        [this](uint32_t o, uint8_t v) { vga.planarStore(o, v); });
                else
                    cpu.setDeviceMemory(0, 0, nullptr, nullptr);
            };
        }
        bios.onUnsupported = [this](uint8_t, uint16_t ax) { unsupported.push_back(ax); };
        dpmi.start(cpu);
        cpu.onFault = [this](Cpu &c, const Cpu::Fault &f) { return dpmi.exception(c, f); };
        cpu.setStack(kStack);
        cpu.setSegment(Cpu::kEs, Dpmi::kData, 0);
    }
    bool run(const Asm &program, double seconds = 1) {
        std::copy(program.code.begin(), program.code.end(), cpu.memory().begin() + kCode);
        cpu.noteWrite(kCode, uint32_t(program.code.size()));
        cpu.eip = kCode;
        cpu.eflags |= Cpu::IF;
        Cpu::RunEnd end = Cpu::RunEnd::kSlice;
        const Error e = board.run(uint64_t(seconds * double(kClockRate)), end);
        if (e)
            std::fprintf(stderr, "vga: %s\n", e.message.c_str());
        return !e && dos.exitCode();
    }
    // Interrupt 10h by its registers, ES:EDI at kBlock.
    uint16_t video(uint32_t eax, uint32_t ebx = 0, uint32_t ecx = 0, uint32_t edx = 0) {
        cpu.reg[Cpu::EAX] = eax;
        cpu.reg[Cpu::EBX] = ebx;
        cpu.reg[Cpu::ECX] = ecx;
        cpu.reg[Cpu::EDX] = edx;
        cpu.reg[Cpu::EDI] = kBlock;
        CHECK(dpmi.interrupt(cpu, 0x10));
        return uint16_t(cpu.reg[Cpu::EAX]);
    }
    uint16_t reg16(int r) const { return uint16_t(cpu.reg[r]); }
    uint8_t byte(uint32_t at) { return cpu.memory()[at]; }
    uint16_t half(uint32_t at) { return uint16_t(byte(at) | byte(at + 1) << 8); }
    uint32_t word(uint32_t at) { return uint32_t(half(at)) | uint32_t(half(at + 2)) << 16; }
    // A real-mode far pointer's linear address.
    uint32_t far(uint32_t at) { return uint32_t(half(at + 2)) * 16 + half(at); }
};

// A program in mode 12h, through the processor: the map mask by its
// ports, stores of each size and rep stos to the planes, a load through
// the read map, none of it in memory itself; mode 3 gives the window back.
void testPlanarProgram() {
    Machine m;
    Asm p;
    p.mov(Cpu::EAX, 0x0012).intn(0x10);
    p.bytes({0x66, 0xba, 0xc4, 0x03, 0xb0, 0x02, 0xee, 0x66, 0x42, 0xb0, 0x04, 0xee}); // the map mask: red
    p.poke(0xa0000, 0x80);
    p.bytes({0xc7, 0x05}).imm32(0xa0000 + 80).imm32(0xffffffffu); // mov dword [a0050h], -1
    p.mov(Cpu::EDI, 0xa0000 + 160).mov(Cpu::ECX, 80).mov(Cpu::EAX, 0xff);
    p.bytes({0xf3, 0xaa});                                                             // rep stosb: line 2 red
    p.bytes({0x66, 0xba, 0xce, 0x03, 0xb0, 0x04, 0xee, 0x66, 0x42, 0xb0, 0x02, 0xee}); // the read map: red
    p.bytes({0xa0}).imm32(0xa0000).bytes({0xa2}).imm32(kData); // mov al, [a0000h]; mov [kData], al
    p.exit();
    CHECK(m.run(p));
    CHECK(m.vga.kind() == Vga::Kind::kPlanar && m.byte(kData) == 0x80);
    Vga::Frame f = m.vga.frame();
    CHECK(f.pixels[0] == 0x04 && f.pixels[1] == 0);
    CHECK(f.pixels[640 + 31] == 0x04 && f.pixels[640 + 32] == 0 && f.pixels[640 * 2 + 639] == 0x04);
    CHECK(m.byte(0xa0000) == 0 && m.byte(0xa0000 + 160) == 0);
    Asm text;
    text.mov(Cpu::EAX, 0x0003).intn(0x10).poke(0xa0000, 0x11).exit();
    CHECK(m.run(text));
    CHECK(!m.vga.planar() && m.byte(0xa0000) == 0x11);
}

// A program in mode 13h by the BIOS: a colour by 10h's 1010h, a pixel,
// and the retrace waited for.
void testProgram() {
    Machine m;
    Asm p;
    p.mov(Cpu::EAX, 0x0013).intn(0x10);
    p.mov(Cpu::EAX, 0x1010).mov(Cpu::EBX, 5).mov(Cpu::EDX, 0x3f00).mov(Cpu::ECX, 0x0020).intn(0x10);
    p.poke(0xa0000 + 320 * 10 + 20, 5);
    for (int i = 0; i < 7; ++i)
        p.waitRetrace().count(kData);
    p.exit();
    CHECK(m.run(p));
    CHECK(m.vga.kind() == Vga::Kind::kChained && m.word(kData) == 7);
    // Seven retraces waited for, the first at line 412: about a tenth of a second.
    CHECK(m.vga.frames() == 7);
    const Vga::Frame f = m.vga.frame();
    CHECK(f.width == 320 && f.pixels[320 * 10 + 20] == 5);
    CHECK((f.colours[5] == std::array<uint8_t, 3>{255, 0, 130}));
    // The program waits a whole second: 70 frames.
    Machine idle;
    Asm forever;
    forever.waitRetrace().count(kData).bytes({0xeb}).bytes({uint8_t(-(4 + 5 + 5 + 6 + 2))});
    CHECK(!idle.run(forever, 1));
    CHECK(idle.word(kData) == 70);
}

void testVbeInformation() {
    Machine m;
    std::memcpy(m.cpu.memory().data() + kBlock, "VBE2", 4);
    CHECK(m.video(0x4f00) == 0x004f);
    CHECK(std::memcmp(m.cpu.memory().data() + kBlock, "VESA", 4) == 0 && m.half(kBlock + 4) == 0x0200);
    CHECK(m.half(kBlock + 0x12) == 32); // 2 MB in 64K
    const uint32_t list = m.far(kBlock + 0x0e);
    std::vector<uint16_t> modes;
    for (uint32_t at = list; m.half(at) != 0xffff; at += 2)
        modes.push_back(m.half(at));
    // In 2 MB: all of 256 colours, and direct colour to 1024 by 768 in 16 bits.
    CHECK((modes == std::vector<uint16_t>{0x100, 0x101, 0x103, 0x105, 0x107, 0x10d, 0x10e, 0x10f, 0x110, 0x111, 0x112,
                                          0x113, 0x114, 0x115, 0x116, 0x117}));
    CHECK(std::string(reinterpret_cast<const char *>(m.cpu.memory().data()) + m.far(kBlock + 0x06)) == "Reluva VGA");
    CHECK(m.far(kBlock + 0x16) == m.far(kBlock + 0x06) && m.half(kBlock + 0x14) == 0x0100);

    CHECK(m.video(0x4f01, 0, 0x101) == 0x004f);
    CHECK(m.half(kBlock) == 0x00bb && m.byte(kBlock + 2) == 0x07 && m.half(kBlock + 4) == 64);
    CHECK(m.half(kBlock + 8) == 0xa000 && m.half(kBlock + 0x10) == 640);
    CHECK(m.half(kBlock + 0x12) == 640 && m.half(kBlock + 0x14) == 480);
    CHECK(m.byte(kBlock + 0x19) == 8 && m.byte(kBlock + 0x1b) == 4 && m.byte(kBlock + 0x1d) == 5);
    CHECK(m.word(kBlock + 0x28) == kLinear);
    CHECK(m.video(0x4f01, 0, 0x102) == 0x014f); // 16 colours: not there
    CHECK(m.video(0x4f08, 0x0001) == 0x004f && (m.cpu.reg[Cpu::EBX] >> 8 & 0xff) == 6);
    CHECK(m.video(0x4f08, 0x0800) == 0x014f && (m.cpu.reg[Cpu::EBX] >> 8 & 0xff) == 6);
    CHECK(m.video(0x4f04) == 0x014f && m.unsupported == std::vector<uint16_t>{0x4f04});
    CHECK(m.video(0x4f05) == 0x034f); // no bank in a VGA mode

    // From real mode, as an extender passes it on: the block in DOS memory.
    const uint32_t s = kData;
    std::memset(m.cpu.memory().data() + s, 0, 0x32);
    std::memset(m.cpu.memory().data() + kBlock, 0, 0x200);
    m.cpu.memory()[s + 0x1c] = 0x00; // EAX 4F00h
    m.cpu.memory()[s + 0x1d] = 0x4f;
    m.cpu.memory()[s + 0x22] = 0x00; // ES 5000h, DI 0
    m.cpu.memory()[s + 0x23] = 0x50;
    m.cpu.reg[Cpu::EAX] = 0x0300;
    m.cpu.reg[Cpu::EBX] = 0x10;
    m.cpu.reg[Cpu::ECX] = 0;
    m.cpu.reg[Cpu::EDI] = s;
    CHECK(m.dpmi.interrupt(m.cpu, 0x31) && !(m.cpu.eflags & Cpu::CF));
    CHECK(m.half(s + 0x1c) == 0x004f && std::memcmp(m.cpu.memory().data() + kBlock, "VESA", 4) == 0);
    CHECK(m.far(kBlock + 0x0e) == kBlock + 0x22 && m.far(kBlock + 0x06) == kBlock + 0xe0);

    // With no VGA there's no VESA BIOS: AL isn't 4Fh.
    Machine none(false);
    CHECK((none.video(0x4f00) & 0xff) != 0x4f);
}

void testVbeModes() {
    Machine m;
    // Linear: the card's memory where 4F01h says, a line 640 bytes.
    CHECK(m.video(0x4f02, 0x4101) == 0x004f);
    CHECK(m.vga.kind() == Vga::Kind::kLinear && m.video(0x4f03) == 0x004f && m.reg16(Cpu::EBX) == 0x4101);
    CHECK(std::fabs(m.vga.refreshRate() - 59.94) < 0.01);
    m.cpu.memory()[kLinear + 640 * 3 + 7] = 9;
    Vga::Frame f = m.vga.frame();
    CHECK(f.width == 640 && f.height == 480 && f.pixels[640 * 3 + 7] == 9);
    CHECK(m.video(0x4f07, 0x0000, 0, 1) == 0x004f && m.vga.frame().pixels[640 * 2 + 7] == 9);
    CHECK(m.video(0x4f07, 0x0001) == 0x004f && m.reg16(Cpu::EDX) == 1 && m.reg16(Cpu::ECX) == 0);
    m.video(0x4f07, 0x0000, 0, 0);
    CHECK(m.video(0x4f06, 0x0000, 1024) == 0x004f && m.reg16(Cpu::EBX) == 1024 && m.reg16(Cpu::EDX) == 2048);
    m.cpu.memory()[kLinear + 1024 * 2 + 1] = 3;
    CHECK(m.vga.frame().pixels[640 * 2 + 1] == 3);
    CHECK(m.video(0x4f06, 0x0002, 320) == 0x014f); // shorter than the mode's width
    CHECK(m.video(0x4f06, 0x0003) == 0x004f && m.reg16(Cpu::EBX) == 4369);
    CHECK(m.video(0x4f05, 0x0000, 0, 1) == 0x034f); // no banks in a linear mode
    // The DPMI host maps the card's memory where it is; linear memory stops short of it.
    m.cpu.reg[Cpu::EAX] = 0x0800;
    m.cpu.reg[Cpu::EBX] = kLinear >> 16;
    m.cpu.reg[Cpu::ECX] = 0;
    m.cpu.reg[Cpu::ESI] = 0x20;
    m.cpu.reg[Cpu::EDI] = 0;
    m.cpu.eflags &= ~Cpu::CF;
    CHECK(m.dpmi.interrupt(m.cpu, 0x31) && !(m.cpu.eflags & Cpu::CF));
    CHECK((m.reg16(Cpu::EBX) << 16 | m.reg16(Cpu::ECX)) == kLinear);
    m.cpu.reg[Cpu::EAX] = 0x0500;
    m.cpu.reg[Cpu::EDI] = kData;
    CHECK(m.dpmi.interrupt(m.cpu, 0x31) && m.word(kData) == kLinear - 0x110000);

    // Banked: the 64K window at A0000h, its bank by 4F05h.
    CHECK(m.video(0x4f02, 0x0101) == 0x004f && m.vga.kind() == Vga::Kind::kBanked);
    CHECK(m.vga.frame().pixels[640 * 3 + 7] == 0); // cleared
    CHECK(m.video(0x4f05, 0x0000, 0, 1) == 0x004f);
    m.cpu.memory()[0xa0000] = 7; // byte 65536: (256, 102)
    CHECK(m.vga.frame().pixels[640 * 102 + 256] == 7);
    CHECK(m.video(0x4f05, 0x0100) == 0x004f && m.reg16(Cpu::EDX) == 1);
    CHECK(m.video(0x4f05, 0x0000, 0, 0) == 0x004f && m.byte(0xa0000) == 0); // bank 0's in the window
    CHECK(m.vga.frame().pixels[640 * 102 + 256] == 7);                      // bank 1 kept
    CHECK(m.video(0x4f05, 0x0000, 0, 1) == 0x004f && m.byte(0xa0000) == 7);
    CHECK(m.video(0x4f05, 0x0000, 0, 32) == 0x014f); // past 2 MB
    CHECK(m.video(0x4f05, 0x0001, 0, 0) == 0x014f);  // window B
    // 4F09h's entries are blue, green, red and a pad.
    m.cpu.memory()[kBlock] = 1;
    m.cpu.memory()[kBlock + 1] = 2;
    m.cpu.memory()[kBlock + 2] = 3;
    CHECK(m.video(0x4f09, 0x0000, 1, 200) == 0x004f);
    CHECK((m.vga.colour(200) == std::array<uint8_t, 3>{3, 2, 1}));
    std::memset(m.cpu.memory().data() + kBlock, 0xee, 8);
    CHECK(m.video(0x4f09, 0x0001, 2, 200) == 0x004f);
    CHECK(m.word(kBlock) == 0x00030201 && m.word(kBlock + 4) == 0);
    CHECK(m.video(0x4f09, 0x0000, 2, 255) == 0x014f);
    // A BIOS mode by 4F02h.
    CHECK(m.video(0x4f02, 0x0003) == 0x004f && m.vga.kind() == Vga::Kind::kText);
    CHECK(m.video(0x4f03) == 0x004f && m.reg16(Cpu::EBX) == 3);
    CHECK(m.video(0x4f02, 0x0105) == 0x004f && m.vga.frame().width == 1024);
    CHECK(m.video(0x0013) == 0x0020 && m.vga.kind() == Vga::Kind::kChained && m.video(0x4f03) == 0x004f &&
          m.reg16(Cpu::EBX) == 0x13);
}

// Direct colour: 4F01h's layout of a pixel, and the frame's colours from
// 15, 16 and 24 bits, its start and line in bytes.
void testVbeDirect() {
    Machine m;
    CHECK(m.video(0x4f01, 0, 0x111) == 0x004f);
    CHECK(m.half(kBlock + 0x10) == 1280 && m.byte(kBlock + 0x19) == 16 && m.byte(kBlock + 0x1b) == 6);
    CHECK(m.byte(kBlock + 0x1f) == 5 && m.byte(kBlock + 0x20) == 11 && m.byte(kBlock + 0x21) == 6 &&
          m.byte(kBlock + 0x22) == 5 && m.byte(kBlock + 0x23) == 5 && m.byte(kBlock + 0x24) == 0);
    CHECK(m.video(0x4f01, 0, 0x110) == 0x004f && m.byte(kBlock + 0x20) == 10 && m.byte(kBlock + 0x26) == 15);
    CHECK(m.video(0x4f01, 0, 0x112) == 0x004f && m.half(kBlock + 0x10) == 1920 && m.byte(kBlock + 0x20) == 16);
    CHECK(m.video(0x4f01, 0, 0x118) == 0x014f); // 2.25 MB: not in 2

    uint8_t *card = m.cpu.memory().data() + kLinear;
    const auto at = [&](const Vga::Frame &f, int x, int y) {
        const uint8_t *p = f.direct.data() + (size_t(y) * size_t(f.width) + size_t(x)) * 3;
        return std::array<uint8_t, 3>{p[0], p[1], p[2]};
    };
    CHECK(m.video(0x4f02, 0x4111) == 0x004f && m.vga.bits() == 16);
    card[1280 * 2 + 6] = 0x00;
    card[1280 * 2 + 7] = 0xf8; // (3, 2): red
    card[1280 * 2 + 8] = 0xe0;
    card[1280 * 2 + 9] = 0x07; // (4, 2): green
    Vga::Frame f = m.vga.frame();
    CHECK(f.pixels.empty() && f.width == 640 && f.direct.size() == 640u * 480 * 3);
    CHECK((at(f, 3, 2) == std::array<uint8_t, 3>{255, 0, 0}) && (at(f, 4, 2) == std::array<uint8_t, 3>{0, 255, 0}));
    CHECK(f.rgb() == f.direct);
    CHECK(m.video(0x4f07, 0, 2, 1) == 0x004f && m.vga.displayAddress() == 1280 + 4);
    CHECK((at(m.vga.frame(), 1, 1) == std::array<uint8_t, 3>{255, 0, 0}));
    CHECK(m.video(0x4f07, 1) == 0x004f && m.reg16(Cpu::ECX) == 2 && m.reg16(Cpu::EDX) == 1);
    CHECK(m.video(0x4f06, 0, 1024) == 0x004f && m.reg16(Cpu::EBX) == 2048 && m.reg16(Cpu::ECX) == 1024);

    CHECK(m.video(0x4f02, 0x4110) == 0x004f);
    card[0] = 0x00;
    card[1] = 0x7c; // red in 15 bits
    CHECK((at(m.vga.frame(), 0, 0) == std::array<uint8_t, 3>{255, 0, 0}));
    CHECK(m.video(0x4f02, 0x4112) == 0x004f);
    card[3] = 0x10; // (1, 0): blue, green, red
    card[4] = 0x20;
    card[5] = 0x30;
    CHECK((at(m.vga.frame(), 1, 0) == std::array<uint8_t, 3>{0x30, 0x20, 0x10}));
}

// 4F0Ah's table, and a program calling its code where it copied it, as
// VBE 2.0 has it: the start in 4 bytes, the window's bank, the palette.
void testVbeProtected() {
    Machine m;
    CHECK(m.video(0x4f0a, 0x0001) == 0x014f);
    CHECK(m.video(0x4f0a) == 0x004f);
    const uint32_t table = 0xf0000 + m.reg16(Cpu::EDI);
    const uint32_t length = m.reg16(Cpu::ECX);
    CHECK(table == 0xfe000 && length > 8 && m.half(table + 6) == 8 && m.word(table + 8) == 0xffffffff);
    constexpr uint32_t kCopy = kData + 0x1000; // where the program copies it
    std::memcpy(m.cpu.memory().data() + kCopy, m.cpu.memory().data() + table, length);
    const uint32_t window = kCopy + m.half(table);
    const uint32_t start = kCopy + m.half(table + 2);
    const uint32_t palette = kCopy + m.half(table + 4);
    for (const uint32_t code : {window, start, palette})
        CHECK(m.byte(code - 1) == 0xc3 || code == window); // each after the one before's return

    // A page flip in 640 by 480 in 16 bits: the second page, at 614400 bytes.
    CHECK(m.video(0x4f02, 0x4111) == 0x004f);
    Asm flip;
    flip.mov(Cpu::EBX, 0).mov(Cpu::ECX, (614400 / 4) & 0xffff).mov(Cpu::EDX, (614400 / 4) >> 16);
    flip.call(start).exit();
    CHECK(m.run(flip));
    CHECK(m.vga.displayAddress() == 614400 && m.vga.displayY() == 480 && m.vga.displayX() == 0);

    // The window's bank, in 256 colours.
    CHECK(m.video(0x4f02, 0x0101) == 0x004f);
    Asm bank;
    bank.mov(Cpu::EBX, 0).mov(Cpu::EDX, 3).call(window).exit();
    CHECK(m.run(bank) && m.vga.bank() == 3);

    // Two colours from 10, from blue, green, red and a pad byte.
    const std::array<uint8_t, 8> colours = {1, 2, 3, 0, 4, 5, 6, 0};
    std::copy(colours.begin(), colours.end(), m.cpu.memory().begin() + kData);
    const std::array<uint8_t, 3> twelve = m.vga.colour(12);
    Asm set;
    set.mov(Cpu::EBX, 0).mov(Cpu::ECX, 0xabcd0002).mov(Cpu::EDX, 10).mov(Cpu::EDI, kData);
    set.call(palette).exit();
    CHECK(m.run(set));
    CHECK((m.vga.colour(10) == std::array<uint8_t, 3>{3, 2, 1}) &&
          (m.vga.colour(11) == std::array<uint8_t, 3>{6, 5, 4}));
    CHECK(m.vga.colour(12) == twelve);
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.vga", {
                                  {"dac", [](const std::filesystem::path &) { testDac(); }},
                                  {"mode 13h", [](const std::filesystem::path &) { testMode13(); }},
                                  {"text", [](const std::filesystem::path &) { testText(); }},
                                  {"font", [](const std::filesystem::path &) { testFont(); }},
                                  {"retrace", [](const std::filesystem::path &) { testRetrace(); }},
                                  {"program", [](const std::filesystem::path &) { testProgram(); }},
                                  {"planar", [](const std::filesystem::path &) { testPlanar(); }},
                                  {"mode x", [](const std::filesystem::path &) { testModeX(); }},
                                  {"planar program", [](const std::filesystem::path &) { testPlanarProgram(); }},
                                  {"vbe information", [](const std::filesystem::path &) { testVbeInformation(); }},
                                  {"vbe modes", [](const std::filesystem::path &) { testVbeModes(); }},
                                  {"vbe direct colour", [](const std::filesystem::path &) { testVbeDirect(); }},
                                  {"vbe protected mode", [](const std::filesystem::path &) { testVbeProtected(); }},
                              });
