// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The real-mode machine (src/emulation/dos/real_machine.cpp), with
// hand-encoded COM programs as a game's would ask it: a key waited for
// through 16h, the timer's 1Ch, a tone on the speaker, the BIOS's
// teletype, its model byte and address line 20 off, the mouse driver
// found and its handler called.
//
//   reluva-tests common.unit.real_machine

#include "emulation/dos/real_machine.h"
#include "emulation/pc/clock.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

using namespace reluva;
namespace stdfs = std::filesystem;
using Bytes = std::vector<uint8_t>;

// A machine with one COM program, `code` at 100h, on drive C.
struct Machine {
    stdfs::path root;
    std::unique_ptr<dos::RealMachine> m;

    Machine(const std::string &name, Bytes code)
        : root(stdfs::temp_directory_path() / ("reluva-real-machine-" + name)) {
        stdfs::remove_all(root);
        stdfs::create_directories(root);
        code.resize(std::max<size_t>(code.size(), 0x80), 0);
        std::ofstream(root / "T.COM", std::ios::binary)
            .write(reinterpret_cast<const char *>(code.data()), std::streamsize(code.size()));
        dos::RealMachine::Settings s;
        s.drives['C'] = root;
        s.program = "C:\\T.COM";
        s.instructionsPerSecond = 10000000;
        m = std::make_unique<dos::RealMachine>(s);
        const Error e = m->load();
        CHECK(!e);
    }
    ~Machine() {
        m.reset();
        std::error_code e;
        stdfs::remove_all(root, e);
    }
    void run(double seconds) const {
        const Error e = m->run(uint64_t(seconds * double(pc::kClockRate)));
        CHECK(!e);
        if (e)
            std::fprintf(stderr, "  %s\n", e.message.c_str());
    }
    int exitCode() const { return m->kernel().exitCode() ? *m->kernel().exitCode() : -1; }
    uint8_t byte(uint32_t at) const { return m->cpu().memory()[at]; }
};

// 16h's 00h waits, halted, for a key; the keyboard's A comes, 'a' and 1Eh.
void testKey() {
    Machine t("key", {0xb4, 0x00, 0xcd, 0x16, 0xa3, 0x00, 0x02, 0xb4, 0x4c, 0xcd, 0x21});
    t.run(0.2);
    CHECK(!t.m->ended() && t.m->cpu().halted());
    const uint8_t a[] = {0x1e, 0x9e};
    t.m->board().keyboard.fromKeyboard(a);
    t.run(0.2);
    CHECK(t.exitCode() == 'a');
    const uint16_t psp = t.m->kernel().psp();
    CHECK(t.byte(psp * 16u + 0x201) == 0x1e);
}

// The program's 1Ch, called at each of the timer's ticks: 18 of them in
// a second of the machine's time.
void testTimer() {
    Bytes code = {0xb8, 0x1c, 0x25, 0xba, 0x20, 0x01, 0xcd, 0x21,       // 1Ch's handler at 120h
                  0xfb, 0xf4, 0x80, 0x3e, 0x30, 0x01, 0x12, 0x72, 0xf8, // STI; HLT till [130h] is 18
                  0xa0, 0x30, 0x01, 0xb4, 0x4c, 0xcd, 0x21};
    code.resize(0x20, 0x90);
    code.insert(code.end(), {0x2e, 0xfe, 0x06, 0x30, 0x01, 0xcf}); // inc byte cs:[130h]; iret
    Machine t("timer", code);
    t.run(2);
    CHECK(t.exitCode() == 18);
    const double seconds = double(t.m->board().now()) / double(pc::kClockRate);
    CHECK(seconds > 0.9 && seconds < 1.1);
}

// 440 Hz for nine ticks, half a second, then off: as many rises, then quiet.
void testSpeaker() {
    Machine t("speaker", {0xb0, 0xb6, 0xe6, 0x43, 0xb8, 0x98, 0x0a, 0xe6, 0x42, 0x88, 0xe0, 0xe6, 0x42,
                          0xe4, 0x61, 0x0c, 0x03, 0xe6, 0x61, 0xfb, 0xb9, 0x09, 0x00, 0xf4, 0xe2, 0xfd,
                          0xe4, 0x61, 0x24, 0xfc, 0xe6, 0x61, 0xb8, 0x00, 0x4c, 0xcd, 0x21});
    t.run(1);
    CHECK(t.exitCode() == 0);
    std::vector<int16_t> sound;
    t.m->takeSound(sound);
    int rises = 0;
    for (size_t i = 2; i < sound.size(); i += 2)
        rises += sound[i - 2] < 0 && sound[i] >= 0;
    CHECK(rises > 200 && rises < 240);
    CHECK(sound.size() / 2 >= size_t(dos::RealMachine::kSoundRate) * 45 / 100);
}

// The BIOS's teletype on the screen, the mouse driver found by its reset,
// the model byte an AT's, and FFFF:0010h wrapping to 0 with A20 off.
void testBios() {
    Machine t("bios", {0xb8, 0x48, 0x0e, 0xcd, 0x10,                   // 'H' by 0Eh
                       0x31, 0xc0, 0xcd, 0x33, 0xa3, 0x00, 0x02,       // 33h's reset
                       0xb8, 0xff, 0xff, 0x8e, 0xc0,                   // es = FFFFh
                       0x26, 0xc6, 0x06, 0x10, 0x00, 0x5a,             // FFFF:0010h = 5Ah
                       0x31, 0xc0, 0x8e, 0xc0, 0x26, 0xa0, 0x00, 0x00, // al = 0000:0000h
                       0xb4, 0x4c, 0xcd, 0x21});
    const uint32_t mouse =
        uint32_t(t.byte(0xce) << 4 | t.byte(0xcf) << 12) + uint32_t(t.byte(0xcc) | t.byte(0xcd) << 8);
    CHECK(t.byte(mouse) != 0xcf);
    t.run(0.5);
    CHECK(t.exitCode() == 0x5a);
    const uint16_t psp = t.m->kernel().psp();
    CHECK(t.byte(psp * 16u + 0x200) == 0xff && t.byte(psp * 16u + 0x201) == 0xff);
    CHECK(t.byte(0xb8000) == 'H' && t.byte(0xffffe) == 0xfc);
    CHECK(!t.m->vga().frame().empty());
}

// The program's handler for the mouse's moves, set by 0Ch: called with a
// far call once the host's mouse moves, the program woken from HLT.
void testMouseHandler() {
    Bytes code = {0x31, 0xc0, 0xcd, 0x33,                   // reset
                  0xb8, 0x0c, 0x00, 0xb9, 0x01, 0x00, 0xba, // 0Ch, moves, at CS:130h
                  0x30, 0x01, 0x0e, 0x07, 0xcd, 0x33, 0xfb, 0xf4,
                  0x80, 0x3e, 0x40, 0x01, 0x00, 0x74, 0xf8, // HLT till [140h]
                  0xa0, 0x40, 0x01, 0xb4, 0x4c, 0xcd, 0x21};
    code.resize(0x30, 0x90);
    code.insert(code.end(), {0x2e, 0xfe, 0x06, 0x40, 0x01, 0xcb}); // inc byte cs:[140h]; retf
    Machine t("mouse", code);
    t.run(0.2);
    CHECK(!t.m->ended());
    t.m->mouse().move(0.9, 0.9);
    t.run(0.2);
    CHECK(t.exitCode() == 1);
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.real_machine", {
                                           {"key", [](const std::filesystem::path &) { testKey(); }},
                                           {"timer", [](const std::filesystem::path &) { testTimer(); }},
                                           {"speaker", [](const std::filesystem::path &) { testSpeaker(); }},
                                           {"bios", [](const std::filesystem::path &) { testBios(); }},
                                           {"mouse handler", [](const std::filesystem::path &) { testMouseHandler(); }},
                                       });
