// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The real-mode machine's video (src/emulation/dos/real_machine.cpp,
// src/emulation/pc/vga.cpp, tandy_video.cpp): hand-encoded COM programs
// that set a mode through 10h and draw as games do, the picture checked
// after: the VGA's planes through the latches, CGA's modes and palettes,
// mode 11h, and the Tandy's and PCjr's modes, pages and palettes.
//
//   reluva-tests common.unit.real_video

#include "emulation/dos/real_machine.h"
#include "emulation/pc/clock.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

namespace {

using namespace reluva;
namespace stdfs = std::filesystem;
using Bytes = std::vector<uint8_t>;
using Settings = dos::RealMachine::Settings;

// INT 21h's 4Ch with AL's code, the end of each program.
const Bytes kExit = {0xb4, 0x4c, 0xcd, 0x21};

Bytes join(std::initializer_list<Bytes> parts) {
    Bytes all;
    for (const Bytes &p : parts)
        all.insert(all.end(), p.begin(), p.end());
    return all;
}

// 10h's 00h, mode `mode`.
Bytes setMode(uint8_t mode) {
    return {0xb8, mode, 0x00, 0xcd, 0x10};
}

// ES at `segment`.
Bytes es(uint16_t segment) {
    return {0xb8, uint8_t(segment), uint8_t(segment >> 8), 0x8e, 0xc0};
}

// mov byte [es:at], value
Bytes poke(uint16_t at, uint8_t value) {
    return {0x26, 0xc6, 0x06, uint8_t(at), uint8_t(at >> 8), value};
}

// out port, index then value, a byte at a time
Bytes indexed(uint16_t port, uint8_t index, uint8_t value) {
    return {0xba, uint8_t(port), uint8_t(port >> 8), 0xb0, index, 0xee, 0x42, 0xb0, value, 0xee};
}

// A machine with one COM program on drive C, run till it ends.
struct Machine {
    stdfs::path root;
    std::unique_ptr<dos::RealMachine> m;

    Machine(const std::string &name, const Bytes &code, const std::function<void(Settings &)> &adjust = {})
        : root(stdfs::temp_directory_path() / ("reluva-real-video-" + name)) {
        stdfs::remove_all(root);
        stdfs::create_directories(root);
        std::ofstream(root / "T.COM", std::ios::binary)
            .write(reinterpret_cast<const char *>(code.data()), std::streamsize(code.size()));
        Settings s;
        s.drives['C'] = root;
        s.program = "C:\\T.COM";
        s.instructionsPerSecond = 10000000;
        if (adjust)
            adjust(s);
        m = std::make_unique<dos::RealMachine>(s);
        CHECK(!m->load());
        const Error e = m->run(pc::kClockRate / 5);
        CHECK(!e && m->ended());
        if (e)
            std::fprintf(stderr, "  %s\n", e.message.c_str());
    }
    ~Machine() {
        m.reset();
        std::error_code e;
        stdfs::remove_all(root, e);
    }
    int exitCode() const { return m->kernel().exitCode() ? *m->kernel().exitCode() : -1; }
};

uint8_t at(const pc::Vga::Frame &f, int x, int y) {
    return f.pixels[size_t(y * f.width + x)];
}

// Mode 12h's planes from the processor, through the graphics controller:
// write mode 2 puts colour 12 in a byte's 8 pixels; read mode 0 gives a
// plane back.
void testPlanes() {
    Machine t("planes", join({setMode(0x12),
                              es(0xa000),
                              indexed(0x3ce, 5, 2),
                              poke(0, 0x0c),
                              indexed(0x3ce, 5, 0),
                              indexed(0x3ce, 4, 2),
                              {0x26, 0xa0, 0x00, 0x00}, // mov al, [es:0]
                              kExit}));
    CHECK(t.exitCode() == 0xff);
    const pc::Vga::Frame f = t.m->vga().frame();
    CHECK(f.width == 640 && f.height == 480);
    CHECK(at(f, 0, 0) == 0x3c && at(f, 7, 0) == 0x3c && at(f, 8, 0) == 0 && at(f, 0, 1) == 0);
    CHECK(t.m->cpu().memory()[0xa0000] == 0); // the planes', not memory's
}

// Mode X: mode 13h with chain 4 off, each plane a pixel of four.
void testModeX() {
    Machine t("mode-x", join({setMode(0x13), indexed(0x3c4, 4, 0x06), indexed(0x3d4, 0x14, 0x00),
                              indexed(0x3d4, 0x17, 0xe3), indexed(0x3c4, 2, 0x04), es(0xa000), poke(0, 0x2a), kExit}));
    const pc::Vga::Frame f = t.m->vga().frame();
    CHECK(f.width == 320 && at(f, 2, 0) == 0x2a && at(f, 0, 0) == 0 && at(f, 6, 0) == 0);
}

// Mode 4: four pixels a byte, the odd lines 8K on; the BIOS's palette 1
// bright, then palette 0 and a blue background through 0Bh.
void testCga() {
    const Bytes draw = join({setMode(4), es(0xb800), poke(0, 0xe4), poke(0x2000, 0x1b)});
    {
        Machine t("cga", join({draw, kExit}));
        const pc::Vga::Frame f = t.m->vga().frame();
        CHECK(f.width == 320 && f.height == 200);
        CHECK(at(f, 0, 0) == 0x17 && at(f, 1, 0) == 0x15 && at(f, 2, 0) == 0x13 && at(f, 3, 0) == 0);
        CHECK(at(f, 0, 1) == 0 && at(f, 3, 1) == 0x17 && at(f, 0, 2) == 0);
        CHECK(f.colours[0x13] == (std::array<uint8_t, 3>{0x55, 0xff, 0xff})); // bright cyan
    }
    Machine t("cga-palette", join({draw,
                                   {0xb4, 0x0b, 0xb7, 0x01, 0xb3, 0x00, 0xcd, 0x10}, // palette 0
                                   {0xb4, 0x0b, 0xb7, 0x00, 0xb3, 0x01, 0xcd, 0x10}, // blue, not bright
                                   kExit}));
    const pc::Vga::Frame f = t.m->vga().frame();
    CHECK(at(f, 0, 0) == 0x06 && at(f, 1, 0) == 0x04 && at(f, 2, 0) == 0x02 && at(f, 3, 0) == 0x01);
}

// Mode 6, 640 by 200 in two colours, and mode 11h's 640 by 480.
void testTwoColours() {
    {
        Machine t("cga-6", join({setMode(6), es(0xb800), poke(0, 0x81), kExit}));
        const pc::Vga::Frame f = t.m->vga().frame();
        CHECK(f.width == 640 && f.height == 200);
        CHECK(at(f, 0, 0) == 0x17 && at(f, 1, 0) == 0 && at(f, 7, 0) == 0x17);
    }
    Machine t("mode-11", join({setMode(0x11), es(0xa000), poke(0, 0x80), kExit}));
    const pc::Vga::Frame f = t.m->vga().frame();
    CHECK(f.width == 640 && f.height == 480 && at(f, 0, 0) == 0x3f && at(f, 1, 0) == 0);
}

// The Tandy and the PCjr, told apart as programs do: the model byte, the
// Tandy's 21h at F000:C000h; and 12h's 608K below the video's pages.
void testTandyFound() {
    const Bytes look = {0xb8, 0x00, 0xf0, 0x8e, 0xc0,                                     // es = F000h
                        0x26, 0xa0, 0xfe, 0xff,                                           // al = [es:FFFEh]
                        0x26, 0x8a, 0x26, 0x00, 0xc0,                                     // ah = [es:C000h]
                        0x80, 0xfc, 0x21, 0x75, 0x02, 0x34, 0x01,                         // ah 21h: al ^= 1
                        0x50, 0xcd, 0x12, 0x3d, 0x60, 0x02, 0x58, 0x74, 0x02, 0xb0, 0x00, // 12h not 608: al = 0
                        0xb4, 0x4c, 0xcd, 0x21};
    CHECK(Machine("found-tandy", look, [](Settings &s) { s.video = dos::RealMachine::Video::kTandy; }).exitCode() ==
          0xfe);
    CHECK(Machine("found-pcjr", look, [](Settings &s) { s.video = dos::RealMachine::Video::kPcjr; }).exitCode() ==
          0xfd);
    CHECK(Machine("found-vga", look).exitCode() == 0); // an AT, with 640K
}

// The Tandy's 320 by 200 in 16 colours: two pixels a byte, four banks of
// lines, in pages 6 and 7; the processor's page moved elsewhere, then
// shown.
void testTandySixteen() {
    const auto tandy = [](Settings &s) { s.video = dos::RealMachine::Video::kTandy; };
    const Bytes draw = join({setMode(9), es(0xb800), poke(0, 0x12), poke(0x2000, 0x30), poke(0x6000, 0xf0)});
    {
        Machine t("tandy-9", join({draw, kExit}), tandy);
        const pc::Vga::Frame f = t.m->frame();
        CHECK(f.width == 320 && f.height == 200);
        CHECK(at(f, 0, 0) == 1 && at(f, 1, 0) == 2 && at(f, 0, 1) == 3 && at(f, 0, 3) == 15 && at(f, 0, 2) == 0);
        CHECK(t.m->cpu().memory()[0x98000] == 0x12 && t.m->cpu().memory()[0xb8000] == 0);
        CHECK(f.colours[6] == (std::array<uint8_t, 3>{0xaa, 0x55, 0x00})); // brown
    }
    const Bytes elsewhere = {0xb8, 0x81, 0x05, 0xb3, 0x02, 0xcd, 0x10}; // the processor's page 2 (of 32K, 2 and 3)
    {
        Machine t("tandy-pages", join({draw, elsewhere, poke(0, 0x55), kExit}), tandy);
        CHECK(t.m->cpu().memory()[0x88000] == 0x55 && at(t.m->frame(), 0, 0) == 1);
    }
    Machine t("tandy-shown", join({draw, elsewhere, poke(0, 0x55), {0xb8, 0x82, 0x05, 0xb7, 0x02, 0xcd, 0x10}, kExit}),
              tandy);
    CHECK(at(t.m->frame(), 0, 0) == 5 && t.m->tandyVideo()->crtPage() == 2);
}

// CGA's mode 4 on the Tandy, its colour select at 3D9h as the palette:
// palette 1 bright, then palette 0 with a blue background.
void testTandyCga() {
    const auto tandy = [](Settings &s) { s.video = dos::RealMachine::Video::kTandy; };
    const Bytes draw = join({setMode(4), es(0xb800), poke(0, 0xe4)});
    {
        Machine t("tandy-4", join({draw, kExit}), tandy);
        const pc::Vga::Frame f = t.m->frame();
        CHECK(f.width == 320 && at(f, 0, 0) == 15 && at(f, 1, 0) == 13 && at(f, 2, 0) == 11 && at(f, 3, 0) == 0);
    }
    Machine t("tandy-3d9", join({draw, {0xba, 0xd9, 0x03, 0xb0, 0x01, 0xee}, kExit}), tandy);
    const pc::Vga::Frame f = t.m->frame();
    CHECK(at(f, 0, 0) == 6 && at(f, 1, 0) == 4 && at(f, 2, 0) == 2 && at(f, 3, 0) == 1);
}

// The PCjr's 160 by 200 in 16 colours, its palette register set through
// the gate array at 3DAh, its register then its value; and text, the
// BIOS's teletype in the page the processor sees.
void testPcjr() {
    const auto pcjr = [](Settings &s) { s.video = dos::RealMachine::Video::kPcjr; };
    {
        Machine t("pcjr-8",
                  join({setMode(8),
                        {0xba, 0xda, 0x03, 0xec, 0xb0, 0x11, 0xee, 0xb0, 0x0c, 0xee}, // palette 1: colour 12
                        es(0xb800),
                        poke(0, 0x10),
                        kExit}),
                  pcjr);
        const pc::Vga::Frame f = t.m->frame();
        CHECK(f.width == 160 && f.height == 200 && at(f, 0, 0) == 12 && at(f, 1, 0) == 0);
    }
    Machine t("pcjr-text", join({setMode(3), {0xb8, 0x41, 0x0e, 0xcd, 0x10}, kExit}), pcjr);
    const pc::Vga::Frame f = t.m->frame();
    CHECK(f.width == 640 && f.height == 200);
    CHECK(t.m->cpu().memory()[0x9c000] == 'A' && t.m->cpu().memory()[0x9c001] == 0x07);
    int lit = 0;
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x)
            lit += at(f, x, y) == 7;
    CHECK(lit > 10);
}

// The Tandy's sound chip at C0h, heard in the machine's sound: a tone
// for two of the timer's ticks.
void testTandySound() {
    Machine t("tandy-sound",
              join({{0xb0, 0x8e, 0xe6, 0xc0, 0xb0, 0x0f, 0xe6, 0xc0, 0xb0, 0x90, 0xe6, 0xc0}, // tone 0, 254, loudest
                    {0xb9, 0x02, 0x00, 0xfb, 0xf4, 0xe2, 0xfd},                               // two ticks
                    kExit}),
              [](Settings &s) { s.video = dos::RealMachine::Video::kTandy; });
    std::vector<int16_t> sound;
    t.m->takeSound(sound);
    int loudest = 0;
    for (const int16_t v : sound)
        loudest = std::max(loudest, std::abs(int(v)));
    CHECK(t.m->soundChip() && t.m->soundChip()->divider(0) == 254 && loudest > 1500);
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.real_video", {
                                         {"planes", [](const std::filesystem::path &) { testPlanes(); }},
                                         {"mode x", [](const std::filesystem::path &) { testModeX(); }},
                                         {"cga", [](const std::filesystem::path &) { testCga(); }},
                                         {"two colours", [](const std::filesystem::path &) { testTwoColours(); }},
                                         {"tandy found", [](const std::filesystem::path &) { testTandyFound(); }},
                                         {"tandy sixteen", [](const std::filesystem::path &) { testTandySixteen(); }},
                                         {"tandy cga", [](const std::filesystem::path &) { testTandyCga(); }},
                                         {"pcjr", [](const std::filesystem::path &) { testPcjr(); }},
                                         {"tandy sound", [](const std::filesystem::path &) { testTandySound(); }},
                                     });
