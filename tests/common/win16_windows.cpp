// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Windows 3.1's USER for 16-bit programs: windows, messages, input, menus,
// dialogs and controls, used as a program and its player do.
//
//   reluva-tests common.unit.win16_windows

#include "common/text.h"
#include "tests/support/test.h"
#include "tests/support/win16_desktop.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::x86::win16;
using test::Long;
using test::Win16Desktop;
using x86::FarPointer;
using x86::wordPair;
namespace stdfs = std::filesystem;

constexpr uint32_t kOverlapped = kCaption | kSystemMenu | kThickFrame | kMinimizeBox | kMaximizeBox;
constexpr uint32_t kGray = 0xc0c0c0; // the desktop's
constexpr uint32_t kRed = 0x0000ff;
constexpr uint32_t kBlue = 0xff0000;

struct Seen {
    uint16_t window = 0;
    uint16_t message = 0;
    uint16_t word = 0;
    uint32_t data = 0;
};

// Whose windows' messages are all kept.
struct Desk : Win16Desktop {
    using Win16Desktop::Win16Desktop;
    std::vector<Seen> seen;

    void addWatched(const char *name, uint16_t background = kColorWindow + 1, uint16_t style = 0) {
        addClass(
            name,
            [this](uint16_t w, uint16_t m, uint16_t p, uint32_t l) {
                seen.push_back({w, m, p, l});
                if (m == kUser && onUser)
                    onUser();
                if (m == kDestroy && closing)
                    userCall("PostQuitMessage", 5);
                return defaultFor(w, m, p, l);
            },
            background, style);
    }
    bool closing = false;
    std::function<void()> onUser;
    int count(uint16_t message, uint16_t window = 0) const {
        return int(std::ranges::count_if(
            seen, [&](const Seen &s) { return s.message == message && (!window || s.window == window); }));
    }
    // The last of a message; its number is 0 if there was none.
    Seen last(uint16_t message) const {
        for (auto i = seen.rbegin(); i != seen.rend(); ++i)
            if (i->message == message)
                return *i;
        return {};
    }
    int placeOf(uint16_t message) const {
        const auto found = std::ranges::find(seen, message, &Seen::message);
        return found == seen.end() ? -1 : int(found - seen.begin());
    }
    uint16_t brush(uint32_t color) { return uint16_t(call("GDI", "CreateSolidBrush", Long{color})); }
};

void testCreating() {
    Desk d;
    d.addWatched("Watched");
    const uint16_t w = d.create("watched", "A title", kOverlapped | kVisible, Rect(20, 10, 220, 160));
    CHECK(w && d.rectOf(w) == Rect(20, 10, 220, 160) && d.titleOf(w) == "A title");
    // Inside a border of 4 and a caption of 20, one of them shared.
    CHECK(d.rectOf(w, "GetClientRect") == Rect(0, 0, 192, 123));
    CHECK(d.placeOf(kNcCreate) < d.placeOf(kNcCalcSize) && d.placeOf(kNcCalcSize) < d.placeOf(kCreate));
    CHECK(d.placeOf(kCreate) < d.placeOf(kShowWindow) && d.placeOf(kShowWindow) < d.placeOf(kNcPaint));
    CHECK(d.placeOf(kActivateApp) < d.placeOf(kActivate) && d.placeOf(kActivate) < d.placeOf(kSetFocus));
    CHECK(d.last(kSize).data == wordPair(192, 123));
    // The active caption's blue, the frame's line, the inside.
    CHECK(d.pixel(60, 16) == 0x800000 && d.pixel(20, 10) == 0 && d.pixel(100, 100) == 0xffffff);
    CHECK(d.pixel(19, 10) == kGray && d.userCall("IsWindowVisible", w));

    CHECK(!d.create("Unknown", "", kVisible, Rect(0, 0, 9, 9)));
    CHECK(d.userCall("FindWindow", "Watched", Long{0}) == w && d.userCall("FindWindow", Long{0}, "A title") == w);
    CHECK(!d.userCall("FindWindow", "Watched", "Another"));
    d.userCall("SetWindowText", w, "Another");
    CHECK(d.titleOf(w) == "Another");

    // Children are told after their parent, and gone before it.
    const uint16_t child = d.create("Watched", "", kChild | kVisible, Rect(5, 5, 25, 25), w, 7);
    CHECK(d.last(kParentNotify).word == kCreate && d.last(kParentNotify).data == wordPair(child, 7));
    CHECK(d.rectOf(child) == Rect(29, 38, 49, 58));
    d.seen.clear();
    CHECK(d.userCall("DestroyWindow", w) && !d.userCall("DestroyWindow", w));
    std::vector<std::pair<uint16_t, uint16_t>> ends;
    for (const Seen &s : d.seen)
        if (s.message == kDestroy || s.message == kNcDestroy)
            ends.emplace_back(s.window, s.message);
    CHECK((ends == std::vector<std::pair<uint16_t, uint16_t>>{
                       {w, kDestroy}, {child, kDestroy}, {child, kNcDestroy}, {w, kNcDestroy}}));
    CHECK(d.pixel(100, 100) == kGray);

    // WM_NCCREATE and WM_CREATE can refuse.
    d.addClass("Refuses", [&d](uint16_t x, uint16_t m, uint16_t p, uint32_t l) {
        return m == kCreate ? 0xffffffff : d.defaultFor(x, m, p, l);
    });
    CHECK(!d.create("Refuses", "", kVisible, Rect(0, 0, 50, 50)));
}

void testMessages() {
    Desk d;
    d.addWatched("Watched");
    const uint16_t w = d.create("Watched", "", kPopup | kVisible, Rect(0, 0, 100, 100));
    d.settle();
    d.seen.clear();
    d.userCall("PostMessage", w, kUser + 1, 11, Long{0x12345678});
    CHECK(d.seen.empty());
    const FarPointer m = d.room(18);
    CHECK(d.userCall("PeekMessage", Long{m}, 0, 0, 0, 0) && d.cpu.read16(m + 2) == kUser + 1);
    CHECK(!d.userCall("PeekMessage", Long{m}, 0, kUser + 2, kUser + 3, 1));
    d.settle();
    CHECK(d.seen.size() == 1 && d.seen[0].word == 11 && d.seen[0].data == 0x12345678);

    // Timers come after everything else, one message however late they are.
    d.userCall("SetTimer", w, 3, 100, Long{0});
    d.time += 350;
    d.userCall("PostMessage", w, kUser, 0, Long{0});
    d.seen.clear();
    d.settle();
    CHECK(d.seen.size() == 2 && d.seen[0].message == kUser && d.seen[1].message == kTimer && d.seen[1].word == 3);
    int called = 0;
    const FarPointer timer = d.procedure([&](uint16_t, uint16_t, uint16_t id, uint32_t) {
        ++called;
        d.userCall("KillTimer", 0, id);
        d.userCall("PostQuitMessage", 9);
        return 0u;
    });
    CHECK(d.userCall("KillTimer", w, 3) && !d.userCall("KillTimer", w, 3));
    CHECK(d.userCall("SetTimer", 0, 0, 50, Long{timer}));
    const uint32_t start = d.time;
    CHECK(d.run() == 9 && called == 1 && d.time == start + 50);

    const uint16_t own = d.userCall("RegisterWindowMessage", "mine");
    CHECK(own >= 0xc000 && d.userCall("RegisterWindowMessage", "MINE") == own);
}

void testPainting() {
    Desk d;
    d.addWatched("Red", d.brush(kRed));
    int painted = 0;
    Rect last;
    d.addClass(
        "Painter",
        [&](uint16_t w, uint16_t m, uint16_t p, uint32_t l) {
            if (m != kPaint)
                return d.defaultFor(w, m, p, l);
            const FarPointer s = d.room(40);
            const uint16_t dc = d.userCall("BeginPaint", w, Long{s});
            last = x86::readRect16(d.cpu, s + 4);
            x86::writeRect16(d.cpu, s + 32, Rect(0, 0, 100, 100));
            d.userCall("FillRect", dc, Long{s + 32}, d.brush(kBlue));
            d.userCall("EndPaint", w, Long{s});
            ++painted;
            return 0u;
        },
        d.brush(kRed));
    const uint16_t w = d.create("Painter", "", kPopup | kVisible, Rect(10, 10, 110, 110));
    CHECK(d.pixel(50, 50) == kRed); // erased at once, painted when asked
    d.settle();
    CHECK(painted == 1 && last == Rect(0, 0, 100, 100) && d.pixel(50, 50) == kBlue);

    // Only what's invalid is drawn on.
    const FarPointer r = d.room(8);
    x86::writeRect16(d.cpu, r, Rect(20, 20, 30, 30));
    const uint16_t dc = d.userCall("GetDC", w);
    const FarPointer all = d.room(8);
    x86::writeRect16(d.cpu, all, Rect(0, 0, 100, 100));
    d.userCall("FillRect", dc, Long{all}, d.brush(0));
    d.userCall("ReleaseDC", w, dc);
    d.userCall("InvalidateRect", w, Long{r}, 0);
    d.userCall("UpdateWindow", w);
    CHECK(painted == 2 && last == Rect(20, 20, 30, 30));
    CHECK(d.pixel(30, 30) == kBlue && d.pixel(40, 40) == 0 && d.pixel(29, 30) == 0);

    // One in front hides it, and what's uncovered is painted again.
    const uint16_t front = d.create("Red", "", kPopup | kVisible, Rect(60, 60, 160, 160));
    d.settle();
    CHECK(painted == 2 && d.pixel(70, 70) == kRed);
    d.userCall("InvalidateRect", w, Long{0}, 0);
    d.settle();
    CHECK(painted == 3 && d.pixel(70, 70) == kRed && d.pixel(50, 50) == kBlue);
    d.userCall("SetWindowPos", front, 0, 90, 60, 0, 0, kNoSize | kNoOrder | kNoActivate);
    d.settle();
    CHECK(painted == 4 && last == Rect(50, 50, 80, 100));
    CHECK(d.pixel(70, 70) == kBlue && d.pixel(95, 70) == kRed && d.pixel(185, 70) == kRed);
    d.userCall("BringWindowToTop", w);
    d.settle();
    CHECK(d.pixel(95, 70) == kBlue && d.userCall("GetTopWindow", 0) == w && d.userCall("GetNextWindow", w, 2) == front);
    d.userCall("ShowWindow", front, 0);
    d.settle();
    CHECK(d.pixel(185, 70) == kGray && !d.userCall("IsWindowVisible", front));

    // Scrolling moves what's there, and only the strip left bare is painted.
    painted = 0;
    x86::writeRect16(d.cpu, all, Rect(0, 0, 100, 10));
    const uint16_t again = d.userCall("GetDC", w);
    d.userCall("FillRect", again, Long{all}, d.brush(0));
    d.userCall("ReleaseDC", w, again);
    d.userCall("ScrollWindow", w, 0, 10, Long{0}, Long{0});
    d.settle();
    CHECK(painted == 1 && last == Rect(0, 0, 100, 10));
    CHECK(d.pixel(50, 15) == kBlue && d.pixel(50, 25) == 0 && d.pixel(50, 35) == kBlue);
}

void testMouse() {
    Desk d;
    d.addWatched("Watched", kColorWindow + 1, 8); // with double clicks
    const uint16_t w = d.create("Watched", "", kPopup | kVisible | kBorder, Rect(10, 10, 110, 110));
    const uint16_t behind = d.create("Watched", "", kPopup | kVisible, Rect(150, 10, 250, 110));
    const uint16_t child = d.create("Watched", "", kChild | kVisible, Rect(50, 50, 70, 70), w);
    d.settle();
    d.seen.clear();
    d.click(Point(20, 30));
    d.settle();
    CHECK(d.last(kMouseMove).window == w && d.last(kMouseMove).data == wordPair(9, 19));
    CHECK(d.last(kLeftDown).word == 1 && d.last(kLeftUp).word == 0 && d.last(kActivate).word == 2);
    CHECK(d.last(kNcHitTest).data == wordPair(20, 30) && d.last(kSetCursor).data == wordPair(1, kLeftUp));

    // Twice quickly in one place, then too late.
    d.click(Point(20, 30));
    d.settle();
    CHECK(d.count(kLeftDown) == 1 && d.count(kLeftDouble) == 1);
    d.time += 1000;
    d.click(Point(20, 30));
    d.settle();
    CHECK(d.count(kLeftDown) == 2);

    d.click(Point(65, 65));
    d.settle();
    CHECK(d.last(kLeftDown).window == child && d.last(kLeftDown).data == wordPair(4, 4));
    // What has the mouse hears it wherever it is.
    d.userCall("SetCapture", child);
    d.click(Point(200, 50));
    d.settle();
    CHECK(d.last(kLeftDown).window == child && d.last(kLeftDown).data == wordPair(139, -11));
    d.userCall("ReleaseCapture");
    CHECK(!d.userCall("GetCapture"));
    d.click(Point(200, 50));
    d.settle();
    CHECK(d.last(kLeftDown).window == behind);
    const FarPointer at = d.room(4);
    d.userCall("GetCursorPos", Long{at});
    CHECK(x86::readPoint16(d.cpu, at) == Point(200, 50));
    CHECK(d.userCall("WindowFromPoint", Long{wordPair(65, 65)}) == child);
}

void testKeys() {
    // Ctrl+S, and F2 by its virtual key.
    Desk d({{.type = 9, .id = 1, .data = {0, 19, 0, 40, 0, 0x81, 0x71, 0, 41, 0}}});
    d.addWatched("Watched");
    const uint16_t w = d.create("Watched", "", kPopup | kVisible, Rect(0, 0, 100, 100));
    d.settle();
    CHECK(d.last(kSetFocus).window == w);
    d.seen.clear();
    const auto typed = [&] {
        std::string s;
        for (const Seen &x : d.seen)
            if (x.message == kCharacter)
                s += char(x.word);
        d.seen.clear();
        return s;
    };
    d.press('A');
    d.user.key(kKeyShift, 0, true);
    d.press('A');
    d.press('1');
    d.press(0xbf);
    d.user.key(kKeyShift, 0, false);
    d.press('1');
    d.settle();
    CHECK(d.count(kKeyDown) == 6 && d.count(kKeyUp) == 6 && typed() == "aA!?1");
    d.user.key(kKeyControl, 0, true);
    d.press('S');
    d.user.key(kKeyControl, 0, false);
    d.settle();
    CHECK(typed() == "\x13");
    d.press(kKeyCapsLock);
    d.press('A');
    d.settle();
    CHECK(typed() == "A" && d.userCall("GetKeyState", int(kKeyCapsLock)) == 1);

    // A quick chord, looked past for the mouse's messages: each key's comes
    // with the others as they were at it.
    d.seen.clear();
    const FarPointer m = d.room(18);
    d.user.key(kKeyShift, 0, true);
    d.press('A');
    d.user.key(kKeyShift, 0, false);
    CHECK(!d.userCall("PeekMessage", Long{m}, 0, kMouseMove, kLeftUp, 1));
    const auto isShiftDown = [&] { return d.userCall("GetKeyState", int(kKeyShift)) & 0x8000; };
    CHECK(d.userCall("PeekMessage", Long{m}, 0, 0, 0, 1) && d.cpu.read16(m + 4) == kKeyShift && isShiftDown());
    CHECK(d.userCall("PeekMessage", Long{m}, 0, 0, 0, 1) && d.cpu.read16(m + 4) == 'A' && isShiftDown());
    d.settle();
    CHECK(!isShiftDown());
    d.seen.clear();

    // With Alt they're the system's.
    d.user.key(kKeyAlt, 0, true);
    d.press('X');
    d.settle();
    CHECK(d.count(kSysKeyDown) == 2 && d.last(kSysCharacter).word == 'X' && d.last(kSysCharacter).data >> 29 & 1);
    d.user.key(kKeyAlt, 0, false);
    d.settle();

    const uint16_t table = d.userCall("LoadAccelerators", int(d.instance()), Long{1});
    const auto translated = [&](uint16_t message, uint16_t word) {
        d.cpu.write16(m, w);
        d.cpu.write16(m + 2, message);
        d.cpu.write16(m + 4, word);
        d.seen.clear();
        return d.userCall("TranslateAccelerator", w, table, Long{m}) != 0;
    };
    CHECK(table && translated(kCharacter, 19) && d.last(kCommand).word == 40 && d.last(kCommand).data == 0x10000);
    CHECK(translated(kKeyDown, 0x71) && d.last(kCommand).word == 41);
    CHECK(!translated(kKeyDown, 0x72) && !translated(kKeyDown, 19));

    // Without a code page, typed text is nothing; with one, letters come of
    // it, in turn with the keys, and keys give only those that type none.
    d.seen.clear();
    d.press(kKeyCapsLock);
    d.user.typed("x\u00e9");
    d.settle();
    CHECK(typed().empty());
    d.user.typedCodePage = text::CodePage::kWindows1251;
    d.press('A');
    d.user.typed("\u0436x\u00e9");
    d.press(kKeyBackspace);
    d.press(kKeyEnter);
    d.settle();
    CHECK(typed() == "\xe6x\b\r");
    d.user.typedCodePage.reset();
}

void testFrames() {
    Desk d;
    d.addWatched("Watched");
    d.closing = true;
    const uint16_t w = d.create("Watched", "One", kOverlapped | kVisible, Rect(20, 20, 220, 170));
    d.settle();
    const auto hit = [&](int x, int y) { return d.userCall("SendMessage", w, kNcHitTest, 0, Long{wordPair(x, y)}); };
    CHECK(hit(100, 30) == kHitCaption && hit(30, 30) == kHitSystemMenu && hit(210, 30) == kHitMaximize);
    CHECK(hit(190, 30) == kHitMinimize && hit(21, 21) == kHitTopLeft && hit(219, 100) == kHitRight);
    CHECK(hit(100, 100) == kHitClient && hit(100, 169) == kHitBottom && hit(5, 5) == kHitNowhere);

    // By its caption, then by a corner, no smaller than it may be; Esc puts it back.
    d.user.mouseMove(Point(100, 30));
    d.user.mouseButton(0, true);
    d.user.mouseMove(Point(110, 50));
    d.user.mouseButton(0, false);
    d.settle();
    CHECK(d.rectOf(w) == Rect(30, 40, 230, 190) && d.last(kMove).data == wordPair(34, 63));
    d.time += 1000;
    d.user.mouseMove(Point(229, 189));
    d.user.mouseButton(0, true);
    d.user.mouseMove(Point(10, 10));
    d.user.mouseButton(0, false);
    d.settle();
    CHECK(d.rectOf(w) == Rect(30, 40, 130, 68));
    d.time += 1000;
    d.user.mouseMove(Point(75, 50));
    d.user.mouseButton(0, true);
    d.steps = {[&] { d.user.mouseMove(Point(85, 90)); }, [&] { d.press(kKeyEscape); }};
    d.settle();
    CHECK(d.steps.empty() && d.rectOf(w) == Rect(30, 40, 130, 68));
    d.user.mouseButton(0, false);
    d.settle();

    // Its buttons.
    d.time += 1000;
    d.click(Point(120, 50));
    d.settle();
    CHECK(d.userCall("IsZoomed", w) && d.rectOf(w) == Rect(-4, -4, 324, 244) && d.last(kSize).word == 2);
    d.click(Point(310, 5));
    d.settle();
    CHECK(!d.userCall("IsZoomed", w) && d.rectOf(w) == Rect(30, 40, 130, 68));
    d.userCall("ShowWindow", w, 2);
    d.settle();
    CHECK(d.userCall("IsIconic", w) && d.last(kSize).word == 1 && d.rectOf(w).width() < 100);
    d.userCall("ShowWindow", w, 9);
    CHECK(d.rectOf(w) == Rect(30, 40, 130, 68));

    // Its scroll bar's lower arrow, then the box dragged to the end.
    d.userCall("SetWindowPos", w, 0, 0, 0, 200, 200, kNoOrder);
    const uint16_t scrolls = d.create("Watched", "", kChild | kVisible | kVScrollBar, Rect(0, 0, 100, 120), w);
    d.userCall("SetScrollRange", scrolls, 1, 0, 50, 1);
    d.userCall("SetScrollPos", scrolls, 1, 0, 1);
    CHECK(d.rectOf(scrolls, "GetClientRect") == Rect(0, 0, 83, 120));
    const Rect at = d.rectOf(scrolls);
    d.seen.clear();
    d.click(Point(at.right - 5, at.bottom - 5));
    d.settle();
    CHECK(d.count(kVScroll) == 2 && d.last(kVScroll).word == 8);
    CHECK(std::ranges::find_if(d.seen, [](const Seen &s) { return s.message == kVScroll; })->word == 1);
    d.user.mouseMove(Point(at.right - 5, at.top + 20));
    d.user.mouseButton(0, true);
    d.user.mouseMove(Point(at.right - 5, at.bottom + 90));
    d.user.mouseButton(0, false);
    d.settle();
    CHECK(std::ranges::any_of(
        d.seen, [](const Seen &s) { return s.message == kVScroll && s.word == 4 && (s.data & 0xffff) == 50; }));
    d.userCall("SetScrollRange", scrolls, 1, 0, 0, 1); // nothing to scroll: it goes
    CHECK(d.rectOf(scrolls, "GetClientRect") == Rect(0, 0, 100, 120));

    d.user.close();
    CHECK(d.run() == 5 && !d.userCall("IsWindowVisible", w));
}

void testMenus() {
    Desk d;
    d.addWatched("Watched");
    const uint16_t bar = d.userCall("CreateMenu");
    const uint16_t file = d.userCall("CreatePopupMenu");
    const uint16_t more = d.userCall("CreatePopupMenu");
    d.userCall("AppendMenu", file, 0, 101, "&New");
    d.userCall("AppendMenu", file, int(kSeparator), 0, Long{0});
    d.userCall("AppendMenu", file, int(kGrayed), 102, "&Grey");
    d.userCall("AppendMenu", file, 0, 103, "&Quit\tCtrl+Q");
    d.userCall("AppendMenu", more, 0, 201, "&Only");
    d.userCall("AppendMenu", bar, int(kSubmenu), int(file), "&File");
    d.userCall("AppendMenu", bar, int(kSubmenu), int(more), "&More");
    CHECK(d.userCall("GetMenuItemCount", file) == 4 && d.userCall("GetMenuItemCount", 1) == 0xffff);
    CHECK(d.userCall("CheckMenuItem", bar, 201, int(kChecked)) == 0);
    CHECK(d.userCall("CheckMenuItem", more, 0, int(kByPosition)) == kChecked);
    CHECK(d.userCall("CheckMenuItem", bar, 999, 0) == 0xffff);

    const uint16_t w = d.create("Watched", "", kOverlapped | kVisible, Rect(0, 0, 300, 200), 0, bar);
    CHECK(d.rectOf(w, "GetClientRect").height() == 200 - 8 - 19 - 19);
    d.settle();
    const auto chosen = [&] {
        d.settle();
        const uint16_t word = d.last(kCommand).word;
        d.seen.clear();
        return word;
    };
    // Click on File, then on its last item: rows of 18, a separator's 8.
    d.click(Point(20, 32));
    d.steps = {[&] {
        CHECK(d.count(kInitMenu) == 1 && d.last(kInitMenuPopup).word == file && d.pixel(8, 45) == 0xffffff);
        d.click(Point(30, 42 + 1 + 18 + 8 + 18 + 9));
    }};
    CHECK(chosen() == 103 && d.steps.empty() && d.pixel(8, 60) == 0xffffff);
    // One that's grey doesn't close it; a click elsewhere does.
    d.time += 1000;
    d.click(Point(20, 32));
    d.steps = {[&] { d.click(Point(30, 42 + 1 + 18 + 8 + 9)); }, [&] { d.click(Point(250, 150)); }};
    CHECK(chosen() == 0 && d.steps.empty());

    // By keys: letters, arrows past the grey one, across to the other menu, and Esc.
    const auto open = [&](uint8_t key) {
        d.user.key(kKeyAlt, 0, true);
        d.press(key);
        d.user.key(kKeyAlt, 0, false);
    };
    open('F');
    d.steps = {[&] { d.press('Q'); }};
    CHECK(chosen() == 103);
    open('F');
    d.steps = {[&] { d.press(kKeyRight); }, [&] { d.press(kKeyEnter); }};
    CHECK(chosen() == 201);
    open('F');
    d.steps = {[&] { d.press(kKeyEscape); }, [&] { d.press(kKeyEscape); }};
    CHECK(chosen() == 0 && d.steps.empty());
    d.press(kKeyAlt);
    d.steps = {[&] { d.press(kKeyDownArrow); }, [&] { d.press(kKeyEnter); }};
    CHECK(chosen() == 101);

    // A program that looks for messages meanwhile doesn't get the menu's keys,
    // but does once a window has opened since.
    const FarPointer looked = d.room(18);
    const auto looks = [&] { return d.userCall("PeekMessage", Long{looked}, 0, kKeyDown, kKeyDown, 1) != 0; };
    const auto lookWhileOpen = [&] { d.userCall("PostMessage", w, kUser, 0, Long{0}); };
    d.onUser = [&] {
        d.press('Q');
        CHECK(!looks());
    };
    open('F');
    d.steps = {lookWhileOpen};
    CHECK(chosen() == 103);
    d.onUser = [&] {
        const uint16_t other = d.create("Watched", "", kPopup | kVisible, Rect(0, 0, 50, 50));
        d.press('Q');
        CHECK(looks());
        d.userCall("DestroyWindow", other);
    };
    open('F');
    d.steps = {lookWhileOpen, [&] { d.press(kKeyEscape); }, [&] { d.press(kKeyEscape); }};
    CHECK(chosen() == 0 && d.steps.empty());
    d.onUser = {};

    // Alt held for something outside the program, as Alt+Tab, opens nothing.
    d.user.key(kKeyAlt, 0, true);
    d.user.key(kKeyAlt, 0, false, true);
    d.settle();
    CHECK(!d.user.takesKeys());

    // Alt+Space's menu gives system commands.
    open(kKeySpace);
    d.steps = {[&] { d.press('X'); }};
    d.settle();
    CHECK(d.userCall("IsZoomed", w) && d.last(kSysCommand).word == kCommandMaximize);

    // At a place of the program's choice.
    d.steps = {[&] { d.press(kKeyDownArrow); }, [&] { d.press(kKeyEnter); }};
    d.seen.clear();
    CHECK(d.userCall("TrackPopupMenu", more, 0, 50, 50, 0, w, Long{0}));
    CHECK(chosen() == 201);

    CHECK(d.userCall("InsertMenu", file, 103, 0, 104, "&Before") && d.userCall("GetMenuItemCount", file) == 5);
    CHECK(d.userCall("RemoveMenu", file, 0, int(kByPosition)) && d.userCall("ModifyMenu", file, 104, 0, 105, "&B"));
    CHECK(d.userCall("CheckMenuItem", file, 105, 0) == 0 && d.userCall("CheckMenuItem", file, 101, 0) == 0xffff);
}

// A dialog template's parts.
struct Template {
    test::Bytes bytes;
    Template(uint32_t style, int controls, const Rect &at, const std::string &title) {
        dword(style);
        bytes.push_back(uint8_t(controls));
        place(at);
        bytes.insert(bytes.end(), 2, 0); // no menu, no class of its own
        string(title);
    }
    void dword(uint32_t v) {
        test::add16(bytes, v);
        test::add16(bytes, v >> 16);
    }
    void place(const Rect &r) {
        for (const int v : {r.left, r.top, r.width(), r.height()})
            test::add16(bytes, uint32_t(v));
    }
    void string(const std::string &s) { bytes.insert(bytes.end(), s.c_str(), s.c_str() + s.size() + 1); }
    void control(uint8_t type, uint16_t id, uint32_t style, const Rect &at, const std::string &text) {
        place(at);
        test::add16(bytes, id);
        dword(style | kVisible | kChild);
        bytes.push_back(type);
        string(text);
        bytes.push_back(0);
    }
};
constexpr uint8_t kButton = 0x80;
constexpr uint8_t kEdit = 0x81;
constexpr uint8_t kStatic = 0x82;
constexpr uint8_t kList = 0x83;
constexpr uint32_t kTabStop = kMaximizeBox;

test::TestResource dialog() {
    Template t(kPopup | kCaption | kSystemMenu | 0x80, 5, Rect(5, 5, 125, 85), "Ask");
    t.control(kStatic, 0xffff, 0, Rect(4, 4, 44, 12), "&Name");
    t.control(kEdit, 10, kTabStop | kBorder, Rect(48, 4, 108, 16), "");
    t.control(kList, 11, kTabStop | kBorder | kVScrollBar | 3, Rect(4, 20, 64, 60), "");
    t.control(kButton, 1, kTabStop | 1, Rect(4, 64, 44, 78), "OK");
    t.control(kButton, 2, kTabStop, Rect(48, 64, 88, 78), "&Cancel");
    return {.type = 5, .id = 3, .data = t.bytes};
}

void testDialogs() {
    Desk d({dialog()});
    d.addWatched("Watched");
    const uint16_t w = d.create("Watched", "", kPopup | kVisible, Rect(0, 0, 300, 200));
    d.settle();
    std::string name;
    std::vector<uint16_t> commands;
    uint16_t box = 0;
    const FarPointer s = d.room(80);
    const FarPointer answers = d.procedure([&](uint16_t h, uint16_t m, uint16_t p, uint32_t l) -> uint32_t {
        if (m == kInitDialog) {
            box = h;
            for (const char *item : {"pear", "Apple", "fig"})
                d.call("USER", "SendDlgItemMessage", h, 11, kUser + 1, 0, item);
            return 1;
        }
        if (m != kCommand)
            return 0;
        if (l >> 16 != 0x200) // not an edit control's that loses the focus
            commands.push_back(p);
        if (p == 1 || p == 2) {
            d.userCall("GetDlgItemText", h, 10, Long{s}, 80);
            name = d.cpu.string(s);
            d.userCall("EndDialog", h, p == 1 ? 77 : 0);
        }
        return l != 0;
    });
    const auto ask = [&] { return d.userCall("DialogBox", int(d.instance()), Long{3}, w, Long{answers}); };
    const auto selected = [&] {
        return uint16_t(d.call("USER", "SendDlgItemMessage", box, 11, kUser + 9, 0, Long{0}));
    };

    // Typed over what's selected; Tab to the list, down it, and Enter.
    d.steps = {[&] {
                   CHECK(d.titleOf(box) == "Ask" && d.rectOf(box, "GetClientRect") == Rect(0, 0, 240, 160));
                   d.press('A');
                   d.press('B');
                   d.press(kKeyBackspace);
                   d.press('C');
               },
               [&] { d.press(kKeyTab); },
               [&] {
                   d.press(kKeyDownArrow);
                   d.press(kKeyDownArrow);
               },
               [&] {
                   CHECK(selected() == 1);
                   d.call("USER", "SendDlgItemMessage", box, 11, kUser + 10, 1, Long{s});
                   CHECK(d.cpu.string(s) == "fig");
                   d.press(kKeyEnter);
               }};
    CHECK(ask() == 77 && name == "ac" && d.steps.empty());
    CHECK(std::ranges::count(commands, 11) == 2 && commands.back() == 1);
    CHECK(d.last(kEnable).word == 1 && d.count(kEnable) == 2);

    // Esc; Alt and a letter; a click on a button; and its caption's menu.
    d.steps = {[&] { d.press(kKeyEscape); }};
    CHECK(ask() == 0 && commands.back() == 2);
    d.steps = {[&] {
        d.user.key(kKeyAlt, 0, true);
        d.press('C');
        d.user.key(kKeyAlt, 0, false);
    }};
    CHECK(ask() == 0 && d.steps.empty());
    d.steps = {[&] {
        const Rect ok = d.rectOf(d.userCall("GetDlgItem", box, 1));
        d.user.key(kKeyAlt, 0, false);
        d.click(Point(ok.left + 10, ok.top + 10));
    }};
    CHECK(ask() == 77);
    d.steps = {[&] { d.userCall("PostMessage", box, kClose, 0, Long{0}); }};
    CHECK(ask() == 0);

    // Its owner can't be clicked meanwhile.
    d.seen.clear();
    d.steps = {[&] { d.click(Point(295, 195)); }, [&] { d.press(kKeyEscape); }};
    CHECK(ask() == 0 && !d.count(kLeftDown));
    CHECK(d.userCall("DialogBox", int(d.instance()), Long{4}, w, Long{answers}) == 0xffff);
}

void testMessageBoxes() {
    Desk d;
    d.addWatched("Watched");
    const uint16_t w = d.create("Watched", "", kPopup | kVisible, Rect(0, 0, 300, 200));
    d.settle();
    constexpr int kYesNoCancel = 3;
    constexpr int kSecond = 0x100;
    const auto ask = [&](int type, uint8_t key) {
        d.steps = {[&d, key] {
            CHECK(d.user.takesKeys());
            d.press(key);
        }};
        return d.userCall("MessageBox", w, "Really?", "Title", type);
    };
    CHECK(!d.user.takesKeys());
    CHECK(ask(0, kKeyEnter) == 1 && ask(0, kKeyEscape) == 1);
    CHECK(ask(kYesNoCancel, kKeyEnter) == 6 && ask(kYesNoCancel | kSecond, kKeyEnter) == 7);
    CHECK(ask(kYesNoCancel, kKeyEscape) == 2 && ask(kYesNoCancel, 'N') == 7);
    d.steps = {[&] { d.press(kKeyEscape); }, [&] { d.press('Y'); }}; // with no Cancel, Esc does nothing
    CHECK(d.userCall("MessageBox", w, "Really?", "Title", 4) == 6 && d.steps.empty());
}

void testFileLists() {
    const stdfs::path folder = stdfs::temp_directory_path() / "reluva-win16-lists";
    std::error_code ec;
    stdfs::remove_all(folder, ec);
    stdfs::create_directories(folder / "SUB", ec);
    for (const char *name : {"b.ant", "a.ant", "c.txt", "longer-than-dos.ant"})
        std::ofstream(folder / name) << "x";
    {
        Desk d({dialog()});
        d.process.mapPath = [&](const std::string &path, bool) -> std::optional<stdfs::path> {
            if (path == "C:\\GAME" || path == "C:\\GAME\\")
                return folder;
            return path.starts_with("C:\\GAME\\SUB") ? std::optional(folder / "SUB") : std::nullopt;
        };
        std::vector<std::string> names;
        std::string shown;
        const FarPointer s = d.room(80);
        const FarPointer lists = d.procedure([&](uint16_t h, uint16_t m, uint16_t, uint32_t) -> uint32_t {
            if (m != kInitDialog)
                return 0;
            const FarPointer spec = d.text("c:\\game\\*.ant");
            CHECK(d.userCall("DlgDirList", h, Long{spec}, 11, 10, 0x4010) == 1 && d.cpu.string(spec) == "*.ant");
            const auto send = [&](int message, int word, uint32_t data) {
                return d.call("USER", "SendDlgItemMessage", h, 11, kUser + message, word, Long{data});
            };
            const auto count = int(send(12, 0, 0));
            for (int i = 0; i < count; ++i) {
                send(10, i, s);
                names.push_back(d.cpu.string(s));
            }
            d.userCall("GetDlgItemText", h, 10, Long{s}, 80);
            shown = d.cpu.string(s);
            send(7, 3, 0);
            CHECK(d.userCall("DlgDirSelect", h, Long{s}, 11) == 1 && d.cpu.string(s) == "SUB\\");
            send(7, 0, 0);
            CHECK(d.userCall("DlgDirSelect", h, Long{s}, 11) == 0 && d.cpu.string(s) == "A.ANT");
            d.userCall("EndDialog", h, 1);
            return 1;
        });
        CHECK(d.userCall("DialogBox", int(d.instance()), Long{3}, 0, Long{lists}) == 1);
        CHECK((names == std::vector<std::string>{"A.ANT", "B.ANT", "[..]", "[SUB]", "[-c-]"}) && shown == "c:\\game");

        // A folder in two places is listed as one.
        const stdfs::path written = folder / "written";
        stdfs::create_directories(written, ec);
        for (const char *name : {"a.ant", "aa.ant"})
            std::ofstream(written / name) << "x";
        d.process.listedFolders = [&](const std::string &path) {
            CHECK(path.starts_with("C:\\GAME"));
            return std::vector<stdfs::path>{folder, written};
        };
        names.clear();
        const FarPointer both = d.procedure([&](uint16_t h, uint16_t m, uint16_t, uint32_t) -> uint32_t {
            if (m != kInitDialog)
                return 0;
            d.userCall("DlgDirList", h, Long{d.text("c:\\game\\*.ant")}, 11, 10, 0);
            const auto count = int(d.call("USER", "SendDlgItemMessage", h, 11, kUser + 12, 0, Long{0}));
            for (int i = 0; i < count; ++i) {
                d.call("USER", "SendDlgItemMessage", h, 11, kUser + 10, i, Long{s});
                names.push_back(d.cpu.string(s));
            }
            d.userCall("EndDialog", h, 1);
            return 1;
        });
        CHECK(d.userCall("DialogBox", int(d.instance()), Long{3}, 0, Long{both}) == 1);
        CHECK(names == std::vector<std::string>({"A.ANT", "AA.ANT", "B.ANT"}));
    }
    stdfs::remove_all(folder, ec);
}

void testRest() {
    Desk d;
    const FarPointer out = d.room(200);
    const FarPointer list = d.room(20);
    const FarPointer word = d.text("ants");
    d.cpu.write16(list, uint16_t(-7));
    d.cpu.write32(list + 2, word);
    d.cpu.write32(list + 6, 123456);
    d.cpu.write16(list + 10, 0xab);
    d.cpu.write16(list + 12, 'z');
    CHECK(d.userCall("wvsprintf", Long{out}, "%04d|%-6s|%lu|%#x|%c|%%", Long{list}) == 27);
    CHECK(d.cpu.string(out) == "-007|ants  |123456|0xab|z|%");

    CHECK(d.userCall("GetSystemMetrics", 0) == 320 && d.userCall("GetSystemMetrics", 4) == 20);
    CHECK(d.call("USER", "GetSysColor", 2) == 0x800000);
    const FarPointer a = d.room(8);
    const FarPointer b = d.room(8);
    x86::writeRect16(d.cpu, a, Rect(0, 0, 10, 10));
    x86::writeRect16(d.cpu, b, Rect(5, 5, 20, 20));
    CHECK(d.userCall("IntersectRect", Long{b}, Long{a}, Long{b}) && x86::readRect16(d.cpu, b) == Rect(5, 5, 10, 10));
    CHECK(d.userCall("PtInRect", Long{a}, Long{wordPair(9, 9)}) && !d.userCall("PtInRect", Long{a}, Long{10}));

    d.addWatched("Watched");
    const uint16_t w = d.create("Watched", "", kPopup, Rect(0, 0, 9, 9));
    CHECK(d.userCall("SetProp", w, "Key", 5) && d.userCall("GetProp", w, "KEY") == 5);
    CHECK(d.userCall("RemoveProp", w, "Key") == 5 && !d.userCall("GetProp", w, "Key"));

    // A program that waits with nothing to come is ended, not left hanging.
    uint32_t result = 0;
    const FarPointer m = d.room(18);
    CHECK(d.tryCall(result, "USER", "GetMessage", Long{m}, 0, 0, 0));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.win16_windows",
                                        {
                                            {"creating", [](const stdfs::path &) { testCreating(); }},
                                            {"messages", [](const stdfs::path &) { testMessages(); }},
                                            {"painting", [](const stdfs::path &) { testPainting(); }},
                                            {"mouse", [](const stdfs::path &) { testMouse(); }},
                                            {"keys", [](const stdfs::path &) { testKeys(); }},
                                            {"frames", [](const stdfs::path &) { testFrames(); }},
                                            {"menus", [](const stdfs::path &) { testMenus(); }},
                                            {"dialogs", [](const stdfs::path &) { testDialogs(); }},
                                            {"message boxes", [](const stdfs::path &) { testMessageBoxes(); }},
                                            {"file lists", [](const stdfs::path &) { testFileLists(); }},
                                            {"the rest", [](const stdfs::path &) { testRest(); }},
                                        });
