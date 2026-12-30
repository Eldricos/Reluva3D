// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Windows in UTF-16 (Win32Process::useUnicodeWindows): each test makes a
// window of each form, as a program does, and looks at what its procedure
// is given.

#include "emulation/x86/cpu.h"
#include "emulation/x86/wide_text.h"
#include "emulation/x86/win32.h"
#include "tests/support/pe_writer.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;

namespace {

constexpr const char *kUser = "USER32.dll";
constexpr uint32_t kWmCreate = 0x01;
constexpr uint32_t kWmSetText = 0x0c;
constexpr uint32_t kWmGetText = 0x0d;
constexpr uint32_t kWmNcCreate = 0x81;
constexpr uint32_t kWmChar = 0x102;
constexpr uint32_t kWmMenuChar = 0x120;
constexpr uint32_t kGwlWndProc = uint32_t(-4);
constexpr uint32_t kEuro = 0x20ac; // code page 1252's 0x80

// What a procedure was given: the message, its wParam, and its text in the
// procedure's own form.
struct Seen {
    uint32_t message = 0;
    uint32_t wParam = 0;
    std::string text;
};

struct Machine {
    x86::Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};
    int importers = 0;
    std::vector<Seen> narrowSeen;
    std::vector<Seen> wideSeen;
    uint32_t narrowProc = 0;
    uint32_t wideProc = 0;

    explicit Machine(bool unicode) {
        if (unicode)
            process.useUnicodeWindows();
        process.provideXpCalls();
        narrowProc = procedure("TEST!NarrowProc", false, narrowSeen);
        wideProc = procedure("TEST!WideProc", true, wideSeen);
    }
    // A window procedure that keeps what it's given; WM_GETTEXT's answer
    // is "Été", in its form.
    uint32_t procedure(const char *name, bool wide, std::vector<Seen> &seen) {
        return cpu.addNative(name, [wide, &seen](x86::Cpu &c) {
            const uint32_t message = c.arg(1);
            const uint32_t lParam = c.arg(3);
            Seen s{message, c.arg(2), {}};
            uint32_t result = 0;
            if (message == kWmSetText && lParam)
                s.text = wide ? x86::wideString(c, lParam) : c.string(lParam);
            if ((message == kWmCreate || message == kWmNcCreate) && lParam) {
                const uint32_t name = c.read32(lParam + 36);
                const uint32_t cls = c.read32(lParam + 40);
                s.text = wide ? x86::wideString(c, name) + "|" + x86::wideString(c, cls)
                              : c.string(name) + "|" + c.string(cls);
                result = message == kWmNcCreate ? 1 : 0;
            }
            if (message == kWmGetText && lParam && c.arg(2)) {
                const std::string answer = "\xc9t\xe9";
                if (wide)
                    x86::writeWide(c, lParam, answer, c.arg(2));
                else
                    c.writeString(lParam, answer, c.arg(2));
                result = 3;
            }
            seen.push_back(s);
            c.reg[x86::Cpu::EAX] = result;
            return 16u;
        });
    }
    uint32_t call(const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        if (!process.provides(kUser, name) && process.importable(kUser, name)) {
            test::TestPe pe;
            pe.imports = {{kUser, {name}}};
            const x86::Win32Process::Module *importer = nullptr;
            CHECK(!process.load("IMPORTS" + std::to_string(importers++) + ".dll", test::writePe(pe), importer));
        }
        CHECK(process.provides(kUser, name));
        CHECK(!cpu.call(process.provided(kUser, name), args, r));
        return r;
    }
    uint32_t block(uint32_t size) {
        const uint32_t a = process.memory().alloc(size);
        for (uint32_t i = 0; i < size; ++i)
            cpu.write8(a + i, 0);
        return a;
    }
    uint32_t text(const std::string &s) {
        const uint32_t a = block(uint32_t(s.size() + 1));
        cpu.writeString(a, s, uint32_t(s.size() + 1));
        return a;
    }
    uint32_t wide(const std::string &s) {
        const uint32_t a = block(uint32_t(2 * s.size() + 2));
        x86::writeWide(cpu, a, s, uint32_t(s.size() + 1));
        return a;
    }
    // A class of each form: WNDCLASSA's procedure at 4 and name at 36,
    // WNDCLASSEXW's at 8 and 40.
    void registerClasses() {
        const uint32_t narrow = block(40);
        cpu.write32(narrow + 4, narrowProc);
        cpu.write32(narrow + 36, text("NarrowClass"));
        CHECK(call("RegisterClassA", {narrow}) != 0);
        const uint32_t wideClass = block(48);
        cpu.write32(wideClass, 48);
        cpu.write32(wideClass + 8, wideProc);
        cpu.write32(wideClass + 40, wide("WideClass"));
        CHECK(call("RegisterClassExW", {wideClass}) != 0);
    }
    uint32_t create(const char *function, uint32_t cls, uint32_t title) {
        return call(function, {0, cls, title, 0, 0, 0, 100, 100, 0, 0, 0, 0});
    }
};

// Without the switch nothing is added and a W class's procedure gets
// narrow text, as before; with it, a window's form is its class's.
void testForms() {
    {
        Machine m(false);
        CHECK(!m.process.provides(kUser, "IsWindowUnicode"));
        m.registerClasses();
        const uint32_t w = m.create("CreateWindowExA", m.text("WideClass"), m.text("Caf\xe9"));
        CHECK(w && !m.process.windowUnicode(w));
        CHECK(!m.wideSeen.empty() && m.wideSeen[0].message == kWmNcCreate);
    }
    Machine m(true);
    m.registerClasses();
    const uint32_t narrow = m.create("CreateWindowExA", m.text("NarrowClass"), m.text("A"));
    const uint32_t wide = m.create("CreateWindowExW", m.wide("WideClass"), m.wide("B"));
    CHECK(narrow && wide);
    CHECK(m.call("IsWindowUnicode", {narrow}) == 0 && m.call("IsWindowUnicode", {wide}) == 1);
    CHECK(m.call("IsWindowUnicode", {0x1234}) == 0);
}

// Creation's names reach each procedure in its form, whichever form made
// the window.
void testCreation() {
    Machine m(true);
    m.registerClasses();
    CHECK(m.create("CreateWindowExA", m.text("WideClass"), m.text("Caf\xe9")) != 0);
    CHECK(m.wideSeen.size() >= 2 && m.wideSeen[0].message == kWmNcCreate && m.wideSeen[1].message == kWmCreate);
    CHECK(m.wideSeen[0].text == "Caf\xe9|WideClass" && m.wideSeen[1].text == "Caf\xe9|WideClass");
    CHECK(m.create("CreateWindowExW", m.wide("NarrowClass"), m.wide("Na\xefve")) != 0);
    CHECK(!m.narrowSeen.empty() && m.narrowSeen[0].text == "Na\xefve|NarrowClass");
}

// Text and characters sent across the forms, both ways; between windows of
// one form, as they are.
void testSending() {
    Machine m(true);
    m.registerClasses();
    const uint32_t narrow = m.create("CreateWindowExA", m.text("NarrowClass"), 0);
    const uint32_t wide = m.create("CreateWindowExW", m.wide("WideClass"), 0);
    m.narrowSeen.clear();
    m.wideSeen.clear();

    m.call("SendMessageA", {wide, kWmSetText, 0, m.text("Caf\xe9")});
    m.call("SendMessageW", {narrow, kWmSetText, 0, m.wide("Caf\xe9")});
    CHECK(m.wideSeen.back().text == "Caf\xe9" && m.narrowSeen.back().text == "Caf\xe9");

    m.call("SendMessageA", {wide, kWmChar, 0x80, 0});
    CHECK(m.wideSeen.back().wParam == kEuro);
    m.call("SendMessageW", {narrow, kWmChar, kEuro, 0});
    CHECK(m.narrowSeen.back().wParam == 0x80);
    m.call("SendMessageW", {wide, kWmChar, kEuro, 0});
    CHECK(m.wideSeen.back().wParam == kEuro);
    // WM_MENUCHAR: the character in the low word, the menu's flags above.
    m.call("SendMessageA", {wide, kWmMenuChar, 0x100e9, 0});
    CHECK(m.wideSeen.back().wParam == 0x100e9);
    m.call("SendMessageW", {narrow, kWmChar, 0x3b1, 0}); // alpha, which 1252 hasn't
    CHECK(m.narrowSeen.back().wParam == '?');

    // WM_GETTEXT: written in the procedure's form, read in the sender's; a
    // count of characters either way, cut to the room given.
    const uint32_t out = m.block(64);
    CHECK(m.call("SendMessageA", {wide, kWmGetText, 16, out}) == 3 && m.cpu.string(out) == "\xc9t\xe9");
    CHECK(m.call("SendMessageW", {narrow, kWmGetText, 16, out}) == 3 && x86::wideString(m.cpu, out) == "\xc9t\xe9");
    CHECK(m.call("SendMessageA", {wide, kWmGetText, 3, out}) == 2 && m.cpu.string(out) == "\xc9t");
}

// The queue: a character posted in one form and read in the other, then
// dispatched in the reader's.
void testQueue() {
    Machine m(true);
    m.registerClasses();
    const uint32_t narrow = m.create("CreateWindowExA", m.text("NarrowClass"), 0);
    const uint32_t wide = m.create("CreateWindowExW", m.wide("WideClass"), 0);
    const uint32_t msg = m.block(28);
    m.call("PostMessageA", {wide, kWmChar, 0x80, 0});
    CHECK(m.call("PeekMessageW", {msg, 0, 0, 0, 1}) == 1 && m.cpu.read32(msg + 8) == kEuro);
    m.call("DispatchMessageW", {msg});
    CHECK(m.wideSeen.back().message == kWmChar && m.wideSeen.back().wParam == kEuro);

    m.call("PostMessageW", {narrow, kWmChar, kEuro, 0});
    CHECK(m.call("PeekMessageA", {msg, 0, 0, 0, 1}) == 1 && m.cpu.read32(msg + 8) == 0x80);
    m.call("DispatchMessageA", {msg});
    CHECK(m.narrowSeen.back().wParam == 0x80);
    // Read in its own form, as it was posted; and dispatched across.
    m.call("PostMessageW", {narrow, kWmChar, kEuro, 0});
    CHECK(m.call("GetMessageW", {msg, 0, 0, 0}) == 1 && m.cpu.read32(msg + 8) == kEuro);
    m.call("DispatchMessageW", {msg});
    CHECK(m.narrowSeen.back().wParam == 0x80);
}

// Subclassing: SetWindowLongW's procedure takes UTF-16, and CallWindowProc
// turns a message for the procedure it calls; the default procedures keep
// the text whichever form gives it.
void testProcedures() {
    Machine m(true);
    m.registerClasses();
    const uint32_t w = m.create("CreateWindowExA", m.text("NarrowClass"), m.text("Old"));
    CHECK(m.call("SetWindowLongW", {w, kGwlWndProc, m.wideProc}) == m.narrowProc);
    CHECK(m.call("IsWindowUnicode", {w}) == 1);
    m.call("SendMessageA", {w, kWmSetText, 0, m.text("\xc0 la")});
    CHECK(m.wideSeen.back().text == "\xc0 la");
    m.call("CallWindowProcA", {m.wideProc, w, kWmChar, 0x80, 0});
    CHECK(m.wideSeen.back().wParam == kEuro);
    m.call("CallWindowProcW", {m.narrowProc, w, kWmSetText, 0, m.wide("\xc0 la")});
    CHECK(m.narrowSeen.back().text == "\xc0 la");

    const uint32_t out = m.block(64);
    CHECK(m.call("DefWindowProcW", {w, kWmSetText, 0, m.wide("Caf\xe9")}) == 1);
    CHECK(m.process.window(w)->title == "Caf\xe9");
    CHECK(m.call("DefWindowProcW", {w, kWmGetText, 16, out}) == 4 && x86::wideString(m.cpu, out) == "Caf\xe9");
    CHECK(m.call("DefWindowProcA", {w, kWmGetText, 16, out}) == 4 && m.cpu.string(out) == "Caf\xe9");
}

const test::Suite kSuite("common.unit.unicode_windows",
                         {
                             {"forms", [](const std::filesystem::path &) { testForms(); }},
                             {"creation", [](const std::filesystem::path &) { testCreation(); }},
                             {"sending", [](const std::filesystem::path &) { testSending(); }},
                             {"queue", [](const std::filesystem::path &) { testQueue(); }},
                             {"procedures", [](const std::filesystem::path &) { testProcedures(); }},
                         });

} // namespace
