// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Windows 3.1's MDI for 16-bit programs: a frame whose client window has the
// program's documents in it, one of them active, as the player switches
// between them, fills the frame with one and closes them.
//
//   reluva-tests common.unit.win16_documents

#include "tests/support/test.h"
#include "tests/support/win16_watched.h"

#include <cstdint>
#include <filesystem>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::x86::win16;
using test::Long;
using test::Seen;
using x86::FarPointer;
using x86::wordPair;

constexpr uint32_t kFramed = kCaption | kSystemMenu | kThickFrame | kMinimizeBox | kMaximizeBox;
constexpr uint16_t kFirst = 500; // the documents' numbers

enum DocumentMessage : uint16_t {
    kMdiCreate = 0x220,
    kMdiDestroy = 0x221,
    kMdiActivate = 0x222,
    kMdiRestore = 0x223,
    kMdiNext = 0x224,
    kMdiMaximize = 0x225,
    kMdiTile = 0x226,
    kMdiGetActive = 0x229,
    kMdiSetMenu = 0x230,
};

/** A frame with a menu of windows, and its client window. */
struct Documents : test::Win16Watched {
    uint16_t menu = userCall("CreateMenu");
    uint16_t windows = userCall("CreatePopupMenu");
    uint16_t frame = 0;
    uint16_t client = 0;

    explicit Documents(uint32_t clientStyle = 0) {
        addClass("Frame", [this](uint16_t w, uint16_t m, uint16_t p, uint32_t l) {
            seen.push_back({w, m, p, l});
            return call("USER", "DefFrameProc", w, client, m, p, Long{l});
        });
        addClass("Document", [this](uint16_t w, uint16_t m, uint16_t p, uint32_t l) {
            seen.push_back({w, m, p, l});
            return call("USER", "DefMDIChildProc", w, m, p, Long{l});
        });
        userCall("AppendMenu", windows, 0, 1, "&Close");
        userCall("AppendMenu", menu, int(kSubmenu), int(windows), "&Window");
        frame = create("Frame", "Farm", kFramed | kVisible, Rect(0, 0, 308, 230), 0, menu);
        const FarPointer about = room(4);
        cpu.write16(about, windows);
        cpu.write16(about + 2, kFirst);
        client = userCall("CreateWindow", "MDICLIENT", "", Long{kChild | kVisible | clientStyle}, 0, 0, 100, 100, frame,
                          0, int(instance()), Long{about});
        const Rect inside = rectOf(frame, "GetClientRect");
        userCall("SendMessage", frame, int(kSize), 0, Long{wordPair(inside.width(), inside.height())});
        settle();
    }
    uint32_t ask(uint16_t message, uint16_t word = 0, uint32_t data = 0) {
        return call("USER", "SendMessage", client, message, word, Long{data});
    }
    uint16_t open(const char *title, const Rect &at, uint32_t style = 0) {
        const FarPointer s = room(26);
        cpu.write32(s, text("Document"));
        cpu.write32(s + 4, text(title));
        cpu.write16(s + 8, instance());
        const int place[] = {at.left, at.top, at.width(), at.height()};
        for (uint32_t i = 0; i < 4; ++i)
            cpu.write16(s + 10 + i * 2, uint16_t(place[i]));
        cpu.write32(s + 18, style);
        return uint16_t(ask(kMdiCreate, 0, s));
    }
    uint16_t active() { return uint16_t(ask(kMdiGetActive)); }
    bool fills() { return ask(kMdiGetActive) >> 16; }
    int listed() { return int(userCall("GetMenuItemCount", windows)); }
    /** Chooses from the menu of windows by its letter. */
    void choose(uint8_t letter) {
        user.key(kKeyAlt, 0, true);
        press('W');
        user.key(kKeyAlt, 0, false);
        press(letter);
        settle();
    }
};

void testOpening() {
    Documents d;
    CHECK(d.rectOf(d.client, "GetClientRect") == d.rectOf(d.frame, "GetClientRect") && !d.active());
    const uint16_t one = d.open("Map", Rect(10, 10, 110, 90));
    CHECK(one && d.active() == one && !d.fills() && d.userCall("GetDlgCtrlID", one) == kFirst);
    CHECK(d.listed() == 3 && d.userCall("GetMenuItemID", d.windows, 2) == kFirst); // under a line
    const Rect inside = d.rectOf(d.client);
    CHECK(d.rectOf(one) == Rect(inside.left + 10, inside.top + 10, inside.left + 110, inside.top + 90));
    // It has a document's frame though the program asked for none.
    CHECK((d.call("USER", "GetWindowLong", one, -16) & kFramed) == kFramed);

    // The one before is told it's not active, and then the new one that it is.
    d.seen.clear();
    const uint16_t two = d.open("Edit", Rect(50, 40, 200, 140));
    std::vector<Seen> told;
    for (const Seen &s : d.seen)
        if (s.message == kMdiActivate)
            told.push_back(s);
    CHECK(told.size() == 2);
    told.resize(2);
    CHECK(told[0].window == one && !told[0].word && told[1].window == two && told[1].word == 1);
    CHECK(told[1].data == wordPair(two, one) && d.active() == two && d.userCall("GetTopWindow", d.client) == two);
    CHECK(d.listed() == 4 && d.userCall("GetMenuItemID", d.windows, 3) == kFirst + 1);
    CHECK(d.userCall("CheckMenuItem", d.windows, kFirst + 1, int(kChecked)) == kChecked);
    CHECK(d.userCall("CheckMenuItem", d.windows, int(kFirst), 0) == 0);

    // With no place of its own, each is a step from the one before.
    const FarPointer s = d.room(26);
    d.cpu.write32(s, d.text("Document"));
    d.cpu.write16(s + 8, d.instance());
    d.cpu.write16(s + 10, 0x8000);
    d.cpu.write16(s + 14, 0x8000);
    const auto third = uint16_t(d.ask(kMdiCreate, 0, s));
    CHECK(d.rectOf(third).left == inside.left + 2 * 23 && d.rectOf(third).width() == inside.width() * 3 / 4);
    CHECK(d.listed() == 5);

    // Closed: the next in front is active, and they're numbered again.
    d.userCall("SendMessage", third, int(kClose), 0, Long{0});
    CHECK(d.active() == two && d.listed() == 4 && !d.userCall("GetWindowTask", third));
    d.ask(kMdiDestroy, one);
    CHECK(d.active() == two && d.userCall("GetDlgCtrlID", two) == kFirst && d.listed() == 3);
    d.ask(kMdiDestroy, two);
    CHECK(!d.active() && d.listed() == 1);
}

void testSwitching() {
    Documents d;
    const uint16_t one = d.open("Map", Rect(0, 0, 100, 80));
    const uint16_t two = d.open("Edit", Rect(120, 0, 220, 80));
    d.settle();
    CHECK(d.userCall("GetFocus") == two);
    // By a click in it, and from the menu of windows.
    const Rect at = d.rectOf(one);
    d.click(Point(at.left + 50, at.top + 50));
    d.settle();
    CHECK(d.active() == one && d.userCall("GetFocus") == one && d.userCall("GetTopWindow", d.client) == one);
    d.choose('2');
    CHECK(d.active() == two);
    d.choose('1');
    CHECK(d.active() == one);
    d.ask(kMdiActivate, two);
    CHECK(d.active() == two);
    d.ask(kMdiActivate, one);
    CHECK(d.active() == one);
    d.ask(kMdiNext);
    CHECK(d.active() == two);
    d.ask(kMdiNext, 0, 1);
    CHECK(d.active() == one);

    // By the keys that a program's loop asks about: Ctrl+F6, and Ctrl+F4 to close.
    const FarPointer m = d.room(18);
    const auto loop = [&] {
        while (d.userCall("PeekMessage", Long{m}, 0, 0, 0, 1))
            if (!d.userCall("TranslateMDISysAccel", d.client, Long{m}))
                d.userCall("DispatchMessage", Long{m});
    };
    d.press(0x75);
    loop();
    CHECK(d.active() == one); // not without Ctrl
    d.user.key(kKeyControl, 0, true);
    d.press(0x75);
    loop();
    CHECK(d.active() == two);
    d.press(kKeyF4);
    d.user.key(kKeyControl, 0, false);
    loop();
    CHECK(d.active() == one && !d.userCall("GetWindowTask", two));
    // The frame passes the focus on to it.
    d.userCall("SetFocus", d.frame);
    CHECK(d.userCall("GetFocus") == one);
}

void testFilling() {
    Documents d;
    const uint16_t one = d.open("Map", Rect(0, 0, 100, 80));
    const uint16_t two = d.open("Edit", Rect(20, 0, 120, 80));
    // Its frame is outside the client area, and its name in the frame's caption.
    d.ask(kMdiMaximize, two);
    const Rect inside = d.rectOf(d.client);
    CHECK(d.fills() && d.rectOf(two, "GetClientRect") == Rect(0, 0, inside.width(), inside.height()));
    CHECK(d.rectOf(two).left == inside.left - kFrameSize);
    d.userCall("SetWindowPos", d.frame, 0, 0, 0, 280, 200, int(kNoMove | kNoOrder));
    const Rect smaller = d.rectOf(d.client);
    CHECK(smaller.width() == inside.width() - 28 && d.rectOf(two, "GetClientRect").width() == smaller.width());
    // Going to another fills the frame with that one, and restoring puts it back.
    d.ask(kMdiActivate, one);
    CHECK(d.active() == one && d.fills() && d.rectOf(two).width() == 100);
    d.ask(kMdiRestore, one);
    CHECK(!d.fills() && d.rectOf(one).width() == 100 && d.rectOf(one).left == smaller.left);

    // Another menu for the frame, with its own list of windows.
    const uint16_t menu = d.userCall("CreateMenu");
    const uint16_t windows = d.userCall("CreatePopupMenu");
    d.userCall("AppendMenu", menu, int(kSubmenu), int(windows), "&Other");
    CHECK(d.ask(kMdiSetMenu, 0, wordPair(menu, windows)) == d.menu && d.userCall("GetMenu", d.frame) == menu);
    CHECK(d.userCall("GetMenuItemCount", windows) == 3);
    uint32_t result = 0;
    CHECK(d.tryCall(result, "USER", "SendMessage", d.client, int(kMdiTile), 0, Long{0}));
}

// MDIS_ALLCHILDSTYLES: a document has the styles the program gives it, and is
// kept off those in front of it all the same.
void testOwnStyles() {
    Documents d(1);
    const uint16_t one = d.open("", Rect(0, 0, 100, 80), kVisible | kBorder);
    const uint32_t style = d.call("USER", "GetWindowLong", one, -16);
    CHECK(style == (kVisible | kBorder | kChild | kClipSiblings) && d.active() == one);
    const uint16_t hidden = d.open("", Rect(0, 0, 100, 80), kBorder);
    CHECK(hidden && d.active() == one && d.listed() == 3);
}

// The client window's own bars: only while a document is partly out of sight,
// and they bring it in.
void testScrolling() {
    Documents d(kHScrollBar | kVScrollBar);
    const Rect all = d.rectOf(d.client, "GetClientRect");
    const Rect inside = d.rectOf(d.client);
    CHECK(all.width() == inside.width() && all.height() == inside.height());
    const uint16_t one = d.open("Map", Rect(10, 10, 110, 90));
    CHECK(d.rectOf(d.client, "GetClientRect") == all);

    // Past the bottom: one bar, down the side.
    const auto move = [&](int x, int y) { d.userCall("SetWindowPos", one, 0, x, y, 100, 80, 0x14); };
    move(10, all.height() - 50);
    CHECK(d.rectOf(d.client, "GetClientRect") == Rect(0, 0, all.width() - kScrollBarSize, all.height()));
    CHECK(d.userCall("GetScrollPos", d.client, 1) == 0);
    d.userCall("SendMessage", d.client, int(kVScroll), 3, Long{0}); // a page down: as far as it goes
    CHECK(d.rectOf(one).bottom == inside.bottom && d.rectOf(one).left == inside.left + 10);
    CHECK(d.rectOf(d.client, "GetClientRect") == all); // all in sight again

    // Past the corner above: both, already part of the way along.
    move(-30, -20);
    CHECK(d.rectOf(d.client, "GetClientRect") ==
          Rect(0, 0, all.width() - kScrollBarSize, all.height() - kScrollBarSize));
    CHECK(d.userCall("GetScrollPos", d.client, 0) == 30 && d.userCall("GetScrollPos", d.client, 1) == 20);
    d.userCall("SendMessage", d.client, int(kVScroll), 0, Long{0}); // a line up
    CHECK(d.rectOf(one).top == inside.top && d.rectOf(one).left == inside.left - 30);
    d.userCall("SendMessage", d.client, int(kHScroll), 4, Long{0}); // the box let go at the start
    CHECK(d.rectOf(one).left == inside.left && d.rectOf(d.client, "GetClientRect") == all);

    // Out of sight and hidden, closed or filling the client window: no bars.
    move(-30, 10);
    d.userCall("ShowWindow", one, 0);
    CHECK(d.rectOf(d.client, "GetClientRect") == all);
    d.userCall("ShowWindow", one, 5);
    CHECK(!(d.rectOf(d.client, "GetClientRect") == all));
    d.ask(kMdiMaximize, one);
    CHECK(d.rectOf(d.client, "GetClientRect") == all);
    d.ask(kMdiRestore, one);
    CHECK(!(d.rectOf(d.client, "GetClientRect") == all));
    d.ask(kMdiDestroy, one);
    CHECK(d.rectOf(d.client, "GetClientRect") == all);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.win16_documents",
                                        {
                                            {"opening", [](const std::filesystem::path &) { testOpening(); }},
                                            {"switching", [](const std::filesystem::path &) { testSwitching(); }},
                                            {"filling", [](const std::filesystem::path &) { testFilling(); }},
                                            {"own styles", [](const std::filesystem::path &) { testOwnStyles(); }},
                                            {"scrolling", [](const std::filesystem::path &) { testScrolling(); }},
                                        });
