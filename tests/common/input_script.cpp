// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Input given to a hosted program by a script (docs/common/x86/windows.md,
// Input by a script): its steps read, and played into a window as the
// program's clock, its frames and the files it opens let them; and the
// process's windows listed in the order they were made.
//
//   reluva-tests common.unit.input_script

#include "emulation/x86/input_script.h"

#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "tests/support/test.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

using namespace reluva;

namespace {

struct Program {
    x86::Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};
    uint32_t msg = 0;

    uint32_t text(const std::string &s) {
        const uint32_t a = process.memory().alloc(uint32_t(s.size() + 1));
        cpu.writeString(a, s, uint32_t(s.size() + 1));
        return a;
    }
    uint32_t call(const char *dll, const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.provided(dll, name), args, r));
        return r;
    }
    // A popup window (no frame) of the class registered first, at x,y.
    uint32_t window(int x, int y, int w, int h) {
        return call("USER32.dll", "CreateWindowExA",
                    {0, text("Game"), 0, 0x80000000u, uint32_t(x), uint32_t(y), uint32_t(w), uint32_t(h), 0, 0, 0, 0});
    }
    // The next message: its window, number, wParam and lParam.
    std::array<uint32_t, 4> next() {
        if (!msg)
            msg = process.memory().alloc(28);
        if (!call("USER32.dll", "PeekMessageA", {msg, 0, 0, 0, 1}))
            return {0, 0, 0, 0};
        return {cpu.read32(msg), cpu.read32(msg + 4), cpu.read32(msg + 8), cpu.read32(msg + 12)};
    }

    Program() {
        const uint32_t proc = cpu.addNative("test!Proc", [](x86::Cpu &c) {
            c.reg[x86::Cpu::EAX] = c.arg(1) == 0x81 ? 1 : 0; // WM_NCCREATE goes on
            return 16u;
        });
        const uint32_t wc = process.memory().alloc(40);
        cpu.write32(wc + 4, proc);
        cpu.write32(wc + 36, text("Game"));
        CHECK(call("USER32.dll", "RegisterClassA", {wc}) != 0);
    }
};

void testParse() {
    x86::InputScript script;
    CHECK(!x86::InputScript::parse("size 1600x1200\n# a comment\nwait 2.5; frames 30\n"
                                   "file stl legal pc.bik\nkey esc; key f12 0.5; key a\n"
                                   "move 10,20; click 800,560 0.2\nhold f; release f\nmark the menu\nstop\n",
                                   script));
    CHECK(script.steps() == 13 && script.taken() == 0 && !script.stopped());
    for (const char *wrong :
         {"jump 3", "wait", "wait -1", "frames x", "size 1600", "key", "key escape", "click 800", "click 800,x", "file",
          "stop now", "key esc 1 2", "hold", "hold f 0.5", "release escape"}) {
        x86::InputScript bad;
        if (!x86::InputScript::parse(wrong, bad))
            test::fail(std::string("read as a script: ") + wrong);
    }
}

void testPlay() {
    Program p;
    // Input goes to the first window, as it is the program's main one.
    const uint32_t game = p.window(100, 50, 320, 200);
    const uint32_t other = p.window(0, 0, 100, 100);
    CHECK((p.process.windowHandles() == std::vector<uint32_t>{game, other}));
    while (p.next()[1]) {}

    x86::InputScript script;
    CHECK(!x86::InputScript::parse("size 640x400; file intro.bik; frames 2; key esc; wait 1\n"
                                   "click 320,200 0.5; file menu.xml; mark menu; stop; mark after",
                                   script));
    script.window = [&] { return game; };
    std::vector<std::string> taken;
    script.onStep = [&](uint64_t ms, const std::string &step) { taken.push_back(std::to_string(ms) + " " + step); };

    uint64_t now = 0;
    script.tick(p.process, now);
    CHECK(script.taken() == 1); // size, and waiting on the file
    script.fileOpened("C:\\animations\\other.bik");
    script.tick(p.process, now);
    CHECK(script.taken() == 1);
    script.fileOpened("C:\\ANIMATIONS\\Intro.BIK");
    script.tick(p.process, now);
    CHECK(script.taken() == 2);
    script.framePresented();
    script.tick(p.process, now);
    CHECK(script.taken() == 2);
    script.framePresented();
    script.tick(p.process, now);
    auto m = p.next();
    CHECK(m[0] == game && m[1] == 0x100 && m[2] == 0x1b); // WM_KEYDOWN, VK_ESCAPE
    CHECK(script.taken() == 3);
    now += 100;
    script.tick(p.process, now);
    CHECK(p.next()[1] == 0x101 && script.taken() == 4);
    now += 999;
    script.tick(p.process, now);
    CHECK(script.taken() == 4);
    now += 1;
    script.tick(p.process, now);
    // At half the picture's size, the middle of the client area: 160,100
    // within it, 260,150 on the screen.
    CHECK(p.process.cursorX == 260 && p.process.cursorY == 150);
    m = p.next();
    CHECK(m[0] == game && m[1] == 0x200 && m[3] == (160 | 100u << 16));
    CHECK(p.next()[1] == 0x201 && p.next()[1] == 0);
    // The menu's file, opened before its step comes, counts for it.
    script.fileOpened("C:\\ui\\menu.xml");
    now += 500;
    script.tick(p.process, now);
    CHECK(p.next()[1] == 0x202);
    CHECK(script.stopped() && script.taken() == 9 && script.steps() == 10);
    CHECK(taken.size() == 9 && taken.front() == "0 size 640x400" && taken[5] == "1600 click 320,200 0.5" &&
          taken.back() == "1600 stop");
    script.tick(p.process, now + 1000);
    CHECK(script.taken() == 9); // nothing after the stop
}

// A key held through a click: down before the button, up after it, with
// no time of its own; and each input told as it's given.
void testHold() {
    Program p;
    const uint32_t game = p.window(0, 0, 320, 200);
    while (p.next()[1]) {}
    x86::InputScript script;
    CHECK(!x86::InputScript::parse("size 640x400; hold f; click 10,10 0.5; release f", script));
    std::vector<std::string> inputs;
    script.onInput = [&](const std::string &input) { inputs.push_back(input); };
    script.tick(p.process, 0);
    auto m = p.next();
    CHECK(m[0] == game && m[1] == 0x100 && m[2] == 'F'); // WM_KEYDOWN
    CHECK(p.next()[1] == 0x200 && p.next()[1] == 0x201 && p.next()[1] == 0 && script.taken() == 2);
    script.tick(p.process, 500);
    CHECK(p.next()[1] == 0x202);
    m = p.next();
    CHECK(m[1] == 0x101 && m[2] == 'F' && script.taken() == 4); // WM_KEYUP
    // Told in the script's own points, not the window's.
    CHECK((inputs == std::vector<std::string>{"key f down", "move 10,10", "button down", "button up", "key f up"}));
}

} // namespace

static const test::Suite kSuite("common.unit.input_script",
                                {
                                    {"parse", [](const std::filesystem::path &) { testParse(); }},
                                    {"hold", [](const std::filesystem::path &) { testHold(); }},
                                    {"play", [](const std::filesystem::path &) { testPlay(); }},
                                });
