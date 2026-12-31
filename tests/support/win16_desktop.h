// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A 16-bit Windows with a screen, for tests that call its functions as a
// program does, with window procedures written in C++.

#include "emulation/x86/win16_types.h"
#include "emulation/x86/win16_user.h"
#include "tests/support/ne_writer.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstring>
#include <deque>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::test {

/** A LONG or far pointer among a function's arguments; the others are words. */
struct Long {
    uint32_t value = 0;
};

class Win16Desktop {
public:
    /** What a window procedure or dialog procedure does. */
    using Procedure = std::function<uint32_t(uint16_t window, uint16_t message, uint16_t word, uint32_t data)>;

    x86::Cpu16 cpu{0x200000};
    x86::Win16Process process{cpu};
    x86::Win16Gdi gdi;
    x86::Win16User user{process, gdi};
    uint32_t time = 1000;
    // What happens when the program waits, one each time; then its timers are
    // due, and if there are none it's ended.
    std::deque<std::function<void()>> steps;

    explicit Win16Desktop(std::vector<TestResource> resources = {}, Point size = Point(320, 240))
        : gdi(process, size.x, size.y) {
        TestModule m;
        m.name = "TINY";
        m.flags = 2;
        m.autoData = 2;
        m.stack = 0x4000;
        m.segments = {{.data = {0xf4}}, {.data = Bytes(0x40), .flags = 1}};
        m.resources = std::move(resources);
        CHECK(!process.load(buildNe(m), "C:\\GAME\\TINY.EXE"));
        const uint16_t data = instance();
        CHECK(cpu.setSegment(x86::Cpu16::SS, data) && cpu.setSegment(x86::Cpu16::DS, data));
        cpu.set16(x86::Cpu16::SP, process.program()->stackTop);
        _scratch = process.memory().allocate(0x8000);
        user.clock = [this] { return time; };
        user.pump = [this](bool wait, int milliseconds) {
            if (!wait)
                return;
            if (!steps.empty()) {
                const auto step = std::move(steps.front());
                steps.pop_front();
                step();
            } else if (milliseconds >= 0) {
                time += uint32_t(milliseconds > 0 ? milliseconds : 1);
            } else {
                cpu.abort("nothing left to do");
            }
        };
    }

    uint16_t instance() { return process.program()->instance; }

    /** Zeroed memory for the program, good for the test. */
    x86::FarPointer room(uint16_t size) {
        const x86::FarPointer at = x86::farPointer(_scratch, _next);
        _next = uint16_t(_next + size + (size & 1));
        CHECK(_next < 0x8000);
        return at;
    }
    x86::FarPointer text(const std::string &s) {
        const x86::FarPointer at = room(uint16_t(s.size() + 1));
        std::memcpy(cpu.at(at, uint32_t(s.size() + 1)), s.c_str(), s.size() + 1);
        return at;
    }

    /** Calls one of Windows' functions, by `MODULE` and name; a string is passed as a pointer to a copy. */
    template<typename... A>
    uint32_t call(const char *module, const char *name, const A &...arguments) {
        uint32_t result = 0;
        const Error e = tryCall(result, module, name, arguments...);
        if (e)
            std::printf("  %s: %s\n", name, e.message.c_str());
        CHECK(!e);
        return result;
    }
    template<typename... A>
    Error tryCall(uint32_t &result, const char *module, const char *name, const A &...arguments) {
        std::vector<uint16_t> words;
        (add(words, arguments), ...);
        return cpu.call(process.loader().procedure(module, name), words, result);
    }
    template<typename... A>
    uint16_t userCall(const char *name, const A &...arguments) {
        return uint16_t(call("USER", name, arguments...));
    }

    /** A procedure for a class or a dialog; it's called with a window's four arguments. */
    x86::FarPointer procedure(Procedure does) {
        return cpu.addNative("test procedure", [does = std::move(does)](x86::Cpu16 &c) {
            const uint32_t result = does(c.arg16(8), c.arg16(6), c.arg16(4), c.arg32(0));
            c.set16(x86::Cpu16::AX, uint16_t(result));
            c.set16(x86::Cpu16::DX, uint16_t(result >> 16));
            return uint16_t(10);
        });
    }
    uint32_t defaultFor(uint16_t window, uint16_t message, uint16_t word, uint32_t data) {
        return call("USER", "DefWindowProc", window, message, word, Long{data});
    }
    /** Registers a class. `background` is a brush, or a system colour's number and 1. */
    void addClass(const char *name, Procedure does, uint16_t background = x86::win16::kColorWindow + 1,
                  uint16_t style = 0) {
        const x86::FarPointer c = room(26);
        cpu.write16(c, style);
        cpu.write32(c + 2, procedure(std::move(does)));
        cpu.write16(c + 10, instance());
        cpu.write16(c + 16, background);
        cpu.write32(c + 22, text(name));
        CHECK(userCall("RegisterClass", Long{c}));
    }
    uint16_t create(const char *name, const char *title, uint32_t style, const Rect &at, uint16_t parent = 0,
                    uint16_t menu = 0) {
        return userCall("CreateWindow", name, title, Long{style}, at.left, at.top, at.width(), at.height(), parent,
                        menu, instance(), Long{0});
    }

    /** Gives messages out until the program ends its loop; gives PostQuitMessage's number. */
    uint16_t run() {
        const x86::FarPointer m = room(18);
        uint32_t more = 1;
        while (!tryCall(more, "USER", "GetMessage", Long{m}, 0, 0, 0) && uint16_t(more)) {
            userCall("TranslateMessage", Long{m});
            userCall("DispatchMessage", Long{m});
        }
        return more ? uint16_t(0xffff) : cpu.read16(m + 4);
    }
    /** Gives out what there is, without waiting. */
    void settle() {
        const x86::FarPointer m = room(18);
        while (userCall("PeekMessage", Long{m}, 0, 0, 0, 1)) {
            userCall("TranslateMessage", Long{m});
            userCall("DispatchMessage", Long{m});
        }
    }
    void press(uint8_t key) {
        user.key(key, 0, true);
        user.key(key, 0, false);
    }
    void click(Point at) {
        user.mouseMove(at);
        user.mouseButton(0, true);
        user.mouseButton(0, false);
    }

    /** A pixel's colour on the screen, as 0x00bbggrr. */
    uint32_t pixel(int x, int y) const { return gdi.palette().colors()[gdi.screen().row(y)[x]] & 0xffffff; }
    /** GetWindowRect's or GetClientRect's answer. */
    Rect rectOf(uint16_t window, const char *function = "GetWindowRect") {
        const x86::FarPointer r = room(8);
        userCall(function, window, Long{r});
        return x86::readRect16(cpu, r);
    }
    /** What GetWindowText gives. */
    std::string titleOf(uint16_t window) {
        const x86::FarPointer s = room(100);
        userCall("GetWindowText", window, Long{s}, 100);
        return cpu.string(s);
    }

private:
    void add(std::vector<uint16_t> &words, int v) { words.push_back(uint16_t(v)); }
    void add(std::vector<uint16_t> &words, Long v) {
        words.push_back(uint16_t(v.value >> 16));
        words.push_back(uint16_t(v.value));
    }
    void add(std::vector<uint16_t> &words, const char *s) { add(words, Long{text(s)}); }

    uint16_t _scratch = 0;
    uint16_t _next = 0;
};

} // namespace reluva::test
