// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// USER32's part of Win32Process::provideXpCalls (win32_xp.cpp), and
// GDI32's text and fonts, as Microsoft documents them: windows and messages
// in their UTF-16 forms, the display's modes and its one monitor, and the
// keyboard's layout, the US one.

#include "emulation/x86/wide_text.h"
#include "emulation/x86/win32.h"

#include "common/text.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr const char *kUser = "USER32.dll";
constexpr uint32_t kErrorNotSupported = 50;
constexpr uint32_t kErrorInvalidParameter = 87;
constexpr uint32_t kErrorClassMissing = 1411;    // ERROR_CLASS_DOES_NOT_EXIST
constexpr uint32_t kErrorClassHasWindows = 1412; // ERROR_CLASS_HAS_WINDOWS
constexpr uint32_t kErrorInvalidCursor = 1402;   // ERROR_INVALID_CURSOR_HANDLE
constexpr uint32_t kWsChild = 0x40000000;
constexpr uint32_t kMaxFormatted = 1024; // wsprintf's most characters, its NUL among them

// Keys.

constexpr uint32_t kUsLayout = 0x04090409; // English (United States)'s HKL
constexpr uint32_t kExtended = 0x100;

struct Key {
    uint32_t scan; // set 1's code, kExtended for those sent after 0xE0
    uint32_t virtualKey;
    const char *name; // GetKeyNameText's; a key that types is named by its character
    char plain = 0;   // what it types, and with Shift
    char shifted = 0;
};

// The US layout. The names are those the US layout in Microsoft's
// published driver samples has (docs/common/x86/windows.md).
constexpr Key kKeys[] = {
    {0x01, 0x1b, "Esc", 0x1b, 0x1b},
    {0x02, '1', nullptr, '1', '!'},
    {0x03, '2', nullptr, '2', '@'},
    {0x04, '3', nullptr, '3', '#'},
    {0x05, '4', nullptr, '4', '$'},
    {0x06, '5', nullptr, '5', '%'},
    {0x07, '6', nullptr, '6', '^'},
    {0x08, '7', nullptr, '7', '&'},
    {0x09, '8', nullptr, '8', '*'},
    {0x0a, '9', nullptr, '9', '('},
    {0x0b, '0', nullptr, '0', ')'},
    {0x0c, 0xbd, nullptr, '-', '_'},
    {0x0d, 0xbb, nullptr, '=', '+'},
    {0x0e, 0x08, "Backspace", 0x08, 0x08},
    {0x0f, 0x09, "Tab", 0x09, 0x09},
    {0x10, 'Q', nullptr, 'q', 'Q'},
    {0x11, 'W', nullptr, 'w', 'W'},
    {0x12, 'E', nullptr, 'e', 'E'},
    {0x13, 'R', nullptr, 'r', 'R'},
    {0x14, 'T', nullptr, 't', 'T'},
    {0x15, 'Y', nullptr, 'y', 'Y'},
    {0x16, 'U', nullptr, 'u', 'U'},
    {0x17, 'I', nullptr, 'i', 'I'},
    {0x18, 'O', nullptr, 'o', 'O'},
    {0x19, 'P', nullptr, 'p', 'P'},
    {0x1a, 0xdb, nullptr, '[', '{'},
    {0x1b, 0xdd, nullptr, ']', '}'},
    {0x1c, 0x0d, "Enter", 0x0d, 0x0d},
    {0x1d, 0x11, "Ctrl"},
    {0x1e, 'A', nullptr, 'a', 'A'},
    {0x1f, 'S', nullptr, 's', 'S'},
    {0x20, 'D', nullptr, 'd', 'D'},
    {0x21, 'F', nullptr, 'f', 'F'},
    {0x22, 'G', nullptr, 'g', 'G'},
    {0x23, 'H', nullptr, 'h', 'H'},
    {0x24, 'J', nullptr, 'j', 'J'},
    {0x25, 'K', nullptr, 'k', 'K'},
    {0x26, 'L', nullptr, 'l', 'L'},
    {0x27, 0xba, nullptr, ';', ':'},
    {0x28, 0xde, nullptr, '\'', '"'},
    {0x29, 0xc0, nullptr, '`', '~'},
    {0x2a, 0x10, "Shift"},
    {0x2b, 0xdc, nullptr, '\\', '|'},
    {0x2c, 'Z', nullptr, 'z', 'Z'},
    {0x2d, 'X', nullptr, 'x', 'X'},
    {0x2e, 'C', nullptr, 'c', 'C'},
    {0x2f, 'V', nullptr, 'v', 'V'},
    {0x30, 'B', nullptr, 'b', 'B'},
    {0x31, 'N', nullptr, 'n', 'N'},
    {0x32, 'M', nullptr, 'm', 'M'},
    {0x33, 0xbc, nullptr, ',', '<'},
    {0x34, 0xbe, nullptr, '.', '>'},
    {0x35, 0xbf, nullptr, '/', '?'},
    {0x36, 0x10, "Right Shift"},
    {0x37, 0x6a, "Num *", '*', '*'},
    {0x38, 0x12, "Alt"},
    {0x39, 0x20, "Space", ' ', ' '},
    {0x3a, 0x14, "Caps Lock"},
    {0x3b, 0x70, "F1"},
    {0x3c, 0x71, "F2"},
    {0x3d, 0x72, "F3"},
    {0x3e, 0x73, "F4"},
    {0x3f, 0x74, "F5"},
    {0x40, 0x75, "F6"},
    {0x41, 0x76, "F7"},
    {0x42, 0x77, "F8"},
    {0x43, 0x78, "F9"},
    {0x44, 0x79, "F10"},
    {0x45, 0x13, "Pause"},
    {0x46, 0x91, "Scroll Lock"},
    {0x47, 0x67, "Num 7", '7', '7'},
    {0x48, 0x68, "Num 8", '8', '8'},
    {0x49, 0x69, "Num 9", '9', '9'},
    {0x4a, 0x6d, "Num -", '-', '-'},
    {0x4b, 0x64, "Num 4", '4', '4'},
    {0x4c, 0x65, "Num 5", '5', '5'},
    {0x4d, 0x66, "Num 6", '6', '6'},
    {0x4e, 0x6b, "Num +", '+', '+'},
    {0x4f, 0x61, "Num 1", '1', '1'},
    {0x50, 0x62, "Num 2", '2', '2'},
    {0x51, 0x63, "Num 3", '3', '3'},
    {0x52, 0x60, "Num 0", '0', '0'},
    {0x53, 0x6e, "Num Del", '.', '.'},
    {0x57, 0x7a, "F11"},
    {0x58, 0x7b, "F12"},
    {kExtended | 0x1c, 0x0d, "Num Enter", 0x0d, 0x0d},
    {kExtended | 0x1d, 0x11, "Right Ctrl"},
    {kExtended | 0x35, 0x6f, "Num /", '/', '/'},
    {kExtended | 0x37, 0x2c, "Prnt Scrn"},
    {kExtended | 0x38, 0x12, "Right Alt"},
    {kExtended | 0x45, 0x90, "Num Lock"},
    {kExtended | 0x46, 0x03, "Break"},
    {kExtended | 0x47, 0x24, "Home"},
    {kExtended | 0x48, 0x26, "Up"},
    {kExtended | 0x49, 0x21, "Page Up"},
    {kExtended | 0x4b, 0x25, "Left"},
    {kExtended | 0x4d, 0x27, "Right"},
    {kExtended | 0x4f, 0x23, "End"},
    {kExtended | 0x50, 0x28, "Down"},
    {kExtended | 0x51, 0x22, "Page Down"},
    {kExtended | 0x52, 0x2d, "Insert"},
    {kExtended | 0x53, 0x2e, "Delete"},
    {kExtended | 0x5b, 0x5b, "Left Windows"},
    {kExtended | 0x5c, 0x5c, "Right Windows"},
    {kExtended | 0x5d, 0x5d, "Application"},
};

const Key *keyByScan(uint32_t scan) {
    const auto it = std::find_if(std::begin(kKeys), std::end(kKeys), [&](const Key &k) { return k.scan == scan; });
    return it == std::end(kKeys) ? nullptr : &*it;
}

// The key of a virtual-key code; a left or right one's is its own.
const Key *keyByCode(uint32_t code) {
    switch (code) {
    case 0xa0: // VK_LSHIFT to VK_RMENU
        return keyByScan(0x2a);
    case 0xa1:
        return keyByScan(0x36);
    case 0xa2:
        return keyByScan(0x1d);
    case 0xa3:
        return keyByScan(kExtended | 0x1d);
    case 0xa4:
        return keyByScan(0x38);
    case 0xa5:
        return keyByScan(kExtended | 0x38);
    default:
        const auto it =
            std::find_if(std::begin(kKeys), std::end(kKeys), [&](const Key &k) { return k.virtualKey == code; });
        return it == std::end(kKeys) ? nullptr : &*it;
    }
}

// MapVirtualKey(code, what): 0 a key's scan code, 1 a scan code's key, 2
// what a key types, 3 a scan code's key, left and right told apart.
uint32_t mapKey(uint32_t code, uint32_t what) {
    switch (what) {
    case 0: {
        const Key *key = keyByCode(code);
        return key ? key->scan & 0xff : 0;
    }
    case 1:
    case 3: {
        // Without its 0xE0, a scan code the keypad shares with the keys
        // that move is one of those: the keypad's without Num Lock.
        const Key *key = code >= 0x47 && code <= 0x53 ? keyByScan(kExtended | code) : nullptr;
        if (!key)
            key = keyByScan(code);
        if (!key)
            return 0;
        if (what == 3 && key->virtualKey >= 0x10 && key->virtualKey <= 0x12)
            return 0xa0 + 2 * (key->virtualKey - 0x10) + (code == 0x36 ? 1 : 0);
        return key->virtualKey;
    }
    case 2: {
        const Key *key = keyByCode(code);
        return key ? uint32_t(std::toupper(uint8_t(key->plain))) : 0;
    }
    default:
        return 0;
    }
}

// What a key types with the keys down that the 256 bytes at `state` say; 0
// for nothing.
uint32_t typed(const Cpu &c, uint32_t code, uint32_t state) {
    const Key *key = keyByCode(code);
    if (!key || !key->plain)
        return 0;
    const auto down = [&](uint32_t k) { return state && (c.read8(state + k) & 0x80); };
    const bool letter = key->plain >= 'a' && key->plain <= 'z';
    if (down(0x11)) // Ctrl
        return letter ? uint32_t(key->plain - 'a' + 1) : 0;
    const bool capsLock = letter && state && (c.read8(state + 0x14) & 1);
    return uint8_t(down(0x10) != capsLock ? key->shifted : key->plain);
}

// Displays.

constexpr uint32_t kMonitor = 0x10008; // the one HMONITOR
constexpr std::string_view kDisplayName = "\\\\.\\DISPLAY1";
constexpr uint32_t kRefresh = 60;
constexpr std::array<std::array<int, 2>, 5> kSizes = {
    {{640, 480}, {800, 600}, {1024, 768}, {1280, 1024}, {1600, 1200}}};
constexpr std::array<int, 3> kDepths = {8, 16, 32};

struct DisplayMode {
    int width;
    int height;
    int bits;
};

// Where DEVMODE's display fields are, in each form.
struct ModeLayout {
    uint32_t size;
    uint32_t fields; // dmFields; dmSize is 4 bytes before
    uint32_t bits;   // dmBitsPerPel, dmPelsWidth, dmPelsHeight, dmDisplayFlags, dmDisplayFrequency
};
constexpr ModeLayout kNarrowMode = {124, 40, 104};
constexpr ModeLayout kWideMode = {188, 72, 168};

} // namespace

void Win32Process::addXpUserCalls() {
    const auto yes = [](Cpu &) { return 1u; };
    const char *u = kUser;

    // Messages have the same numbers in both forms. Their text goes about
    // the process as Windows-1252: SendMessageW turns WM_SETTEXT's and
    // WM_GETTEXT's from and to UTF-16, and a procedure sees it narrow.
    for (const char *name : {"PeekMessage",
                             "GetMessage",
                             "DispatchMessage",
                             "PostMessage",
                             "PostThreadMessage",
                             "SendNotifyMessage",
                             "DefWindowProc",
                             "DefDlgProc",
                             "CallWindowProc",
                             "GetWindowLong",
                             "SetWindowLong",
                             "GetWindowTextLength",
                             "SetWindowsHookEx",
                             "TranslateAccelerator",
                             "IsDialogMessage",
                             "SystemParametersInfo",
                             "LoadCursor",
                             "LoadIcon",
                             "CreateDialogIndirectParam",
                             "DialogBoxIndirectParam"})
        addSame(u, std::string(name) + "W", std::string(name) + "A");
    addMissing(u, "SendMessageW", 4, [this](Cpu &c) {
        constexpr uint32_t kSetText = 0x0c;
        constexpr uint32_t kGetText = 0x0d;
        const uint32_t message = c.arg(1);
        const uint32_t text = c.arg(3);
        Scratch scratch(*this);
        if (message == kSetText && text)
            return callStandIn(kUser, "SendMessageA", {c.arg(0), message, c.arg(2), scratch.text(wideString(c, text))});
        if (message == kGetText && text && c.arg(2)) {
            const uint32_t room = std::min(c.arg(2), 0x10000u);
            const uint32_t narrow = scratch.block(room);
            const uint32_t length = callStandIn(kUser, "SendMessageA", {c.arg(0), message, room, narrow});
            writeWide(c, text, c.string(narrow, room), room);
            return length;
        }
        return callStandIn(kUser, "SendMessageA", {c.arg(0), message, c.arg(2), text});
    });
    // SendMessageTimeout(window, message, wParam, lParam, flags, time,
    // result out): no window hangs, so the time never runs out.
    for (const char *suffix : {"A", "W"})
        addMissing(u, std::string("SendMessageTimeout") + suffix, 7, [this, suffix](Cpu &c) {
            if (!window(c.arg(0)))
                return 0u;
            const uint32_t result =
                callStandIn(kUser, std::string("SendMessage") + suffix, {c.arg(0), c.arg(1), c.arg(2), c.arg(3)});
            if (c.arg(6))
                c.write32(c.arg(6), result);
            return 1u;
        });
    // MsgWaitForMultipleObjectsEx(count, handles, time, wake mask, flags)
    if (provides(u, "MsgWaitForMultipleObjects"))
        addMissing(u, "MsgWaitForMultipleObjectsEx", 5, [this](Cpu &c) {
            constexpr uint32_t kWaitAll = 1;
            constexpr uint32_t kInputAvailable = 4;
            const uint32_t flags = c.arg(4);
            if ((flags & kInputAvailable) && !(flags & kWaitAll) && messageQueued())
                return c.arg(0); // a message seen before counts too
            return callStandIn(kUser, "MsgWaitForMultipleObjects",
                               {c.arg(0), c.arg(1), flags & kWaitAll, c.arg(2), c.arg(3)});
        });

    // Classes. The narrow one's name has to last, as GetClassInfoA gives
    // its address back.
    const auto registerClass = [this](Cpu &c, uint32_t fields, uint32_t count, const char *narrow) {
        Scratch scratch(*this);
        const uint32_t copy = scratch.block(4 * count);
        for (uint32_t i = 0; i < count; ++i)
            c.write32(copy + 4 * i, c.read32(fields + 4 * i));
        std::vector<uint32_t> kept;
        const uint32_t first = count > 10 ? 1 : 0;         // WNDCLASSEX's size comes first
        for (const uint32_t at : {first + 8, first + 9}) { // the menu's and the class's names
            const uint32_t name = c.read32(fields + 4 * at);
            if (name < 0x10000)
                continue;
            const std::string text = wideString(c, name);
            kept.push_back(_arena->alloc(uint32_t(text.size() + 1)));
            c.writeString(kept.back(), text, uint32_t(text.size() + 1));
            c.write32(copy + 4 * at, kept.back());
        }
        const uint32_t atom = callStandIn(kUser, narrow, {copy});
        if (!atom)
            for (const uint32_t block : kept)
                _arena->free(block);
        return atom;
    };
    addMissing(u, "RegisterClassW", 1,
               [registerClass](Cpu &c) { return registerClass(c, c.arg(0), 10, "RegisterClassA"); });
    addMissing(u, "RegisterClassExW", 1,
               [registerClass](Cpu &c) { return registerClass(c, c.arg(0), 12, "RegisterClassExA"); });
    addMissing(u, "UnregisterClassA", 2, [this](Cpu &c) {
        const std::string name = c.arg(0) >= 0x10000 ? text::toLower(c.string(c.arg(0))) : std::string();
        if (!_classes.count(name)) {
            setLastError(kErrorClassMissing);
            return 0u;
        }
        for (const auto &[handle, win] : _windows)
            if (text::toLower(win.className) == name) {
                setLastError(kErrorClassHasWindows);
                return 0u;
            }
        _classes.erase(name);
        return 1u;
    });
    addWide(u, "UnregisterClass", "s-");
    // GetClassLong and SetClassLong: the class's fields, but for its extra bytes.
    const auto classField = [this](uint32_t handle, uint32_t index) -> uint32_t * {
        const Window *win = window(handle);
        const auto cls = win ? _classes.find(text::toLower(win->className)) : _classes.end();
        if (cls == _classes.end())
            return nullptr;
        auto &fields = cls->second.fields;
        switch (int32_t(index)) {
        case -26:
            return &fields[0]; // GCL_STYLE
        case -24:
            return &fields[1]; // GCL_WNDPROC
        case -20:
            return &fields[2]; // GCL_CBCLSEXTRA
        case -18:
            return &fields[3]; // GCL_CBWNDEXTRA
        case -16:
            return &fields[4]; // GCL_HMODULE
        case -14:
            return &fields[5]; // GCL_HICON
        case -12:
            return &fields[6]; // GCL_HCURSOR
        case -10:
            return &fields[7]; // GCL_HBRBACKGROUND
        default:
            return nullptr;
        }
    };
    addMissing(u, "GetClassLongA", 2, [this, classField](Cpu &c) {
        const uint32_t *field = classField(c.arg(0), c.arg(1));
        if (!field)
            setLastError(kErrorInvalidParameter);
        return field ? *field : 0u;
    });
    addMissing(u, "SetClassLongA", 3, [this, classField](Cpu &c) {
        uint32_t *field = classField(c.arg(0), c.arg(1));
        if (!field) {
            setLastError(kErrorInvalidParameter);
            return 0u;
        }
        return std::exchange(*field, c.arg(2));
    });
    addSame(u, "GetClassLongW", "GetClassLongA");
    addSame(u, "SetClassLongW", "SetClassLongA");
    // GetClassName(window, out, room)
    addMissing(u, "GetClassNameA", 3, [this](Cpu &c) {
        const Window *win = window(c.arg(0));
        if (!win || !c.writeString(c.arg(1), win->className, c.arg(2)))
            return 0u;
        return uint32_t(std::min<size_t>(win->className.size(), c.arg(2) - 1));
    });
    addWide(u, "GetClassName", "-on");

    // Windows.
    addWide(u, "CreateWindowEx", "-ss---------");
    addWide(u, "SetWindowText", "-s");
    addWide(u, "GetWindowText", "-on");
    addWide(u, "FindWindow", "ss");
    addWide(u, "RegisterWindowMessage", "s");
    addWide(u, "SetProp", "-s-");
    addWide(u, "GetProp", "-s");
    addWide(u, "RemoveProp", "-s");
    addWide(u, "LoadAccelerators", "-s");
    addWide(u, "CreateDialogParam", "-s---");
    addWide(u, "DialogBoxParam", "-s---");
    addWide(u, "SetDlgItemText", "--s");
    addWide(u, "GetDlgItemText", "--on");
    // MessageBoxEx's last argument is the language of the buttons.
    for (const char *suffix : {"A", "W"})
        addMissing(u, std::string("MessageBoxEx") + suffix, 5, [this, suffix](Cpu &c) {
            return callStandIn(kUser, std::string("MessageBox") + suffix, {c.arg(0), c.arg(1), c.arg(2), c.arg(3)});
        });
    addMissing(u, "AllowSetForegroundWindow", 1, yes);
    // The caption never flashes; what's given back is whether the window
    // was active.
    const auto flash = [this](uint32_t handle) {
        return window(handle) && callStandIn(kUser, "GetActiveWindow", {}) == handle ? 1u : 0u;
    };
    addMissing(u, "FlashWindow", 2, [flash](Cpu &c) { return flash(c.arg(0)); });
    addMissing(u, "FlashWindowEx", 1, [flash](Cpu &c) { return flash(c.read32(c.arg(0) + 4)); });
    // SetWindowPlacement(window, WINDOWPLACEMENT*): the place it has when
    // neither minimized nor maximized (+28), and how it's shown (+8).
    addMissing(u, "SetWindowPlacement", 2, [this](Cpu &c) {
        const uint32_t in = c.arg(1);
        if (!window(c.arg(0)) || !c.valid(in, 44) || c.read32(in) != 44)
            return 0u;
        std::array<int, 4> place;
        for (uint32_t i = 0; i < 4; ++i)
            place[i] = int32_t(c.read32(in + 28 + 4 * i));
        moveWindow(c.arg(0), place[0], place[1], place[2] - place[0], place[3] - place[1]);
        callStandIn(kUser, "ShowWindow", {c.arg(0), c.read32(in + 8)});
        return 1u;
    });
    // EnumWindows(callback, data): the top-level windows, until it says 0.
    addMissing(u, "EnumWindows", 2, [this](Cpu &c) {
        std::vector<uint32_t> found;
        for (const auto &[handle, win] : _windows)
            if (!(win.style & kWsChild))
                found.push_back(handle);
        for (const uint32_t handle : found)
            if (window(handle) && !callGuest(c.arg(0), {handle, c.arg(1)}))
                return 0u;
        return 1u;
    });

    // The pointer. It never leaves a window as far as the program is told,
    // so WM_MOUSELEAVE isn't sent.
    addMissing(u, "TrackMouseEvent", 1, yes);
    addMissing("COMCTL32.dll", "_TrackMouseEvent", 1, yes);
    addMissing(u, "GetCursor", 0, [this](Cpu &) { return _cursor; });
    addMissing(u, "GetCursorInfo", 1, [this](Cpu &c) {
        const uint32_t out = c.arg(0);
        if (!c.valid(out, 20) || c.read32(out) != 20) {
            setLastError(kErrorInvalidParameter);
            return 0u;
        }
        c.write32(out + 4, cursorShown() ? 1 : 0); // CURSOR_SHOWING
        c.write32(out + 8, _cursor);
        c.write32(out + 12, uint32_t(cursorX));
        c.write32(out + 16, uint32_t(cursorY));
        return 1u;
    });
    addMissing(u, "GetClipCursor", 1, [this](Cpu &c) {
        if (!c.valid(c.arg(0), 16))
            return 0u;
        const std::array<int, 4> clip = _clip.value_or(std::array<int, 4>{0, 0, screenWidth, screenHeight});
        for (uint32_t i = 0; i < 4; ++i)
            c.write32(c.arg(0) + 4 * i, uint32_t(clip[i]));
        return 1u;
    });
    addMissing(u, "GetDoubleClickTime", 0, [](Cpu &) { return 500u; }); // mouseButton()'s
    // An icon or cursor is only a number here (LoadCursorA).
    addMissing(u, "DestroyCursor", 1, yes);
    addMissing(u, "DestroyIcon", 1, yes);
    // So it has no bitmaps for GetIconInfo(icon, ICONINFO*) to give.
    addMissing(u, "GetIconInfo", 2, [this](Cpu &) {
        setLastError(kErrorInvalidCursor);
        return 0u;
    });
    // SetSystemCursor(cursor, which): the host's pointers aren't the
    // program's to change, so they stay as they are; Windows takes the
    // cursor, which as a number needs nothing doing.
    addMissing(u, "SetSystemCursor", 2, [this](Cpu &c) {
        if (!c.arg(0)) {
            setLastError(kErrorInvalidCursor);
            return 0u;
        }
        return 1u;
    });
    // LoadImage(module, name, type, width, height, flags): icons and
    // cursors, as LoadIconA and LoadCursorA give them. Bitmaps, and files,
    // aren't read.
    for (const char *suffix : {"A", "W"})
        addMissing(u, std::string("LoadImage") + suffix, 6, [this, suffix](Cpu &c) {
            constexpr uint32_t kFromFile = 0x10;
            const uint32_t type = c.arg(2);
            if ((type != 1 && type != 2) || (c.arg(5) & kFromFile)) {
                if (output)
                    output("LoadImage: bitmaps and files aren't read\n");
                setLastError(kErrorNotSupported);
                return 0u;
            }
            return callStandIn(kUser, std::string(type == 1 ? "LoadIcon" : "LoadCursor") + suffix,
                               {c.arg(0), c.arg(1)});
        });

    // Characters. CharLower and CharUpper take a string, or a character
    // where the pointer's high half is 0.
    const auto changeCase = [](Cpu &c, bool wide, bool toUpper) {
        const auto change = [toUpper](uint32_t ch) {
            // Latin-1's letters have their capitals 0x20 below, but for the
            // multiplication and division signs.
            const bool lowerCase = (ch >= 'a' && ch <= 'z') || (ch >= 0xe0 && ch <= 0xfe && ch != 0xf7);
            const bool upperCase = (ch >= 'A' && ch <= 'Z') || (ch >= 0xc0 && ch <= 0xde && ch != 0xd7);
            return toUpper && lowerCase ? ch - 0x20 : !toUpper && upperCase ? ch + 0x20 : ch;
        };
        const uint32_t text = c.arg(0);
        if (text < 0x10000)
            return change(text);
        const uint32_t unit = wide ? 2 : 1;
        for (uint32_t at = text; c.valid(at, unit); at += unit) {
            const uint32_t ch = wide ? c.read16(at) : c.read8(at);
            if (!ch)
                break;
            wide ? c.write16(at, uint16_t(change(ch))) : c.write8(at, uint8_t(change(ch)));
        }
        return text;
    };
    for (const bool wide : {false, true}) {
        const std::string suffix = wide ? "W" : "A";
        const uint32_t unit = wide ? 2 : 1;
        addMissing(u, "CharLower" + suffix, 1, [changeCase, wide](Cpu &c) { return changeCase(c, wide, false); });
        addMissing(u, "CharUpper" + suffix, 1, [changeCase, wide](Cpu &c) { return changeCase(c, wide, true); });
        addMissing(u, "CharNext" + suffix, 1, [wide, unit](Cpu &c) {
            const uint32_t at = c.arg(0);
            return (wide ? c.read16(at) : c.read8(at)) ? at + unit : at;
        });
        addMissing(u, "CharPrev" + suffix, 2,
                   [unit](Cpu &c) { return c.arg(1) > c.arg(0) ? c.arg(1) - unit : c.arg(0); });
    }
    // wsprintfW and wvsprintfW.
    const auto formatWide = [this](Cpu &c, uint32_t out, uint32_t format, uint32_t args) {
        const std::string text = formatWideArguments(*this, wideString(c, format), args, true);
        const uint32_t length = uint32_t(std::min<size_t>(kMaxFormatted - 1, text.size()));
        return writeWide(c, out, text, length + 1) ? length : 0xffffffffu;
    };
    if (!provides(u, "wsprintfW"))
        provideCdecl(u, "wsprintfW",
                     [formatWide](Cpu &c) { return formatWide(c, c.arg(0), c.arg(1), c.reg[Cpu::ESP] + 12); });
    addMissing(u, "wvsprintfW", 3, [formatWide](Cpu &c) { return formatWide(c, c.arg(0), c.arg(1), c.arg(2)); });

    // GDI32's text, given with its length.
    const char *g = "GDI32.dll";
    addWide(g, "CreateFont", "-------------s");
    addMissing(g, "TextOutW", 5, [this, g](Cpu &c) {
        Scratch scratch(*this);
        const std::string text = wideString(c, c.arg(3), std::min(c.arg(4), 0x10000u));
        return callStandIn(g, "TextOutA", {c.arg(0), c.arg(1), c.arg(2), scratch.text(text), uint32_t(text.size())});
    });
    for (const std::string name : {"GetTextExtentPoint32", "GetTextExtentPoint"})
        addMissing(g, name + "W", 4, [this, g, name](Cpu &c) {
            Scratch scratch(*this);
            const std::string text = wideString(c, c.arg(1), std::min(c.arg(2), 0x10000u));
            return callStandIn(g, name + "A", {c.arg(0), scratch.text(text), uint32_t(text.size()), c.arg(3)});
        });
    // DrawTextExA(dc, text, count, RECT*, format, DRAWTEXTPARAMS*): DrawTextA's,
    // within the margins the parameters give; tabs are as DrawTextA has them.
    if (provides(u, "DrawTextA"))
        addMissing(u, "DrawTextExA", 6, [this, u](Cpu &c) {
            constexpr uint32_t kCalcRect = 0x400;
            const uint32_t params = c.arg(5);
            const uint32_t given = c.arg(3);
            if ((params && (!c.valid(params, 20) || c.read32(params) != 20)) || !c.valid(given, 16)) {
                setLastError(kErrorInvalidParameter);
                return 0u;
            }
            const uint32_t left = params ? c.read32(params + 8) : 0;
            const uint32_t right = params ? c.read32(params + 12) : 0;
            Scratch scratch(*this);
            const uint32_t rect = scratch.block(16);
            c.write32(rect, c.read32(given) + left);
            c.write32(rect + 4, c.read32(given + 4));
            c.write32(rect + 8, c.read32(given + 8) - right);
            c.write32(rect + 12, c.read32(given + 12));
            const uint32_t height = callStandIn(u, "DrawTextA", {c.arg(0), c.arg(1), c.arg(2), rect, c.arg(4)});
            if (height && (c.arg(4) & kCalcRect)) {
                c.write32(given + 8, c.read32(rect + 8) + right);
                c.write32(given + 12, c.read32(rect + 12));
            }
            if (height && params)
                c.write32(params + 16, c.arg(2) == ~0u ? uint32_t(c.string(c.arg(1)).size()) : c.arg(2));
            return height;
        });
    // GetObjectW(object, size, buffer): GetObjectA's, but for a font's
    // LOGFONTW, whose face is UTF-16.
    addMissing(g, "GetObjectW", 3, [this, g](Cpu &c) {
        constexpr uint32_t kNarrow = 60;
        constexpr uint32_t kWide = 92;
        constexpr uint32_t kFace = 28;
        if (!_fonts.contains(c.arg(0)))
            return callStandIn(g, "GetObjectA", {c.arg(0), c.arg(1), c.arg(2)});
        if (!c.arg(2))
            return kWide;
        Scratch scratch(*this);
        const uint32_t narrow = scratch.block(kNarrow);
        const uint32_t n = std::min(c.arg(1), kWide);
        if (callStandIn(g, "GetObjectA", {c.arg(0), kNarrow, narrow}) != kNarrow || !c.valid(c.arg(2), n))
            return 0u;
        const uint32_t wide = scratch.block(kWide);
        for (uint32_t i = 0; i < kFace; ++i)
            c.write8(wide + i, c.read8(narrow + i));
        writeWide(c, wide + kFace, c.string(narrow + kFace, 32), 32);
        for (uint32_t i = 0; i < n; ++i)
            c.write8(c.arg(2) + i, c.read8(wide + i));
        return n;
    });
    // EnumFontsA(dc, face, callback, data): Reluva's GDI has one font, which
    // draws every face asked for; it's listed as "System", a raster font
    // with the context's metrics, when that or no face is asked for. The
    // callback's last answer is given back; with no call, 1, as nothing
    // stopped the list.
    if (provides(g, "GetTextMetricsA"))
        addMissing(g, "EnumFontsA", 4, [this, g](Cpu &c) {
            constexpr uint32_t kRasterFont = 1; // RASTER_FONTTYPE
            constexpr std::string_view kFace = "System";
            if (c.arg(1) && !text::equalsIgnoreCase(c.string(c.arg(1), 32), kFace))
                return 1u;
            Scratch scratch(*this);
            const uint32_t logFont = scratch.block(60);
            const uint32_t metrics = scratch.block(56);
            if (!callStandIn(g, "GetTextMetricsA", {c.arg(0), metrics}))
                return 0u;
            c.write32(logFont, c.read32(metrics));           // lfHeight: tmHeight
            c.write32(logFont + 16, c.read32(metrics + 28)); // lfWeight: tmWeight
            c.writeString(logFont + 28, std::string(kFace), 32);
            return callGuest(c.arg(2), {logFont, metrics, kRasterFont, c.arg(3)});
        });
    // DPtoLP(dc, POINT*, count): a unit a pixel, as the one mapping mode
    // is MM_TEXT, so a point moves by the window's origin less the viewport's.
    if (provides(g, "GetViewportOrgEx") && provides(g, "GetWindowOrgEx"))
        addMissing(g, "DPtoLP", 3, [this, g](Cpu &c) {
            const uint32_t points = c.arg(1);
            const uint32_t count = c.arg(2);
            if (count > 0x1000000 || !c.valid(points, count * 8))
                return 0u;
            Scratch scratch(*this);
            const uint32_t origins = scratch.block(16);
            if (!callStandIn(g, "GetViewportOrgEx", {c.arg(0), origins}) ||
                !callStandIn(g, "GetWindowOrgEx", {c.arg(0), origins + 8}))
                return 0u;
            const uint32_t dx = c.read32(origins + 8) - c.read32(origins);
            const uint32_t dy = c.read32(origins + 12) - c.read32(origins + 4);
            for (uint32_t i = 0; i < count; ++i) {
                c.write32(points + 8 * i, c.read32(points + 8 * i) + dx);
                c.write32(points + 8 * i + 4, c.read32(points + 8 * i + 4) + dy);
            }
            return 1u;
        });

    addXpDisplayCalls();
    addXpKeyboardCalls();
}

// The display: one, with the modes most have, and one monitor showing it.

void Win32Process::addXpDisplayCalls() {
    const char *u = kUser;
    // EnumDisplaySettings(device, number, DEVMODE*): a mode by its number,
    // or the desktop's own (-1, and -2 the registry's).
    const auto enumMode = [this](Cpu &c, const ModeLayout &layout) {
        const uint32_t out = c.arg(2);
        if (!c.valid(out, layout.size))
            return 0u;
        DisplayMode mode{screenWidth, screenHeight, screenBits};
        const uint32_t number = c.arg(1);
        if (number < uint32_t(-2)) {
            if (number >= kSizes.size() * kDepths.size())
                return 0u;
            const auto &size = kSizes[number % kSizes.size()];
            mode = {size[0], size[1], kDepths[number / kSizes.size()]};
        }
        c.write32(out + layout.fields, 0x7c0000); // DM_BITSPERPEL to DM_DISPLAYFREQUENCY
        const uint32_t values[] = {uint32_t(mode.bits), uint32_t(mode.width), uint32_t(mode.height), 0, kRefresh};
        for (uint32_t i = 0; i < 5; ++i)
            c.write32(out + layout.bits + 4 * i, values[i]);
        return 1u;
    };
    addMissing(u, "EnumDisplaySettingsA", 3, [enumMode](Cpu &c) { return enumMode(c, kNarrowMode); });
    addMissing(u, "EnumDisplaySettingsW", 3, [enumMode](Cpu &c) { return enumMode(c, kWideMode); });
    addMissing(u, "EnumDisplaySettingsExA", 4, [enumMode](Cpu &c) { return enumMode(c, kNarrowMode); });
    addMissing(u, "EnumDisplaySettingsExW", 4, [enumMode](Cpu &c) { return enumMode(c, kWideMode); });
    const auto changeMode = [this](Cpu &c, uint32_t mode, uint32_t flags, const ModeLayout &layout) {
        if (!mode || layout.fields == kNarrowMode.fields)
            return callStandIn(kUser, "ChangeDisplaySettingsA", {mode, flags});
        if (!c.valid(mode, layout.size))
            return uint32_t(-5); // DISP_CHANGE_BADPARAM
        Scratch scratch(*this);
        const uint32_t narrow = scratch.block(kNarrowMode.size);
        c.write32(narrow + kNarrowMode.fields, c.read32(mode + layout.fields));
        for (uint32_t i = 0; i < 5; ++i)
            c.write32(narrow + kNarrowMode.bits + 4 * i, c.read32(mode + layout.bits + 4 * i));
        return callStandIn(kUser, "ChangeDisplaySettingsA", {narrow, flags});
    };
    addMissing(u, "ChangeDisplaySettingsW", 2,
               [changeMode](Cpu &c) { return changeMode(c, c.arg(0), c.arg(1), kWideMode); });
    // ChangeDisplaySettingsEx(device, mode, window, flags, parameters)
    addMissing(u, "ChangeDisplaySettingsExA", 5,
               [changeMode](Cpu &c) { return changeMode(c, c.arg(1), c.arg(3), kNarrowMode); });
    addMissing(u, "ChangeDisplaySettingsExW", 5,
               [changeMode](Cpu &c) { return changeMode(c, c.arg(1), c.arg(3), kWideMode); });
    // EnumDisplayDevices(device, number, DISPLAY_DEVICE*, flags): the
    // display, or with a device given, the monitor on it. The structure is
    // its size, a name (32 characters), a description (128) and the state,
    // then an identifier and a registry key (128 each), empty here.
    for (const bool wide : {false, true})
        addMissing(u, wide ? "EnumDisplayDevicesW" : "EnumDisplayDevicesA", 4, [wide](Cpu &c) {
            const uint32_t unit = wide ? 2 : 1;
            const uint32_t out = c.arg(2);
            const uint32_t state = out + 4 + 160 * unit;
            if (c.arg(1) != 0 || !c.valid(out, 8 + 160 * unit) || c.read32(out) < 8 + 160 * unit ||
                !c.valid(out, c.read32(out)))
                return 0u;
            const uint32_t end = out + std::min(c.read32(out), 8 + 416 * unit);
            for (uint32_t at = out + 4; at < end; ++at)
                c.write8(at, 0);
            const std::string name = std::string(kDisplayName) + (c.arg(0) ? "\\Monitor0" : "");
            const std::string description = c.arg(0) ? "Monitor" : "Reluva";
            wide ? writeWide(c, out + 4, name, 32) : c.writeString(out + 4, name, 32);
            wide ? writeWide(c, out + 68, description, 128) : c.writeString(out + 36, description, 128);
            c.write32(state, c.arg(0) ? 3 : 5); // the display attached and primary; the monitor active and attached
            return 1u;
        });

    const auto monitorOf = [this](std::array<int, 4> rect, uint32_t flags) {
        const bool there = rect[0] < screenWidth && rect[1] < screenHeight && rect[2] > 0 && rect[3] > 0;
        return there || flags ? kMonitor : 0u;
    };
    const auto readRect = [](const Cpu &c, uint32_t at) {
        std::array<int, 4> rect;
        for (uint32_t i = 0; i < 4; ++i)
            rect[i] = int32_t(c.read32(at + 4 * i));
        return rect;
    };
    addMissing(u, "MonitorFromPoint", 3, [monitorOf](Cpu &c) {
        const int x = int32_t(c.arg(0));
        const int y = int32_t(c.arg(1));
        return monitorOf({x, y, x + 1, y + 1}, c.arg(2));
    });
    addMissing(u, "MonitorFromRect", 2,
               [monitorOf, readRect](Cpu &c) { return monitorOf(readRect(c, c.arg(0)), c.arg(1)); });
    addMissing(u, "MonitorFromWindow", 2, [this, monitorOf, readRect](Cpu &c) {
        Scratch scratch(*this);
        const uint32_t rect = scratch.block(16);
        callStandIn(kUser, "GetWindowRect", {c.arg(0), rect});
        return monitorOf(readRect(c, rect), c.arg(1));
    });
    // GetMonitorInfo(monitor, MONITORINFO*): its place, the part free of
    // the taskbar (all of it), MONITORINFOF_PRIMARY, and in MONITORINFOEX
    // the display's name.
    const auto monitorInfo = [this](Cpu &c, bool wide) {
        const uint32_t out = c.arg(1);
        const uint32_t extended = wide ? 104 : 72;
        const uint32_t size = c.valid(out, 4) ? c.read32(out) : 0;
        if (c.arg(0) != kMonitor || (size != 40 && size != extended) || !c.valid(out, size)) {
            setLastError(kErrorInvalidParameter);
            return 0u;
        }
        const uint32_t fields[] = {0, 0, uint32_t(screenWidth), uint32_t(screenHeight),
                                   0, 0, uint32_t(screenWidth), uint32_t(screenHeight),
                                   1};
        for (uint32_t i = 0; i < std::size(fields); ++i)
            c.write32(out + 4 + 4 * i, fields[i]);
        if (size == extended)
            wide ? writeWide(c, out + 40, kDisplayName, 32) : c.writeString(out + 40, kDisplayName, 32);
        return 1u;
    };
    addMissing(u, "GetMonitorInfoA", 2, [monitorInfo](Cpu &c) { return monitorInfo(c, false); });
    addMissing(u, "GetMonitorInfoW", 2, [monitorInfo](Cpu &c) { return monitorInfo(c, true); });
    // EnumDisplayMonitors(dc, within, callback, data)
    addMissing(u, "EnumDisplayMonitors", 4, [this, monitorOf, readRect](Cpu &c) {
        if (c.arg(1) && !monitorOf(readRect(c, c.arg(1)), 0))
            return 1u;
        Scratch scratch(*this);
        const uint32_t rect = scratch.block(16);
        c.write32(rect + 8, uint32_t(screenWidth));
        c.write32(rect + 12, uint32_t(screenHeight));
        return callGuest(c.arg(2), {kMonitor, c.arg(0), rect, c.arg(3)}) ? 1u : 0u;
    });
    // GetSystemMetrics, with the measures that came with several monitors.
    const uint32_t metrics = provided(u, "GetSystemMetrics");
    stdcall(u, "GetSystemMetrics", 1, [this, metrics](Cpu &c) {
        switch (c.arg(0)) {
        case 78:
            return uint32_t(screenWidth); // SM_CXVIRTUALSCREEN
        case 79:
            return uint32_t(screenHeight); // SM_CYVIRTUALSCREEN
        case 80:                           // SM_CMONITORS
        case 81:                           // SM_SAMEDISPLAYFORMAT
            return 1u;
        default:
            return callGuest(metrics, {c.arg(0)});
        }
    });
}

void Win32Process::addXpKeyboardCalls() {
    const char *u = kUser;
    const auto layout = [](Cpu &) { return kUsLayout; };
    addMissing(u, "GetKeyboardLayout", 1, layout);
    addMissing(u, "LoadKeyboardLayoutA", 2, layout);
    addMissing(u, "LoadKeyboardLayoutW", 2, layout);
    addMissing(u, "ActivateKeyboardLayout", 2, layout);
    addMissing(u, "GetKeyboardLayoutNameA", 1, [](Cpu &c) { return c.writeString(c.arg(0), "00000409", 9) ? 1u : 0u; });
    addMissing(u, "GetKeyboardLayoutNameW", 1, [](Cpu &c) { return writeWide(c, c.arg(0), "00000409", 9) ? 1u : 0u; });
    addMissing(u, "GetKeyboardLayoutList", 2, [](Cpu &c) {
        if (c.arg(0))
            c.write32(c.arg(1), kUsLayout);
        return 1u;
    });
    // GetKeyboardType(what): an enhanced keyboard of 101 or 102 keys, with
    // 12 function keys.
    addMissing(u, "GetKeyboardType", 1, [](Cpu &c) { return c.arg(0) == 0 ? 4u : c.arg(0) == 2 ? 12u : 0u; });

    for (const char *suffix : {"A", "W"}) {
        addMissing(u, std::string("MapVirtualKey") + suffix, 2, [](Cpu &c) { return mapKey(c.arg(0), c.arg(1)); });
        addMissing(u, std::string("MapVirtualKeyEx") + suffix, 3, [](Cpu &c) { return mapKey(c.arg(0), c.arg(1)); });
    }
    // GetKeyNameText(lParam, out, room): the scan code in bits 16 to 23, 24
    // for an extended key, 25 not to tell left from right.
    addMissing(u, "GetKeyNameTextA", 3, [](Cpu &c) {
        uint32_t scan = c.arg(0) >> 16 & 0x1ff;
        if (c.arg(0) & 1u << 25) {
            if (scan == 0x36)
                scan = 0x2a;
            else if (scan == (kExtended | 0x1d) || scan == (kExtended | 0x38))
                scan &= 0xff;
        }
        const Key *key = keyByScan(scan);
        if (!key)
            return 0u;
        const std::string name = key->name ? key->name : std::string(1, char(std::toupper(uint8_t(key->plain))));
        return c.writeString(c.arg(1), name, c.arg(2)) ? uint32_t(std::min<size_t>(name.size(), c.arg(2) - 1)) : 0u;
    });
    addWide(u, "GetKeyNameText", "-on");

    // ToAscii(key, scan code, key states, out, flags) and its Ex: a
    // character as a 16-bit word; how many. No key of this layout is dead.
    const auto toAscii = [](Cpu &c) {
        const uint32_t ch = typed(c, c.arg(0), c.arg(2));
        if (ch)
            c.write16(c.arg(3), uint16_t(ch));
        return ch ? 1u : 0u;
    };
    addMissing(u, "ToAscii", 5, toAscii);
    addMissing(u, "ToAsciiEx", 6, toAscii);
    // ToUnicode(key, scan code, key states, out, room, flags)
    const auto toUnicode = [](Cpu &c) {
        const uint32_t ch = typed(c, c.arg(0), c.arg(2));
        if (!ch || !c.arg(4))
            return 0u;
        c.write16(c.arg(3), uint16_t(ch));
        if (c.arg(4) > 1)
            c.write16(c.arg(3) + 2, 0);
        return 1u;
    };
    addMissing(u, "ToUnicode", 6, toUnicode);
    addMissing(u, "ToUnicodeEx", 7, toUnicode);
    // VkKeyScan(character): the key that types it, 0x100 with Shift; -1 if none.
    const auto keyFor = [](uint32_t ch) {
        for (const Key &key : kKeys)
            if (key.plain && uint8_t(key.plain) == ch)
                return key.virtualKey;
        for (const Key &key : kKeys)
            if (key.shifted && uint8_t(key.shifted) == ch)
                return 0x100 | key.virtualKey;
        return 0xffffffffu;
    };
    addMissing(u, "VkKeyScanA", 1, [keyFor](Cpu &c) { return keyFor(c.arg(0) & 0xff); });
    addMissing(u, "VkKeyScanW", 1, [keyFor](Cpu &c) { return keyFor(c.arg(0) & 0xffff); });
    addMissing(u, "VkKeyScanExA", 2, [keyFor](Cpu &c) { return keyFor(c.arg(0) & 0xff); });
    addMissing(u, "VkKeyScanExW", 2, [keyFor](Cpu &c) { return keyFor(c.arg(0) & 0xffff); });
}

} // namespace reluva::x86
