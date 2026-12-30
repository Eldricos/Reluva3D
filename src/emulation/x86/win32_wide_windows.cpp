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
#include <string>

namespace reluva::x86 {

namespace {

constexpr const char *kUser = "USER32.dll";
constexpr uint32_t kWmCreate = 0x01;
constexpr uint32_t kWmSetText = 0x0c;
constexpr uint32_t kWmGetText = 0x0d;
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

void Win32Process::addXpWideWindowCalls() {
    if (!_unicodeWindows)
        return;
    const char *u = kUser;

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
                uint32_t result = 0;
                if (Error error = callProcedure(narrow, c.arg(0), c.arg(1), c.arg(2), c.arg(3), true, result))
                    c.abort(error.message);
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
        return callStandIn(kUser, "CreateWindowExA", args);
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

} // namespace reluva::x86
