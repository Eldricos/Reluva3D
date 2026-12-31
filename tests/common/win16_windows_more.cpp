// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The part of Windows 3.1's USER that class libraries such as MFC build on:
// windows given other procedures and memory of their own, hooks, menus and
// strings from resources, dialogs without a loop, and buttons the program
// draws.
//
//   reluva-tests common.unit.win16_windows_more

#include "tests/support/test.h"
#include "tests/support/win16_watched.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::x86::win16;
using Desk = test::Win16Watched;
using Template = test::DialogTemplate;
using test::Long;
using test::Seen;
using x86::FarPointer;
using x86::wordPair;
namespace stdfs = std::filesystem;

constexpr uint32_t kGray = 0xc0c0c0;
constexpr uint32_t kRed = 0x0000ff;
constexpr uint32_t kBlue = 0xff0000;
constexpr uint32_t kFramed = kCaption | kSystemMenu | kThickFrame;

FarPointer rectAt(Desk &d, const Rect &r) {
    const FarPointer at = d.room(8);
    x86::writeRect16(d.cpu, at, r);
    return at;
}

void testWords() {
    Desk d;
    d.addWatched("Watched");
    // A class like another, but with six bytes of the program's to a window.
    const FarPointer c = d.room(26);
    CHECK(d.userCall("GetClassInfo", 0, "watched", Long{c}) && d.cpu.read16(c + 10) == d.instance());
    CHECK(!d.userCall("GetClassInfo", 0, "Unknown", Long{c}));
    d.cpu.write16(c + 8, 6);
    d.cpu.write32(c + 22, d.text("Roomy"));
    CHECK(d.userCall("RegisterClass", Long{c}));

    const uint16_t w = d.create("Roomy", "", kFramed | kVisible, Rect(0, 0, 200, 150));
    CHECK(d.call("USER", "SetWindowLong", w, 0, Long{0x12345678}) == 0);
    CHECK(d.userCall("SetWindowWord", w, 4, 77) == 0 && d.userCall("GetWindowWord", w, 4) == 77);
    CHECK(d.call("USER", "GetWindowLong", w, 0) == 0x12345678 && d.userCall("GetWindowWord", w, 2) == 0x1234);
    CHECK(!d.call("USER", "SetWindowLong", w, 4, Long{1}) && d.userCall("GetWindowWord", w, 4) == 77); // past the end
    CHECK(d.call("USER", "GetWindowLong", w, -16) & kVisible && d.userCall("GetWindowWord", w, -6) == d.instance());

    const uint16_t child = d.create("Watched", "", kChild | kVisible, Rect(0, 0, 50, 50), w, 12);
    const uint16_t inside = d.create("Watched", "", kChild | kVisible, Rect(0, 0, 20, 20), child, 13);
    const uint16_t owned = d.create("Watched", "", kPopup | kVisible, Rect(50, 50, 90, 90), w);
    CHECK(d.userCall("GetDlgCtrlID", child) == 12 && d.userCall("GetWindowWord", child, -12) == 12);
    CHECK(d.userCall("SetWindowWord", child, -12, 14) == 12 && d.userCall("GetDlgCtrlID", child) == 14);
    CHECK(d.userCall("GetParent", child) == w && d.userCall("GetParent", owned) == w && !d.userCall("GetParent", w));
    CHECK(d.userCall("IsChild", w, inside) && !d.userCall("IsChild", w, w) && !d.userCall("IsChild", w, owned));
    CHECK(d.userCall("GetLastActivePopup", w) == owned && d.userCall("GetLastActivePopup", owned) == owned);
    d.userCall("SetActiveWindow", w);
    CHECK(d.userCall("GetActiveWindow") == w && d.userCall("GetLastActivePopup", w) == w);
    const FarPointer name = d.room(20);
    CHECK(d.userCall("GetClassName", w, Long{name}, 20) == 5 && d.cpu.string(name) == "Roomy");
    CHECK(d.userCall("GetWindowTask", w) && d.userCall("GetWindowTask", w) == d.userCall("GetWindowTask", child));
    CHECK(!d.userCall("GetWindowTask", 0x7777));

    // A window's own procedure, which passes on what it doesn't want.
    int kept = 0;
    uint32_t before = 0;
    const FarPointer other = d.procedure([&](uint16_t h, uint16_t m, uint16_t p, uint32_t l) -> uint32_t {
        if (m == kUser)
            return uint32_t(++kept);
        return d.call("USER", "CallWindowProc", Long{before}, h, m, p, Long{l});
    });
    before = d.call("USER", "SetWindowLong", w, -4, Long{other});
    d.seen.clear();
    CHECK(d.call("USER", "SendMessage", w, kUser, 0, Long{0}) == 1 && d.seen.empty());
    d.userCall("SendMessage", w, kUser + 1, 3, Long{4});
    CHECK(d.count(kUser + 1, w) == 1 && d.last(kUser + 1).word == 3 && d.last(kUser + 1).data == 4);
    CHECK(d.call("USER", "SetWindowLong", w, -4, Long{before}) == other);
    // Windows' own controls too.
    const uint16_t button = d.create("BUTTON", "&Go", kChild | kVisible, Rect(60, 0, 100, 20), w, 15);
    before = d.call("USER", "SetWindowLong", button, -4, Long{other});
    CHECK(d.titleOf(button) == "&Go" && d.call("USER", "SendMessage", button, kUser, 0, Long{0}) == 2);
}

void testPlaces() {
    Desk d;
    d.addWatched("Red", d.brush(kRed));
    d.addWatched("Blue", d.brush(kBlue));
    const uint16_t w = d.create("Red", "", kPopup | kVisible, Rect(0, 0, 200, 150));
    const uint16_t one = d.create("Blue", "", kChild | kVisible, Rect(0, 0, 10, 10), w);
    const uint16_t two = d.create("Blue", "", kChild | kVisible, Rect(20, 0, 30, 10), w);

    // Several moves at once, which nothing sees before the last.
    const uint16_t moves = d.userCall("BeginDeferWindowPos", 2);
    CHECK(d.userCall("DeferWindowPos", moves, one, 0, 50, 50, 20, 20, kNoOrder | kNoActivate) == moves);
    CHECK(d.userCall("DeferWindowPos", moves, two, 0, 80, 50, 20, 20, kNoOrder | kNoActivate) == moves);
    CHECK(moves && d.rectOf(one) == Rect(0, 0, 10, 10));
    CHECK(d.userCall("EndDeferWindowPos", moves) && !d.userCall("EndDeferWindowPos", moves));
    CHECK(d.rectOf(one) == Rect(50, 50, 70, 70) && d.rectOf(two) == Rect(80, 50, 100, 70));
    CHECK(!d.userCall("DeferWindowPos", moves, one, 0, 0, 0, 1, 1, 0));

    // A frame for the inside a program wants: a border of 4, a caption, a menu.
    const FarPointer r = rectAt(d, Rect(0, 0, 100, 100));
    d.userCall("AdjustWindowRect", Long{r}, Long{kFramed}, 0);
    CHECK(x86::readRect16(d.cpu, r) == Rect(-4, -23, 104, 104));
    x86::writeRect16(d.cpu, r, Rect(0, 0, 100, 100));
    d.userCall("AdjustWindowRect", Long{r}, Long{kFramed}, 1);
    CHECK(x86::readRect16(d.cpu, r) == Rect(-4, -42, 104, 104));

    // One that's disabled hasn't the focus.
    d.settle();
    d.userCall("SetFocus", one);
    CHECK(!d.userCall("EnableWindow", one, 0) && d.userCall("EnableWindow", one, 0) && !d.userCall("GetFocus"));
    CHECK(d.count(kEnable, one) == 1 && d.call("USER", "GetWindowLong", one, -16) & kDisabled);
    CHECK(d.userCall("EnableWindow", one, 1) && !(d.call("USER", "GetWindowLong", one, -16) & kDisabled));

    // What's drawn on a window's context, its frame's included.
    const uint16_t framed = d.create("Red", "", kFramed | kVisible, Rect(200, 100, 320, 200));
    d.settle();
    const uint16_t whole = d.userCall("GetWindowDC", framed);
    d.userCall("FrameRect", whole, Long{rectAt(d, Rect(0, 0, 120, 100))}, d.brush(kBlue));
    d.userCall("ReleaseDC", framed, whole);
    CHECK(d.pixel(200, 100) == kBlue && d.pixel(319, 199) == kBlue && d.pixel(201, 101) != kBlue);

    // Bars that are shown and hidden take their room from the inside.
    const Rect inside = d.rectOf(framed, "GetClientRect");
    d.userCall("ShowScrollBar", framed, 1, 1);
    CHECK(d.rectOf(framed, "GetClientRect").width() == inside.width() - (kScrollBarSize - 1)); // a line is shared
    const Rect side = d.rectOf(framed);
    const uint32_t line = d.pixel(200, 100);
    CHECK(d.pixel(side.right - kFrameSize, 150) == line && d.pixel(side.right - kFrameSize - 1, 150) != line);
    CHECK(d.pixel(side.right - kFrameSize - kScrollBarSize + 1, 150) == line);
    d.userCall("ShowScrollBar", framed, 3, 0);
    CHECK(d.rectOf(framed, "GetClientRect") == inside);

    // Redrawn at once with its children, or taken as drawn.
    d.settle();
    d.seen.clear();
    CHECK(d.userCall("RedrawWindow", w, Long{0}, 0, 0x1 | 0x4 | 0x80 | 0x100));
    CHECK(d.count(kPaint, w) == 1 && d.count(kPaint, one) == 1 && d.count(kPaint, two) == 1);
    d.userCall("RedrawWindow", w, Long{0}, 0, 0x1 | 0x40);
    d.userCall("ValidateRect", w, Long{0});
    d.settle();
    CHECK(d.count(kPaint) == 3);
}

void testRects() {
    Desk d;
    const FarPointer r = d.room(8);
    d.userCall("SetRect", Long{r}, 1, 2, 30, 40);
    d.userCall("OffsetRect", Long{r}, -1, 3);
    d.userCall("InflateRect", Long{r}, 2, -1);
    CHECK(x86::readRect16(d.cpu, r) == Rect(-2, 6, 31, 42));
    const FarPointer copy = d.room(8);
    d.userCall("CopyRect", Long{copy}, Long{r});
    CHECK(x86::readRect16(d.cpu, copy) == Rect(-2, 6, 31, 42));
    d.userCall("SetRectEmpty", Long{copy});
    CHECK(x86::readRect16(d.cpu, copy) == Rect());
}

void testHooks() {
    Desk d;
    d.addWatched("Watched");
    std::vector<std::string> calls;
    const auto hook = [&](const char *name,
                          std::function<uint32_t(uint16_t code, uint16_t word, FarPointer data)> does) {
        return d.cpu.addNative("test hook", [&calls, name, does = std::move(does)](x86::Cpu16 &c) {
            calls.emplace_back(name);
            const uint32_t result = does(c.arg16(6), c.arg16(4), c.arg32(0));
            c.set16(x86::Cpu16::AX, uint16_t(result));
            c.set16(x86::Cpu16::DX, uint16_t(result >> 16));
            return uint16_t(8);
        });
    };
    const auto add = [&](int kind, FarPointer procedure) {
        return d.call("USER", "SetWindowsHookEx", kind, Long{procedure}, int(d.instance()), 0);
    };

    // As a window is made, one may refuse it. It hears of it before the
    // window does.
    bool refuses = false;
    uint16_t made = 0;
    const uint32_t creation = add(kHookCreation, hook("creation", [&](uint16_t code, uint16_t word, FarPointer data) {
                                      made = word;
                                      CHECK(code == 3 && d.count(kNcCreate, word) == 0);
                                      const FarPointer about = d.cpu.read32(data);
                                      CHECK(x86::signedWord(d.cpu.read16(about + 10)) == 30); // the height
                                      return uint32_t(refuses);
                                  }));
    const uint16_t w = d.create("Watched", "", kPopup | kVisible, Rect(10, 10, 50, 40));
    CHECK(creation && w && made == w && calls == std::vector<std::string>{"creation"});
    refuses = true;
    CHECK(!d.create("Watched", "", kPopup, Rect(10, 10, 50, 40)) && !d.count(kNcCreate, made));
    CHECK(d.userCall("UnhookWindowsHookEx", Long{creation}) && !d.userCall("UnhookWindowsHookEx", Long{creation}));
    d.settle();

    // Before each message that's sent; the last added first, which calls the others.
    calls.clear();
    Seen sent;
    const uint32_t first =
        add(kHookCallProcedure, hook("first", [&](uint16_t, uint16_t, FarPointer data) {
                sent = {d.cpu.read16(data + 8), d.cpu.read16(data + 6), d.cpu.read16(data + 4), d.cpu.read32(data)};
                return 0u;
            }));
    uint32_t second = 0;
    second = add(kHookCallProcedure, hook("second", [&](uint16_t code, uint16_t word, FarPointer data) {
                     return d.call("USER", "CallNextHookEx", Long{second}, code, word, Long{data});
                 }));
    d.userCall("SendMessage", w, kUser + 1, 5, Long{0x60007});
    CHECK((calls == std::vector<std::string>{"second", "first"}));
    CHECK(sent.window == w && sent.message == kUser + 1 && sent.word == 5 && sent.data == 0x60007);
    d.userCall("UnhookWindowsHookEx", Long{second});
    d.userCall("UnhookWindowsHookEx", Long{first});

    // As a message is given out, which it may change; Windows 3.0's way.
    const FarPointer changes = hook("get", [&](uint16_t, uint16_t removed, FarPointer data) {
        if (removed && d.cpu.read16(data + 2) == kUser)
            d.cpu.write16(data + 2, kUser + 2);
        return 0u;
    });
    CHECK(!d.call("USER", "SetWindowsHook", kHookGetMessage, Long{changes}));
    d.userCall("PostMessage", w, kUser, 0, Long{0});
    d.seen.clear();
    d.settle();
    CHECK(d.count(kUser) == 0 && d.count(kUser + 2) == 1);
    CHECK(d.userCall("UnhookWindowsHook", kHookGetMessage, Long{changes}));
    uint32_t result = 0;
    CHECK(d.tryCall(result, "USER", "SetWindowsHookEx", 2, Long{changes}, 0, 0)); // the keyboard's
}

void testStrings() {
    test::Bytes strings;
    for (int i = 0; i < 16; ++i)
        test::addName(strings, i == 3 ? "Third" : i == 15 ? "Last" : "");
    Desk d({{.type = 6, .id = 2, .data = strings}});
    const FarPointer s = d.room(20);
    CHECK(d.userCall("LoadString", int(d.instance()), 19, Long{s}, 20) == 5 && d.cpu.string(s) == "Third");
    CHECK(d.userCall("LoadString", int(d.instance()), 31, Long{s}, 3) == 2 && d.cpu.string(s) == "La");
    CHECK(!d.userCall("LoadString", int(d.instance()), 18, Long{s}, 20) && d.cpu.string(s).empty());
    CHECK(!d.userCall("LoadString", int(d.instance()), 5, Long{s}, 20));

    const auto order = [&d](const char *function, const char *a, const char *b) {
        return x86::signedWord(d.userCall(function, a, b));
    };
    CHECK(order("lstrcmp", "ant", "Bee") < 0 && order("lstrcmp", "Bee", "ant") > 0);
    CHECK(order("lstrcmp", "ant", "Ant") < 0 && order("lstrcmpi", "ANT", "ant") == 0);
    CHECK(order("lstrcmpi", "ant", "ants") < 0 && order("lstrcmp", "ant", "ant") == 0);
    const FarPointer word = d.text("caf\xe9 \xf7 1a");
    CHECK(d.call("USER", "AnsiUpper", Long{word}) == word && d.cpu.string(word) == "CAF\xc9 \xf7 1A");
    CHECK(d.call("USER", "AnsiUpper", Long{'q'}) == 'Q');
}

// A menu as resources have it.
struct Resource {
    test::Bytes bytes;
    Resource &word(uint32_t v) {
        test::add16(bytes, v);
        return *this;
    }
    Resource &string(const std::string &s) {
        bytes.insert(bytes.end(), s.c_str(), s.c_str() + s.size() + 1);
        return *this;
    }
};

void testMenus() {
    constexpr uint32_t kLast = 0x80;
    Resource menu;
    menu.word(0).word(0);
    menu.word(kSubmenu).string("&File").word(0).word(101).string("&Open").word(0).word(0).string("");
    menu.word(kGrayed | kLast).word(102).string("E&xit");
    menu.word(kLast).word(103).string("&Help");
    Desk d({{.type = 4, .id = 5, .data = menu.bytes}});

    const uint16_t m = d.userCall("LoadMenu", int(d.instance()), Long{5});
    const uint16_t file = d.userCall("GetSubMenu", m, 0);
    CHECK(m && d.userCall("GetMenuItemCount", m) == 2 && d.userCall("GetMenuItemCount", file) == 3);
    CHECK(d.userCall("GetMenuItemID", m, 0) == 0xffff && d.userCall("GetMenuItemID", m, 1) == 103);
    CHECK(d.userCall("GetMenuItemID", file, 2) == 102 && !d.userCall("GetSubMenu", m, 1));
    CHECK(d.userCall("EnableMenuItem", m, 102, 0) == kGrayed && d.userCall("EnableMenuItem", m, 102, kGrayed) == 0);
    CHECK(d.userCall("EnableMenuItem", m, 999, 0) == 0xffff && !d.userCall("LoadMenu", int(d.instance()), Long{6}));

    // A class's menu is its windows'.
    d.addWatched("Watched");
    const FarPointer c = d.room(26);
    d.userCall("GetClassInfo", 0, "Watched", Long{c});
    d.cpu.write32(c + 18, 5);
    d.cpu.write32(c + 22, d.text("Menus"));
    CHECK(d.userCall("RegisterClass", Long{c}));
    const uint16_t w = d.create("Menus", "", kFramed | kVisible, Rect(0, 0, 200, 150));
    const uint16_t own = d.userCall("GetMenu", w);
    CHECK(own && own != m && d.userCall("GetMenuItemID", own, 1) == 103);
    CHECK(d.rectOf(w, "GetClientRect").height() == 150 - 2 * 4 - 19 - 19);
    // A submenu goes with its item, and the bar's drawn again when asked.
    const uint16_t under = d.userCall("GetSubMenu", own, 0);
    CHECK(d.userCall("DeleteMenu", own, 0, int(kByPosition)) && d.userCall("GetMenuItemCount", under) == 0xffff);
    d.userCall("DrawMenuBar", w);
    d.settle();
    d.user.key(kKeyAlt, 0, true);
    d.press('H');
    d.user.key(kKeyAlt, 0, false);
    d.settle();
    CHECK(d.last(kCommand).word == 103);
}

test::TestResource dialog(uint32_t style) {
    Template t(style | kCaption | 0x80, 4, Rect(5, 5, 125, 85), "Tools");
    t.control(Template::kEdit, 10, Template::kTabStop | kBorder, Rect(4, 4, 64, 16), "");
    t.control(Template::kButton, 1, Template::kTabStop | 1, Rect(4, 64, 44, 78), "OK");
    t.control(Template::kButton, 2, Template::kTabStop, Rect(48, 64, 88, 78), "&Cancel");
    t.control(Template::kButton, 20, Template::kTabStop | 0xb, Rect(92, 64, 116, 78), "");
    return {.type = 5, .id = 3, .data = t.bytes};
}

void testModelessDialogs() {
    Desk d({dialog(kPopup | kVisible)});
    d.addWatched("Watched");
    const uint16_t w = d.create("Watched", "", kPopup | kVisible, Rect(0, 0, 300, 200));
    std::vector<uint16_t> commands;
    int drawn = 0;
    uint16_t back = 0;
    const FarPointer answers = d.procedure([&](uint16_t h, uint16_t m, uint16_t p, uint32_t l) -> uint32_t {
        if (m == kDrawItem)
            ++drawn;
        if (m == kControlColor && l >> 16 == 4)
            return back;
        if (m == kCommand && !(l >> 16 & 0xff00))
            commands.push_back(p);
        if (m != kUser)
            return m == kInitDialog;
        d.call("USER", "SetWindowLong", h, 0, Long{0x20001}); // what the message gives back
        return 1;
    });
    back = d.brush(kRed);
    const uint16_t box = d.userCall("CreateDialog", int(d.instance()), Long{3}, w, Long{answers});
    CHECK(box && d.userCall("IsWindowVisible", box) && d.titleOf(box) == "Tools");
    CHECK(!(d.call("USER", "GetWindowLong", w, -16) & kDisabled)); // the program goes on
    CHECK(d.call("USER", "SendMessage", box, kUser, 0, Long{0}) == 0x20001);
    CHECK(d.call("USER", "GetWindowLong", box, 4) == answers);
    d.settle();
    const Rect at = d.rectOf(box);
    CHECK(drawn > 0 && d.pixel(at.right - 8, at.top + 40) == kRed);

    // The program's own loop passes messages on: Tab, Enter and Esc work.
    const uint16_t edit = d.userCall("GetDlgItem", box, 10);
    CHECK(d.userCall("GetFocus") == edit);
    CHECK(d.userCall("GetDlgCtrlID", d.userCall("GetNextDlgTabItem", box, edit, 0)) == 1);
    CHECK(d.userCall("GetDlgCtrlID", d.userCall("GetNextDlgTabItem", box, edit, 1)) == 20);
    const FarPointer m = d.room(18);
    const auto loop = [&] {
        while (d.userCall("PeekMessage", Long{m}, 0, 0, 0, 1))
            if (!d.userCall("IsDialogMessage", box, Long{m})) {
                d.userCall("TranslateMessage", Long{m});
                d.userCall("DispatchMessage", Long{m});
            }
    };
    d.press('A');
    d.press(kKeyEnter);
    d.press(kKeyTab);
    d.press(kKeyTab);
    d.press(kKeySpace);
    d.press(kKeyEscape);
    loop();
    CHECK(d.titleOf(edit) == "a" && (commands == std::vector<uint16_t>{1, 2, 2}));

    // A hook sees them first, and may keep them.
    int filtered = 0;
    const FarPointer keeps = d.cpu.addNative("test hook", [&](x86::Cpu16 &c) {
        const uint16_t message = d.cpu.read16(c.arg32(0) + 2);
        filtered += message == kKeyDown;
        c.set16(x86::Cpu16::AX, message == kKeyDown);
        c.set16(x86::Cpu16::DX, 0);
        return uint16_t(8);
    });
    const uint32_t hook = d.call("USER", "SetWindowsHookEx", kHookMessageFilter, Long{keeps}, 0, 0);
    d.press(kKeyEnter);
    loop();
    CHECK(filtered == 1 && commands.size() == 3);
    d.userCall("UnhookWindowsHookEx", Long{hook});

    // For another window's messages it says no.
    d.userCall("PostMessage", w, kUser, 0, Long{0});
    CHECK(d.userCall("PeekMessage", Long{m}, w, kUser, kUser, 1) && !d.userCall("IsDialogMessage", box, Long{m}));
    CHECK(d.userCall("DestroyWindow", box) && !d.userCall("GetWindowTask", edit));
}

// As a child of another window, and one with a loop from a template in memory.
void testOtherDialogs() {
    Desk d({dialog(kChild | kVisible)});
    d.addWatched("Watched");
    const uint16_t w = d.create("Watched", "", kPopup | kVisible, Rect(20, 20, 320, 220));
    const FarPointer answers = d.procedure([&](uint16_t h, uint16_t m, uint16_t, uint32_t) -> uint32_t {
        if (m == kInitDialog && !d.steps.empty())
            d.userCall("PostMessage", h, kUser, 0, Long{0});
        if (m == kUser)
            d.userCall("EndDialog", h, 6);
        return m == kUser;
    });
    const uint16_t box = d.userCall("CreateDialog", int(d.instance()), Long{3}, w, Long{answers});
    CHECK(box && d.userCall("GetParent", box) == w && d.userCall("IsChild", w, box));
    CHECK(d.rectOf(box).left == 20 + 10 && d.userCall("GetActiveWindow") == w);

    const test::Bytes data = dialog(kPopup).data;
    const auto memory = uint16_t(d.call("KERNEL", "GlobalAlloc", 0x42, Long{uint32_t(data.size())}));
    const auto at = d.call("KERNEL", "GlobalLock", memory);
    std::memcpy(d.cpu.at(at, uint32_t(data.size())), data.data(), data.size());
    d.steps = {[] {}};
    CHECK(d.userCall("DialogBoxIndirect", int(d.instance()), memory, w, Long{answers}) == 6);
}

void testOwnButtons() {
    Desk d;
    d.addWatched("Watched");
    const uint16_t w = d.create("Watched", "", kPopup | kVisible, Rect(0, 0, 200, 150));
    const uint16_t button = d.create("BUTTON", "", kChild | kVisible | 0xb, Rect(20, 30, 60, 50), w, 9);
    d.settle();
    // DRAWITEMSTRUCT: what it is, its number, an item's, why, how it is, and where.
    struct Drawn {
        uint16_t type = 0;
        uint16_t id = 0;
        uint16_t action = 0;
        uint16_t state = 0;
        uint16_t window = 0;
        Rect at;
        bool operator==(const Drawn &) const = default;
    };
    std::vector<Drawn> drawn;
    const FarPointer draws = d.procedure([&](uint16_t h, uint16_t m, uint16_t p, uint32_t l) -> uint32_t {
        if (m == kDrawItem) {
            const auto word = [&](uint32_t i) { return d.cpu.read16(l + i * 2); };
            drawn.push_back({word(0), word(1), word(3), word(4), word(5), x86::readRect16(d.cpu, l + 14)});
            const uint16_t color = d.brush(word(4) & 1 ? kRed : kBlue);
            d.userCall("FillRect", int(word(6)), Long{l + 14}, color);
            return 1;
        }
        if (m == kCommand)
            d.seen.push_back({h, m, p, l});
        return d.defaultFor(h, m, p, l);
    });
    d.call("USER", "SetWindowLong", w, -4, Long{draws});
    const Rect all(0, 0, 40, 20);
    d.userCall("InvalidateRect", button, Long{0}, 1);
    d.settle();
    CHECK((drawn == std::vector<Drawn>{{4, 9, 1, 0, button, all}}) && d.pixel(20, 30) == kBlue);

    d.user.mouseMove(Point(30, 40));
    d.user.mouseButton(0, true);
    d.settle();
    CHECK(d.pixel(30, 40) == kRed && drawn.back() == (Drawn{4, 9, 2, 0x11, button, all}));
    d.user.mouseButton(0, false);
    d.settle();
    CHECK(d.pixel(30, 40) == kBlue && d.count(kCommand) == 1 && d.last(kCommand).data == wordPair(button, 0));
    d.userCall("EnableWindow", button, 0);
    d.settle();
    CHECK(drawn.back().state == 4);
}

void testClicksAndFocus() {
    Desk d;
    d.addWatched("Watched");
    const uint16_t w = d.create("Watched", "", kPopup | kVisible, Rect(10, 10, 210, 160));
    const uint16_t child = d.create("Watched", "", kChild | kVisible, Rect(20, 20, 80, 80), w);
    const uint16_t inside = d.create("Watched", "", kChild | kVisible, Rect(5, 5, 25, 25), child);
    d.settle();
    d.seen.clear();
    // Every window that the clicked one is in hears of it, from its own corner.
    d.click(Point(40, 40));
    d.settle();
    CHECK(d.count(kParentNotify) == 2 && d.count(kParentNotify, inside) == 0);
    CHECK(d.last(kParentNotify).window == w && d.last(kParentNotify).word == kLeftDown);
    CHECK(d.last(kParentNotify).data == wordPair(30, 30) && d.last(kLeftDown).window == inside);

    // A window has the focus when it's active, though its procedure keeps
    // WM_ACTIVATE to itself.
    d.addClass("Keeps", [&d](uint16_t h, uint16_t m, uint16_t p, uint32_t l) {
        return m == kActivate ? 0 : d.defaultFor(h, m, p, l);
    });
    const uint16_t other = d.create("Keeps", "", kPopup | kVisible, Rect(220, 10, 300, 90));
    CHECK(d.userCall("GetActiveWindow") == other && d.userCall("GetFocus") == other);
    CHECK(d.userCall("SetActiveWindow", w) == other && d.userCall("GetFocus") == w);

    // Messages for the program itself, and its wait for any.
    d.userCall("PostAppMessage", 0, kUser + 5, 1, Long{2});
    const FarPointer m = d.room(18);
    CHECK(d.userCall("PeekMessage", Long{m}, 0, 0, 0, 1) && !d.cpu.read16(m) && d.cpu.read16(m + 2) == kUser + 5);
    d.settle();
    int waited = 0;
    d.steps = {[&] { ++waited; },
               [&] {
                   ++waited;
                   d.user.mouseMove(Point(50, 60));
               }};
    d.userCall("WaitMessage");
    CHECK(waited == 2 && d.userCall("PeekMessage", Long{m}, 0, kMouseMove, kMouseMove, 1));
    CHECK(d.call("USER", "GetMessagePos") == wordPair(50, 60) && d.call("USER", "GetMessageTime") == d.time);
    CHECK(d.userCall("RegisterClipboardFormat", "Farm") == d.userCall("RegisterClipboardFormat", "FARM"));
    CHECK(d.userCall("GetFreeSystemResources", 0) > 50 && d.pixel(0, 0) == kGray);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.win16_windows_more",
                                        {
                                            {"words", [](const stdfs::path &) { testWords(); }},
                                            {"places", [](const stdfs::path &) { testPlaces(); }},
                                            {"rectangles", [](const stdfs::path &) { testRects(); }},
                                            {"hooks", [](const stdfs::path &) { testHooks(); }},
                                            {"strings", [](const stdfs::path &) { testStrings(); }},
                                            {"menus", [](const stdfs::path &) { testMenus(); }},
                                            {"modeless dialogs", [](const stdfs::path &) { testModelessDialogs(); }},
                                            {"other dialogs", [](const stdfs::path &) { testOtherDialogs(); }},
                                            {"own buttons", [](const stdfs::path &) { testOwnButtons(); }},
                                            {"clicks and focus", [](const stdfs::path &) { testClicksAndFocus(); }},
                                        });
