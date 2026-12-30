// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Windows in UTF-16 (Win32Process::addXpWideWindowCalls): a window's form
// is its procedure's, and a message sent from the other form reaches the
// procedure turned to its own, as Microsoft's IsWindowUnicode page has
// it: "The system does automatic two-way translation (Unicode to ANSI)
// for window messages." The program's ANSI code page is 1252.

#include "emulation/x86/wide_text.h"
#include "emulation/x86/win32.h"

#include "common/text.h"

#include <algorithm>
#include <array>
#include <string>

namespace reluva::x86 {

namespace {

constexpr const char *kUser = "USER32.dll";
constexpr uint32_t kWmCreate = 0x01;
constexpr uint32_t kWmSetText = 0x0c;
constexpr uint32_t kWmGetText = 0x0d;
constexpr uint32_t kWmGetTextLength = 0x0e;
constexpr uint32_t kWmNcCreate = 0x81;
constexpr uint32_t kWmChar = 0x102;
constexpr uint32_t kWmDeadChar = 0x103;
constexpr uint32_t kWmSysChar = 0x106;
constexpr uint32_t kWmSysDeadChar = 0x107;
constexpr uint32_t kWmMenuChar = 0x120; // the character in wParam's low word
constexpr uint32_t kGwlWndProc = uint32_t(-4);
constexpr uint32_t kCreateStructSize = 48;
constexpr uint32_t kCreateNameAt = 36; // CREATESTRUCT's lpszName, then lpszClass
constexpr uint32_t kCreateClassAt = 40;

// Below 0x10000 a "string" is an atom or a resource's number.
bool isText(uint32_t address) {
    return address >= 0x10000;
}

// Whether a window's UTF-16 title is still its own: a narrow call since
// would have changed `title`.
bool wideHolds(const Win32Process::Window &win) {
    return !win.wideTitle.empty() && toWindows1252(win.wideTitle) == win.title;
}

} // namespace

uint32_t Win32Process::characterIn(uint32_t message, uint32_t wParam, bool wide) {
    const auto turn = [wide](uint32_t ch) -> uint32_t {
        return wide ? text::fromWindows1252(uint8_t(ch)) : text::toWindows1252(ch & 0xffff);
    };
    switch (message) {
    case kWmChar:
    case kWmDeadChar:
    case kWmSysChar:
    case kWmSysDeadChar:
        return turn(wParam);
    case kWmMenuChar:
        return (wParam & 0xffff0000) | turn(wParam & 0xffff);
    default:
        return wParam;
    }
}

Error Win32Process::callProcedure(uint32_t procedure, uint32_t window, uint32_t message, uint32_t wParam,
                                  uint32_t lParam, bool wide, uint32_t &result) {
    const bool target = _wideProcedures.count(procedure) != 0;
    if (target == wide)
        return _cpu.call(procedure, {window, message, wParam, lParam}, result);
    Cpu &c = _cpu;
    Scratch scratch(*this);
    // The sender's text in the procedure's form.
    const auto turned = [&](uint32_t at) -> uint32_t {
        if (!isText(at))
            return at;
        if (wide)
            return scratch.text(wideString(c, at));
        const std::string narrow = c.string(at);
        const uint32_t room = uint32_t(narrow.size() + 1);
        const uint32_t copy = scratch.block(2 * room);
        return copy && writeWide(c, copy, narrow, room) ? copy : 0;
    };
    switch (message) {
    case kWmSetText:
        lParam = turned(lParam);
        break;
    case kWmCreate:
    case kWmNcCreate:
        if (lParam && c.valid(lParam, kCreateStructSize)) {
            const uint32_t copy = scratch.block(kCreateStructSize);
            for (uint32_t i = 0; copy && i < kCreateStructSize; i += 4)
                c.write32(copy + i, c.read32(lParam + i));
            if (copy) {
                c.write32(copy + kCreateNameAt, turned(c.read32(lParam + kCreateNameAt)));
                c.write32(copy + kCreateClassAt, turned(c.read32(lParam + kCreateClassAt)));
                lParam = copy;
            }
        }
        break;
    case kWmGetText: {
        // Into a buffer of the procedure's form, then the sender's; the
        // count is of characters, which are one byte or unit each in both.
        if (!lParam || !wParam)
            break;
        const uint32_t room = std::min(wParam, 0x10000u);
        const uint32_t buffer = scratch.block(target ? 2 * room : room);
        if (!buffer)
            break;
        if (Error error = _cpu.call(procedure, {window, message, room, buffer}, result))
            return error;
        const std::string got = target ? wideString(c, buffer, room) : c.string(buffer, room);
        const bool written = wide ? writeWide(c, lParam, got, room) : c.writeString(lParam, got, room);
        result = written ? uint32_t(std::min<size_t>(got.size(), room - 1)) : 0;
        return {};
    }
    default:
        wParam = characterIn(message, wParam, target);
        break;
    }
    return _cpu.call(procedure, {window, message, wParam, lParam}, result);
}

bool Win32Process::windowUnicode(uint32_t handle) const {
    const Window *win = window(handle);
    return win && _wideProcedures.count(win->proc) != 0;
}

std::string Win32Process::windowTitle(uint32_t handle) const {
    const Window *win = window(handle);
    if (!win)
        return {};
    if (wideHolds(*win))
        return win->wideTitle;
    return text::windows1252ToUtf8(win->title);
}

void Win32Process::keepWideTitle(uint32_t handle, const std::string &text) {
    if (auto it = _windows.find(handle); it != _windows.end())
        it->second.wideTitle = inWindows1252(text) ? std::string() : text;
}

void Win32Process::addXpWideWindowCalls() {
    if (!_unicodeWindows)
        return;
    const char *u = kUser;
    addXpWideTextCalls();

    // Messages: sent (addXpUserCalls' SendMessageW) and posted in the
    // caller's form, read in the reader's.
    addMissing(u, "PostMessageW", 4, [this](Cpu &c) {
        postMessage(c.arg(0), c.arg(1), c.arg(2), c.arg(3), true);
        return 1u;
    });
    if (_receiveMessage) {
        addMissing(u, "PeekMessageW", 5, [this](Cpu &c) { return _receiveMessage(c, false, true); });
        addMissing(u, "GetMessageW", 4, [this](Cpu &c) { return _receiveMessage(c, true, true); });
    }
    // DispatchMessageW: a timer's callback as the narrow form calls it;
    // anything else sent as UTF-16.
    addMissing(u, "DispatchMessageW", 1, [this](Cpu &c) {
        const uint32_t m = c.arg(0);
        constexpr uint32_t kWmTimer = 0x113;
        if (!c.valid(m, 16) || (c.read32(m + 4) == kWmTimer && c.read32(m + 12)))
            return callStandIn(kUser, "DispatchMessageA", {m});
        return sendMessage(c.read32(m), c.read32(m + 4), c.read32(m + 8), c.read32(m + 12), true);
    });

    // The default procedures are the narrow ones, given the message turned.
    for (const char *name : {"DefWindowProc", "DefDlgProc"})
        if (provides(u, std::string(name) + "A"))
            addMissing(u, std::string(name) + "W", 4, [this, narrow = standIn(u, std::string(name) + "A")](Cpu &c) {
                const uint32_t handle = c.arg(0);
                const uint32_t message = c.arg(1);
                // The text a UTF-16 call kept, which the narrow one hasn't.
                const Window *win = window(handle);
                const bool kept = win && wideHolds(*win);
                if (kept && message == kWmGetText)
                    return uint32_t(std::max(0, writeWideUtf8(c, c.arg(3), win->wideTitle, c.arg(2))));
                if (kept && message == kWmGetTextLength)
                    return uint32_t(wideLength(win->wideTitle));
                uint32_t result = 0;
                if (Error error = callProcedure(narrow, handle, message, c.arg(2), c.arg(3), true, result))
                    c.abort(error.message);
                if (message == kWmSetText && result)
                    keepWideTitle(handle, c.arg(3) ? wideUtf8(c, c.arg(3)) : std::string());
                return result;
            });
    addMissing(u, "CallWindowProcW", 5, [this](Cpu &c) {
        uint32_t result = 0;
        if (const uint32_t procedure = c.arg(0))
            if (Error error = callProcedure(procedure, c.arg(1), c.arg(2), c.arg(3), c.arg(4), true, result))
                c.abort(error.message);
        return result;
    });
    addMissing(u, "IsWindowUnicode", 1, [this](Cpu &c) { return windowUnicode(c.arg(0)) ? 1u : 0u; });
    // SetWindowLongW: a procedure set by it takes UTF-16.
    addMissing(u, "SetWindowLongW", 3, [this](Cpu &c) {
        if (c.arg(1) == kGwlWndProc && window(c.arg(0)) && c.arg(2))
            _wideProcedures.insert(c.arg(2));
        return callStandIn(kUser, "SetWindowLongA", {c.arg(0), c.arg(1), c.arg(2)});
    });

    // CreateWindowExW: the narrow one with the names in code page 1252; its
    // WM_NCCREATE and WM_CREATE reach a UTF-16 procedure turned.
    addMissing(u, "CreateWindowExW", 12, [this](Cpu &c) {
        Scratch scratch(*this);
        std::vector<uint32_t> args;
        for (int i = 0; i < 12; ++i)
            args.push_back(c.arg(i));
        for (const int i : {1, 2})
            if (isText(args[size_t(i)]))
                args[size_t(i)] = scratch.text(wideString(c, args[size_t(i)]));
        const uint32_t handle = callStandIn(kUser, "CreateWindowExA", args);
        if (handle && isText(c.arg(2)))
            keepWideTitle(handle, wideUtf8(c, c.arg(2)));
        return handle;
    });
    // A window's text, all of it kept: set narrowed, as the rest of the
    // process reads it, and the UTF-16 beside it.
    addMissing(u, "SetWindowTextW", 2, [this](Cpu &c) {
        Scratch scratch(*this);
        const std::string text = c.arg(1) ? wideUtf8(c, c.arg(1)) : std::string();
        const uint32_t done =
            callStandIn(kUser, "SetWindowTextA", {c.arg(0), c.arg(1) ? scratch.text(toWindows1252(text)) : 0u});
        if (done)
            keepWideTitle(c.arg(0), text);
        return done;
    });
    addMissing(u, "GetWindowTextW", 3, [this](Cpu &c) {
        const uint32_t room = c.arg(2);
        if (!room || !c.valid(c.arg(1), 2 * room))
            return 0u;
        // Room for all of it, to know it's the title kept; cut after.
        const Window *win = window(c.arg(0));
        const uint32_t whole = std::max(room, win ? uint32_t(std::min<size_t>(win->title.size(), 0x10000)) + 1 : 0u);
        Scratch scratch(*this);
        const uint32_t narrow = scratch.block(whole);
        if (!narrow)
            return 0u;
        callStandIn(kUser, "GetWindowTextA", {c.arg(0), narrow, whole});
        const std::string got = c.string(narrow, whole);
        const bool kept = win && wideHolds(*win) && got == win->title;
        return uint32_t(
            std::max(0, writeWideUtf8(c, c.arg(1), kept ? win->wideTitle : text::windows1252ToUtf8(got), room)));
    });
    addMissing(u, "GetWindowTextLengthW", 1, [this](Cpu &c) {
        const Window *win = window(c.arg(0));
        if (win && wideHolds(*win))
            return uint32_t(wideLength(win->wideTitle));
        return callStandIn(kUser, "GetWindowTextLengthA", {c.arg(0)});
    });
    // Dialogs from a template by name, their DLGPROC taking UTF-16.
    for (const char *name :
         {"DialogBoxParam", "CreateDialogParam", "DialogBoxIndirectParam", "CreateDialogIndirectParam"})
        if (provides(u, std::string(name) + "A"))
            addMissing(u, std::string(name) + "W", 5, [this, name, narrow = std::string(name) + "A"](Cpu &c) {
                Scratch scratch(*this);
                uint32_t resource = c.arg(1);
                // An indirect one's template is the same in both forms.
                if (std::string_view(name).find("Indirect") == std::string_view::npos && isText(resource))
                    resource = scratch.text(wideString(c, resource));
                if (c.arg(3))
                    _wideProcedures.insert(c.arg(3));
                return callStandIn(kUser, narrow, {c.arg(0), resource, c.arg(2), c.arg(3), c.arg(4)});
            });
}

// GDI's UTF-16 text drawn and measured as it is, in the TrueType fonts;
// the bitmap font has code page 1252's.
void Win32Process::addXpWideTextCalls() {
    const char *g = "GDI32.dll";
    constexpr std::array<int, 4> kAnywhere = {0, 0, 1 << 30, 1 << 30};
    // TextOutW(dc, x, y, text, count)
    addMissing(g, "TextOutW", 5, [this, kAnywhere](Cpu &c) {
        drawGdiText(c, deviceContext(c.arg(0)), int32_t(c.arg(1)), int32_t(c.arg(2)),
                    wideUtf8(c, c.arg(3), std::min(c.arg(4), 4096u)), true, kAnywhere);
        if (_era)
            drawnOn(c.arg(0));
        return 1u;
    });
    // ExtTextOutW(dc, x, y, options, RECT*, text, count, spacing)
    addMissing(g, "ExtTextOutW", 8,
               [this](Cpu &c) { return extTextOut(c, wideUtf8(c, c.arg(5), std::min(c.arg(6), 4096u)), true); });
    // GetTextExtentPoint32W and GetTextExtentPointW(dc, text, count, SIZE*)
    for (const char *name : {"GetTextExtentPoint32W", "GetTextExtentPointW"})
        addMissing(g, name, 4, [this](Cpu &c) {
            if (!c.valid(c.arg(3), 8))
                return 0u;
            const TextSize size =
                textSize(deviceContext(c.arg(0)), wideUtf8(c, c.arg(1), std::min(c.arg(2), 4096u)), true);
            c.write32(c.arg(3), uint32_t(size.width));
            c.write32(c.arg(3) + 4, uint32_t(size.height));
            return 1u;
        });
}

} // namespace reluva::x86
