// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// USER32's windows and messages, and the little of GDI32 that's asked for,
// as Microsoft documents them. Nothing is drawn: a window is a record of its
// class's procedure, place and size, which the engine shows however it
// likes. Messages the engine posts (its input) wait in one queue, which
// PeekMessageA reads and DispatchMessageA hands to the window's procedure.
// The sizes of frames and captions are Windows 98's at 96 dpi.

#include "emulation/x86/win32.h"

#include "common/events.h"
#include "common/text.h"
#include "emulation/x86/format.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <utility>

namespace reluva::x86 {

namespace {

enum : uint32_t {
    kWmCreate = 0x1,
    kWmDestroy = 0x2,
    kWmMove = 0x3,
    kWmSize = 0x5,
    kWmActivate = 0x6,
    kWmSetFocus = 0x7,
    kWmKillFocus = 0x8,
    kWmEnable = 0x0a,
    kWmSetText = 0x0c,
    kWmGetText = 0x0d,
    kWmGetTextLength = 0x0e,
    kWmPaint = 0x0f,
    kWmClose = 0x10,
    kWmQuit = 0x12,
    kWmShowWindow = 0x18,
    kWmActivateApp = 0x1c,
    kWmCancelMode = 0x1f,
    kWmDrawItem = 0x2b,
    kWmNcCreate = 0x81,
    kWmNcDestroy = 0x82,
    kWmKeyDown = 0x100,
    kWmChar = 0x102,
    kWmSysKeyDown = 0x104,
    kWmSysChar = 0x106,
    kWmInitDialog = 0x110,
    kWmCommand = 0x111,
    kWmSysCommand = 0x112,
    kWmTimer = 0x113
};
constexpr uint32_t kUserTimerMinimum = 10;
constexpr uint32_t kUserTimerMaximum = 0x7fffffff;
constexpr uint32_t kScClose = 0xf060;
constexpr uint32_t kWhCbt = 5;
constexpr uint32_t kHcbtCreateWnd = 3;
constexpr uint32_t kMfByPosition = 0x0400;
constexpr uint32_t kMfDisabled = 0x0003;
constexpr uint32_t kMfNonString = 0x0904; // MF_SEPARATOR | MF_OWNERDRAW | MF_BITMAP
constexpr uint32_t kWsBorder = 0x00800000;
constexpr uint32_t kWsDlgFrame = 0x00400000;
constexpr uint32_t kWsCaption = 0x00c00000;
constexpr uint32_t kWsThickFrame = 0x00040000;
constexpr uint32_t kWsVisible = 0x10000000;
constexpr uint32_t kWsMinimize = 0x20000000;
constexpr uint32_t kWsDisabled = 0x08000000;
constexpr uint32_t kWsMaximize = 0x01000000;
constexpr uint32_t kWsChild = 0x40000000;
constexpr uint32_t kWsGroup = 0x00020000;
constexpr uint32_t kWsClipChildren = 0x02000000;
constexpr uint32_t kWsExDlgModalFrame = 0x0001;
constexpr uint32_t kWsExClientEdge = 0x0200;
constexpr uint32_t kWsExStaticEdge = 0x20000;
constexpr uint32_t kCwUseDefault = 0x80000000u;
constexpr int kCaption = 19;
constexpr int kMenu = 19;
constexpr int kFixedFrame = 3;
constexpr int kSizeFrame = 4;
constexpr int kBorder = 1;
// Handles that are only ever passed back: icons and cursors, device
// contexts.
constexpr uint32_t kResourceHandles = 0x20000;
constexpr uint32_t kNullBrush = 5;
constexpr uint32_t kDesktopWindow = 0x10004;
constexpr uint32_t kButtonTypeMask = 0x0f;
constexpr uint32_t kAutoCheckBox = 3;
constexpr uint32_t kRadioButton = 4;
constexpr uint32_t kGroupBox = 7;
constexpr uint32_t kAutoRadioButton = 9;

struct WindowHook : KernelObject {
    WindowHook(uint32_t threadId, uint32_t address) : thread(threadId), procedure(address) {}

    uint32_t thread;
    uint32_t procedure;
};

struct DeferredWindowPositions : KernelObject {
    std::vector<std::array<uint32_t, 7>> changes;
};

struct Menu : KernelObject {
    struct Item {
        uint32_t id;
        uint32_t flags;
        uint32_t data;
        std::string label;
    };
    std::vector<Item> items;
};

struct Accelerators : KernelObject {
    struct Entry {
        uint16_t flags;
        uint16_t key;
        uint16_t command;
    };
    std::vector<Entry> entries;
};

struct WindowTimer {
    uint32_t interval;
    uint32_t deadline;
    uint32_t callback;
};

struct DialogTemplate {
    struct Item {
        uint32_t style;
        uint32_t exStyle;
        uint32_t id;
        std::array<int, 4> bounds;
        std::string className;
        std::string title;
    };

    uint32_t style;
    uint32_t exStyle;
    std::array<int, 4> bounds;
    std::string title;
    std::vector<Item> items;
};

struct TemplateText {
    std::string text;
    uint16_t ordinal = 0;
};

std::optional<TemplateText> readTemplateText(Cpu &cpu, uint32_t &address) {
    if (!cpu.valid(address, 2))
        return std::nullopt;
    if (cpu.read16(address) == 0xffff) {
        if (!cpu.valid(address, 4))
            return std::nullopt;
        address += 4;
        return TemplateText{"", cpu.read16(address - 2)};
    }
    TemplateText item;
    while (cpu.valid(address, 2)) {
        const uint16_t ch = cpu.read16(address);
        address += 2;
        if (!ch)
            return item;
        item.text.push_back(char(text::toWindows1252(ch)));
    }
    return std::nullopt;
}

std::optional<DialogTemplate> readDialog(Cpu &cpu, uint32_t address) {
    if (!address || !cpu.valid(address, 4))
        return std::nullopt;
    const bool extended = cpu.read16(address + 2) == 0xffff;
    const uint32_t headerSize = extended ? 26 : 18;
    if (!cpu.valid(address, headerSize) || (extended && cpu.read16(address) != 1))
        return std::nullopt;
    auto bounds = [&](uint32_t at) {
        // At 96 dpi, the 8-point dialog font has base units of about 6 by 13 pixels.
        return std::array{int16_t(cpu.read16(at)) * 6 / 4, int16_t(cpu.read16(at + 2)) * 13 / 8,
                          int16_t(cpu.read16(at + 4)) * 6 / 4, int16_t(cpu.read16(at + 6)) * 13 / 8};
    };
    DialogTemplate dialog{cpu.read32(address + (extended ? 12 : 0)),
                          cpu.read32(address + (extended ? 8 : 4)),
                          bounds(address + (extended ? 18 : 10)),
                          {},
                          {}};
    const uint16_t count = cpu.read16(address + (extended ? 16 : 8));
    address += headerSize;
    if (!readTemplateText(cpu, address) || !readTemplateText(cpu, address))
        return std::nullopt;
    const auto title = readTemplateText(cpu, address);
    if (!title)
        return std::nullopt;
    dialog.title = title->text;
    if (dialog.style & 0x40) { // DS_SETFONT
        const uint32_t fontSize = extended ? 6 : 2;
        if (!cpu.valid(address, fontSize))
            return std::nullopt;
        address += fontSize;
        if (!readTemplateText(cpu, address))
            return std::nullopt;
    }
    static constexpr std::array kClasses = {"button", "edit", "static", "listbox", "scrollbar", "combobox"};
    const uint32_t itemSize = extended ? 24 : 18;
    for (uint32_t i = 0; i < count; ++i) {
        address = (address + 3) & ~3u;
        if (!cpu.valid(address, itemSize))
            return std::nullopt;
        DialogTemplate::Item item{cpu.read32(address + (extended ? 8 : 0)),
                                  cpu.read32(address + 4),
                                  extended ? cpu.read32(address + 20) : cpu.read16(address + 16),
                                  bounds(address + (extended ? 12 : 8)),
                                  {},
                                  {}};
        address += itemSize;
        const auto cls = readTemplateText(cpu, address);
        const auto label = readTemplateText(cpu, address);
        if (!cls || !label || !cpu.valid(address, 2))
            return std::nullopt;
        if (cls->ordinal >= 0x80 && size_t(cls->ordinal - 0x80) < kClasses.size())
            item.className = kClasses[cls->ordinal - 0x80];
        else
            item.className = cls->text;
        item.title = label->text;
        dialog.items.push_back(std::move(item));
        const uint32_t extra = cpu.read16(address);
        // A standard template counts the size word itself. An extended one counts only the data.
        const uint32_t extraSize = extended ? 2 + extra : std::max(extra, 2u);
        if ((!extended && extra == 1) || !cpu.valid(address, extraSize))
            return std::nullopt;
        address += extraSize;
    }
    return dialog;
}

struct PaintRegion {
    std::array<int, 4> bounds;
    bool erase;
};

std::string lower(std::string s) {
    for (char &c : s)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// How far the frame (and caption, and menu) reach in from each side of a
// window with this style: left, top, right, bottom.
struct Insets {
    int left;
    int top;
    int right;
    int bottom;
};
Insets frameOf(uint32_t style, bool menu, uint32_t exStyle = 0) {
    int edge = 0;
    if (style & kWsThickFrame)
        edge = kSizeFrame;
    else if ((style & kWsCaption) == kWsCaption || (style & kWsDlgFrame))
        edge = kFixedFrame;
    else if (style & kWsBorder)
        edge = kBorder;
    if (exStyle & kWsExDlgModalFrame)
        edge = std::max(edge, kFixedFrame);
    if (exStyle & kWsExClientEdge)
        edge += 2;
    else if (exStyle & kWsExStaticEdge)
        edge += 1;
    const int top = edge + ((style & kWsCaption) == kWsCaption ? kCaption : 0) + (menu ? kMenu : 0);
    return {edge, top, edge, edge};
}

} // namespace

uint32_t Win32Process::systemColor(uint32_t index) {
    // The classic Windows colour scheme.
    static constexpr uint32_t kColors[] = {
        0xc0c0c0, 0x808000, 0x800000, 0x808080, 0xc0c0c0, 0xffffff, 0x000000, 0x000000, 0x000000,
        0xffffff, 0xc0c0c0, 0xc0c0c0, 0x808080, 0x800000, 0xffffff, 0xc0c0c0, 0x808080, 0x808080,
        0x000000, 0xc0c0c0, 0xffffff, 0x000000, 0xdfdfdf, 0x000000, 0xe1ffff,
    };
    return index < std::size(kColors) ? kColors[index] : 0u;
}

const Win32Process::Window *Win32Process::window(uint32_t handle) const {
    auto it = _windows.find(handle);
    return it == _windows.end() ? nullptr : &it->second;
}

std::optional<std::array<int, 4>> Win32Process::clientArea(uint32_t handle) const {
    if (handle == kDesktopWindow)
        return std::array<int, 4>{0, 0, screenWidth, screenHeight};
    const Window *w = window(handle);
    if (!w)
        return std::nullopt;
    const Insets f = frameOf(w->style, false, w->exStyle);
    int x = w->x;
    int y = w->y;
    const Window *child = w;
    for (size_t depth = 0; (child->style & kWsChild) && depth < _windows.size(); ++depth) {
        const Window *parent = window(child->parent);
        if (!parent)
            break;
        const Insets parentFrame = frameOf(parent->style, false, parent->exStyle);
        x += parent->x + parentFrame.left;
        y += parent->y + parentFrame.top;
        child = parent;
    }
    return std::array<int, 4>{x + f.left, y + f.top, std::max(0, w->width - f.left - f.right),
                              std::max(0, w->height - f.top - f.bottom)};
}

// Input.

bool windowsKey(uint32_t k, uint32_t &vk, uint32_t &scan) {
    // Scan codes of the letters a to z, and of the digits 1 to 9 then 0, on
    // a US keyboard.
    static const uint8_t kLetters[26] = {0x1e, 0x30, 0x2e, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32,
                                         0x31, 0x18, 0x19, 0x10, 0x13, 0x1f, 0x14, 0x16, 0x2f, 0x11, 0x2d, 0x15, 0x2c};
    static const uint8_t kKeypad[10] = {0x52, 0x4f, 0x50, 0x51, 0x4b, 0x4c, 0x4d, 0x47, 0x48, 0x49};
    struct Entry {
        uint32_t key;
        uint32_t vk;
        uint32_t scan;
    };
    static const Entry kOthers[] = {
        {key::kReturn, 0x0d, 0x1c},
        {key::kEscape, 0x1b, 0x01},
        {key::kBackspace, 0x08, 0x0e},
        {key::kTab, 0x09, 0x0f},
        {key::kSpace, 0x20, 0x39},
        {key::kDelete, 0x2e, 0x153},
        {key::kInsert, 0x2d, 0x152},
        {key::kHome, 0x24, 0x147},
        {key::kEnd, 0x23, 0x14f},
        {key::kPageUp, 0x21, 0x149},
        {key::kPageDown, 0x22, 0x151},
        {key::kUp, 0x26, 0x148},
        {key::kDown, 0x28, 0x150},
        {key::kLeft, 0x25, 0x14b},
        {key::kRight, 0x27, 0x14d},
        {key::kLShift, 0x10, 0x2a},
        {key::kRShift, 0x10, 0x36},
        {key::kLCtrl, 0x11, 0x1d},
        {key::kRCtrl, 0x11, 0x11d},
        {key::kLAlt, 0x12, 0x38},
        {key::kRAlt, 0x12, 0x138},
        {key::kKpPeriod, 0x6e, 0x53},
        {key::kKpEnter, 0x0d, 0x11c},
        {'-', 0xbd, 0x0c},
        {'=', 0xbb, 0x0d},
        {'[', 0xdb, 0x1a},
        {']', 0xdd, 0x1b},
        {';', 0xba, 0x27},
        {'\'', 0xde, 0x28},
        {'`', 0xc0, 0x29},
        {'\\', 0xdc, 0x2b},
        {',', 0xbc, 0x33},
        {'.', 0xbe, 0x34},
        {'/', 0xbf, 0x35},
    };
    if (k >= 'a' && k <= 'z') {
        vk = 'A' + (k - 'a');
        scan = kLetters[k - 'a'];
        return true;
    }
    if (k >= '0' && k <= '9') {
        vk = k;
        scan = k == '0' ? 0x0b : 0x02 + (k - '1');
        return true;
    }
    if (k >= key::kF1 && k < key::kF1 + 12) {
        const uint32_t n = k - key::kF1;
        vk = 0x70 + n;
        scan = n < 10 ? 0x3b + n : 0x57 + (n - 10);
        return true;
    }
    if (k >= key::kKp0 && k < key::kKp0 + 10) {
        vk = 0x60 + (k - key::kKp0);
        scan = kKeypad[k - key::kKp0];
        return true;
    }
    for (const Entry &e : kOthers)
        if (e.key == k) {
            vk = e.vk;
            scan = e.scan;
            return true;
        }
    return false;
}

namespace {
constexpr uint32_t kWmSetCursor = 0x20;
constexpr uint32_t kHtClient = 1;
constexpr uint32_t kWmMouseMove = 0x200;
constexpr uint32_t kWmLButtonDown = 0x201;
constexpr uint32_t kWmLButtonUp = 0x202;
constexpr uint32_t kWmLButtonDblClk = 0x203;
constexpr uint32_t kWmMouseWheel = 0x20a;
constexpr uint32_t kWmKeyUp = 0x101;
constexpr uint32_t kCsDblClks = 0x8;
constexpr uint32_t kCbsTypeMask = 3;
constexpr uint32_t kCbsDropdown = 2;
constexpr uint32_t kCbsDropdownList = 3;
constexpr uint32_t kDoubleClickMs = 500;
constexpr int kDoubleClickDistance = 4;
// MK_ flags for buttons 0, 1, 2.
constexpr uint32_t kButtonFlags[3] = {0x1, 0x2, 0x10};
uint32_t point(int x, int y) {
    return uint32_t(uint16_t(int16_t(x))) | uint32_t(uint16_t(int16_t(y))) << 16;
}
} // namespace

uint32_t Win32Process::cursorResource(uint32_t cursor) {
    return cursor >= kResourceHandles && cursor < kStockObjects ? cursor - kResourceHandles : 0;
}

uint32_t Win32Process::pointerWindow() const {
    if (!paintOnShow)
        return mainWindow();
    if (window(_captureWindow))
        return _captureWindow;
    for (auto it = _windows.rbegin(); it != _windows.rend(); ++it) {
        if ((it->second.style & kButtonTypeMask) == kGroupBox && lower(it->second.className) == "button")
            continue;
        auto area = clientArea(it->first);
        if (area && (it->second.style & kCbsDropdown) && lower(it->second.className) == "combobox")
            (*area)[3] = std::min((*area)[3], kComboFieldHeight);
        if (!area || cursorX < (*area)[0] || cursorY < (*area)[1] || cursorX - (*area)[0] >= (*area)[2] ||
            cursorY - (*area)[1] >= (*area)[3])
            continue;
        const Window *item = &it->second;
        for (size_t depth = 0; item && depth < _windows.size(); ++depth) {
            if (!item->visible || (item->style & kWsDisabled))
                break;
            if (!(item->style & kWsChild))
                return it->first;
            item = window(item->parent);
        }
    }
    return 0;
}

const Cursor *Win32Process::cursorPicture() const {
    auto it = _cursorPictures.find(_cursor);
    return it == _cursorPictures.end() ? nullptr : &it->second;
}

void Win32Process::mouseMoveTo(int x, int y) {
    movePointerTo(x, y, true);
}

void Win32Process::movePointerTo(int x, int y, bool physical) {
    if (_clip) {
        x = std::clamp(x, (*_clip)[0], std::max((*_clip)[0], (*_clip)[2] - 1));
        y = std::clamp(y, (*_clip)[1], std::max((*_clip)[1], (*_clip)[3] - 1));
    }
    const int dx = x - cursorX;
    const int dy = y - cursorY;
    cursorX = x, cursorY = y;
    if (!physical && !dx && !dy)
        return;
    if (physical && (dx || dy))
        notify({RawInput::Kind::kMotion, dx, dy});
    if (const uint32_t w = pointerWindow())
        if (auto area = clientArea(w)) {
            // Windows doesn't ask a window that holds the capture.
            if (setCursorMessages && w != _captureWindow)
                postMessage(w, kWmSetCursor, w, kHtClient | kWmMouseMove << 16);
            postMessage(w, kWmMouseMove, _buttons, point(cursorX - (*area)[0], cursorY - (*area)[1]));
        }
}

void Win32Process::mouseButton(int button, bool down) {
    if (button < 0 || button > 2)
        return;
    const uint32_t flag = kButtonFlags[button];
    if (down)
        _buttons |= flag;
    else
        _buttons &= ~flag;
    _keysDown[button == 0 ? 1 : button == 1 ? 2 : 4] = down;
    notify({RawInput::Kind::kButton, button, down});
    const uint32_t w = pointerWindow();
    auto area = w ? clientArea(w) : std::nullopt;
    if (!area)
        return;
    // WM_LBUTTONDOWN/UP/DBLCLK, then the right button's three, then the
    // middle's.
    uint32_t message = kWmLButtonDown + 3 * uint32_t(button) + (down ? 0 : 1);
    if (down) {
        const uint32_t now = milliseconds();
        if ((window(w)->classStyle & kCsDblClks) && _lastClickButton == button &&
            now - _lastClickTime <= kDoubleClickMs && std::abs(cursorX - _lastClickX) <= kDoubleClickDistance &&
            std::abs(cursorY - _lastClickY) <= kDoubleClickDistance) {
            message = kWmLButtonDblClk + 3 * uint32_t(button);
            _lastClickButton = -1;
        } else {
            _lastClickButton = button;
            _lastClickTime = now;
            _lastClickX = cursorX, _lastClickY = cursorY;
        }
    }
    postMessage(w, message, _buttons, point(cursorX - (*area)[0], cursorY - (*area)[1]));
}

void Win32Process::mouseWheel(int delta) {
    notify({RawInput::Kind::kWheel, delta, 0});
    if (const uint32_t w = mainWindow())
        postMessage(w, kWmMouseWheel, _buttons | uint32_t(uint16_t(int16_t(delta))) << 16, point(cursorX, cursorY));
}

// WM_KEYDOWN and WM_KEYUP: lParam has the repeat count (1), the scan
// code, and for a release the previous-state and transition bits.
void Win32Process::key(uint32_t virtualKey, uint32_t scanCode, bool down) {
    const bool was = _keysDown[virtualKey & 0xff] != 0;
    _keysDown[virtualKey & 0xff] = down;
    notify({RawInput::Kind::kKey, int(scanCode), down});
    const uint32_t w = paintOnShow && window(_focusWindow) ? _focusWindow : mainWindow();
    if (!w)
        return;
    uint32_t lParam = 1 | (scanCode & 0xff) << 16 | (scanCode & 0x100 ? 1u << 24 : 0); // 0x100: an extended key
    if (down && was)
        lParam |= 1u << 30;
    if (!down)
        lParam |= 3u << 30;
    postMessage(w, down ? kWmKeyDown : kWmKeyUp, virtualKey, lParam);
}

void Win32Process::moveWindow(uint32_t handle, int x, int y, int width, int height) {
    auto it = _windows.find(handle);
    if (it == _windows.end())
        return;
    it->second.x = x, it->second.y = y, it->second.width = width, it->second.height = height;
}

uint32_t Win32Process::mainWindow() const {
    return _windows.empty() ? 0 : _windows.begin()->first;
}

void Win32Process::postMessage(uint32_t window, uint32_t message, uint32_t wParam, uint32_t lParam) {
    const Window *win = this->window(window);
    _messages.push_back({window, message, wParam, lParam, win ? win->thread : runningThreadId()});
}

bool Win32Process::messageQueued(uint32_t thread) const {
    return std::any_of(_messages.begin(), _messages.end(), [thread](const Message &m) { return m.thread == thread; });
}

bool Win32Process::newMessageQueued(uint32_t thread, uint32_t wakeMask) const {
    // QS_KEY, QS_MOUSEMOVE, QS_MOUSEBUTTON, QS_POSTMESSAGE, QS_TIMER, QS_PAINT,
    // QS_ALLPOSTMESSAGE; QS_SENDMESSAGE for one sent from another thread.
    if ((wakeMask & 0x40) && sentMessageWaiting(thread))
        return true;
    const auto kind = [](uint32_t message) -> uint32_t {
        if (message == kWmTimer)
            return 0x10;
        if (message == kWmPaint)
            return 0x20;
        if (message >= 0x100 && message <= 0x109)
            return 0x01;
        if (message == 0x200)
            return 0x02;
        if (message >= 0x201 && message <= 0x20e)
            return 0x04;
        return 0x08 | 0x100;
    };
    return std::any_of(_messages.begin(), _messages.end(), [&](const Message &m) {
        return m.thread == thread && !m.seen && (kind(m.message) & wakeMask) != 0;
    });
}

bool Win32Process::windowPaintPending() const {
    return _paintingWindow || std::any_of(_messages.begin(), _messages.end(), [this](const Message &message) {
               return message.message == kWmPaint && window(message.window);
           });
}

bool Win32Process::isBrush(uint32_t handle) const {
    return (handle >= kStockObjects && handle <= kStockObjects + kNullBrush) || object<SolidBrush>(handle);
}

std::optional<uint32_t> Win32Process::brushColor(uint32_t brush, bool systemColors) const {
    // WHITE_BRUSH, LTGRAY_BRUSH, GRAY_BRUSH, DKGRAY_BRUSH, BLACK_BRUSH
    static constexpr uint32_t kStockBrushes[] = {0xffffff, 0xc0c0c0, 0x808080, 0x404040, 0x000000};
    if (brush == 0)
        return kStockBrushes[0];
    if (systemColors && brush >= 1 && brush <= 31) // COLOR_ indices + 1
        return systemColor(brush - 1);
    if (brush >= kStockObjects && brush < kStockObjects + std::size(kStockBrushes))
        return kStockBrushes[brush - kStockObjects];
    if (const auto solid = object<SolidBrush>(brush))
        return solid->color;
    return std::nullopt;
}

bool Win32Process::registerWindowClass(const std::string &name, uint32_t proc, uint32_t classStyle) {
    const std::string key = lower(name);
    if (key.empty() || _classes.count(key))
        return false;
    auto &fields = _classes[key].fields;
    fields[0] = classStyle;
    fields[1] = proc;
    return true;
}

uint32_t Win32Process::sendMessage(uint32_t window, uint32_t message, uint32_t wParam, uint32_t lParam) {
    auto it = _windows.find(window);
    if (it == _windows.end() || !it->second.proc)
        return 0;
    uint32_t result = 0;
    // From inside the program, a fault goes on up through call(); only a
    // call from the engine itself sees it here.
    const bool alreadyPainting = _paintingWindow;
    _paintingWindow |= message == kWmPaint;
    const Error error = _cpu.call(it->second.proc, {window, message, wParam, lParam}, result);
    _paintingWindow = alreadyPainting;
    if (error) {
        if (output)
            output("A window procedure failed: " + error.message + "\n");
        return 0;
    }
    return result;
}

uint32_t Win32Process::sendAcrossThreads(uint32_t window, uint32_t message, uint32_t wParam, uint32_t lParam) {
    const auto it = _windows.find(window);
    const uint32_t self = runningThreadId();
    const auto alive = [this](uint32_t id) {
        return std::any_of(_threads.begin(), _threads.end(),
                           [id](const auto &t) { return t->id == id && !t->finished; });
    };
    if (!_hostThreads || !_running || it == _windows.end() || it->second.thread == self || !alive(it->second.thread))
        return sendMessage(window, message, wParam, lParam);
    const uint32_t target = it->second.thread;
    const auto sent = std::make_shared<SentMessage>(SentMessage{window, message, wParam, lParam, target});
    _sent.push_back(sent);
    while (!sent->done) {
        // While it waits, the sender still answers what's sent to it, as on
        // Windows: two threads sending to each other don't lock up.
        takeSentMessages();
        if (sent->done)
            break;
        const bool ready =
            wait([&] { return sent->done || sentMessageWaiting(self) || !alive(target); }, 0xffffffffu); // INFINITE
        if (!ready || (!sent->done && !alive(target)))
            break;
    }
    _sent.erase(std::remove(_sent.begin(), _sent.end(), sent), _sent.end());
    return sent->result;
}

bool Win32Process::sentMessageWaiting(uint32_t thread) const {
    return std::any_of(_sent.begin(), _sent.end(), [thread](const auto &s) { return s->thread == thread && !s->done; });
}

void Win32Process::takeSentMessages() {
    const uint32_t self = runningThreadId();
    while (true) {
        const auto it =
            std::find_if(_sent.begin(), _sent.end(), [self](const auto &s) { return s->thread == self && !s->done; });
        if (it == _sent.end())
            return;
        // Out of the list first: the procedure may send in turn.
        const std::shared_ptr<SentMessage> sent = *it;
        _sent.erase(it);
        sent->result = sendMessage(sent->window, sent->message, sent->wParam, sent->lParam);
        sent->done = true;
    }
}

void Win32Process::addUserStandIns() {
    // Standard controls are registered when USER32 is installed.
    stdcall("COMCTL32.dll", "InitCommonControls", 0, [](Cpu &) { return 0u; });
    stdcall("COMCTL32.dll", "#17", 0, [](Cpu &) { return 0u; });
    const char *u = "USER32.dll";
    const char *g = "GDI32.dll";
    provideCdecl(u, "wsprintfA", [](Cpu &c) {
        const std::string text = formatPrintf(c, c.arg(1), c.reg[Cpu::ESP] + 12);
        const uint32_t length = uint32_t(std::min<size_t>(1023, text.size()));
        return c.arg(0) && c.writeString(c.arg(0), text, length + 1) ? length : 0xffffffffu;
    });
    // wvsprintfA(buffer, format, arguments): as wsprintfA, the arguments a list.
    stdcall(u, "wvsprintfA", 3, [](Cpu &c) {
        const std::string text = formatPrintf(c, c.arg(1), c.arg(2));
        const uint32_t length = uint32_t(std::min<size_t>(1023, text.size()));
        return c.arg(0) && c.writeString(c.arg(0), text, length + 1) ? length : 0xffffffffu;
    });
    auto rect = [](Cpu &c, uint32_t p, int left, int top, int right, int bottom) {
        c.write32(p, uint32_t(left));
        c.write32(p + 4, uint32_t(top));
        c.write32(p + 8, uint32_t(right));
        c.write32(p + 12, uint32_t(bottom));
    };

    // Classes and windows.
    const auto registerName = [names = std::map<std::string, uint32_t>{}](Cpu &c) mutable {
        const std::string name = lower(c.string(c.arg(0)));
        if (name.empty())
            return 0u;
        if (auto found = names.find(name); found != names.end())
            return found->second;
        if (names.size() >= 0x4000)
            return 0u;
        const uint32_t id = 0xc000u + uint32_t(names.size());
        names.emplace(name, id);
        return id;
    };
    stdcall(u, "RegisterWindowMessageA", 1, registerName);
    stdcall(u, "RegisterClipboardFormatA", 1, registerName);
    // RegisterClassA(WNDCLASSA*): the procedure is at +4, the name at +36.
    const auto registerClass = [this](Cpu &c, uint32_t p) {
        if (!c.valid(p, 40))
            return 0u;
        const std::string name = lower(c.string(c.read32(p + 36)));
        if (name.empty() || _classes.count(name))
            return 0u;
        auto &fields = _classes[name].fields;
        for (uint32_t i = 0; i < fields.size(); ++i)
            fields[i] = c.read32(p + i * 4);
        return uint32_t(0xc000 + _classes.size()); // an atom
    };
    stdcall(u, "RegisterClassA", 1, [registerClass](Cpu &c) { return registerClass(c, c.arg(0)); });
    stdcall(u, "RegisterClassExA", 1, [registerClass](Cpu &c) { return registerClass(c, c.arg(0) + 4); });
    stdcall(u, "GetClassInfoA", 3, [this](Cpu &c) {
        const uint32_t instance = c.arg(0);
        const uint32_t name = c.arg(1);
        const uint32_t out = c.arg(2);
        if (name < 0x10000 || !out || !c.valid(out, 40))
            return 0u;
        const auto found = _classes.find(lower(c.string(name)));
        if (found == _classes.end() || (instance && instance != found->second.fields[4])) {
            setLastError(1411); // ERROR_CLASS_DOES_NOT_EXIST
            return 0u;
        }
        const auto &fields = found->second.fields;
        for (uint32_t i = 0; i < fields.size(); ++i)
            c.write32(out + i * 4, fields[i]);
        return 1u;
    });

    // MFC uses a thread-local creation hook to attach its C++ window before WM_NCCREATE.
    const auto hooks = std::make_shared<std::map<uint32_t, uint32_t>>();
    const auto threadId = [this]() { return _running ? _running->id : 0x104u; };
    stdcall(u, "SetWindowsHookExA", 4, [this, hooks, threadId](Cpu &c) {
        const uint32_t thread = c.arg(3);
        if (c.arg(0) != kWhCbt || !c.arg(1) || c.arg(2) || thread != threadId() || hooks->contains(thread)) {
            setLastError(50); // ERROR_NOT_SUPPORTED
            return 0u;
        }
        const uint32_t hook = addHandle(std::make_shared<WindowHook>(thread, c.arg(1)));
        hooks->emplace(thread, hook);
        return hook;
    });
    stdcall(u, "UnhookWindowsHookEx", 1, [this, hooks](Cpu &c) {
        const auto hook = object<WindowHook>(c.arg(0));
        if (!hook)
            return 0u;
        hooks->erase(hook->thread);
        return closeHandle(c.arg(0)) ? 1u : 0u;
    });
    // Only one local creation hook per thread is supported.
    stdcall(u, "CallNextHookEx", 4, [](Cpu &) { return 0u; });

    // CreateWindowExA: WM_NCCREATE then WM_CREATE go to the procedure, with
    // a CREATESTRUCTA; either saying no destroys the window again.
    stdcall(u, "CreateWindowExA", 12, [this, hooks, threadId](Cpu &c) {
        const uint32_t exStyle = c.arg(0);
        const uint32_t className = c.arg(1);
        const uint32_t title = c.arg(2);
        const uint32_t style = c.arg(3);
        const uint32_t param = c.arg(11);
        const uint32_t instance = c.arg(10);
        const uint32_t menu = c.arg(9);
        const uint32_t parent = c.arg(8);
        int x = int32_t(c.arg(4));
        int y = int32_t(c.arg(5));
        int w = int32_t(c.arg(6));
        int h = int32_t(c.arg(7));
        auto cls = _classes.find(lower(className < 0x10000 ? "" : c.string(className)));
        if (cls == _classes.end()) {
            setLastError(1407); // ERROR_CANNOT_FIND_WND_CLASS
            return 0u;
        }
        if (uint32_t(x) == kCwUseDefault)
            x = y = 0;
        if (uint32_t(w) == kCwUseDefault) {
            w = screenWidth;
            h = screenHeight;
        }
        const uint32_t handle = _nextWindow;
        _nextWindow += 4;
        Window &win = _windows[handle];
        win.className = c.string(className);
        win.title = title ? c.string(title) : std::string();
        win.proc = cls->second.fields[1];
        win.classStyle = cls->second.fields[0];
        win.extra.assign((std::min(cls->second.fields[3], 1024u) + 3) / 4, 0); // cbWndExtra, in longs
        win.style = style & ~kWsVisible;
        win.exStyle = exStyle;
        win.parent = parent;
        win.instance = instance;
        win.controlId = style & kWsChild ? menu : 0;
        win.x = x, win.y = y, win.width = w, win.height = h;
        win.thread = threadId();

        const uint32_t create = memory().alloc(56); // CREATESTRUCTA followed by CBT_CREATEWNDA
        if (!create) {
            _windows.erase(handle);
            return 0u;
        }
        const uint32_t fields[12] = {param,       instance,    menu,  parent, uint32_t(h), uint32_t(w),
                                     uint32_t(y), uint32_t(x), style, title,  className,   exStyle};
        for (int i = 0; i < 12; ++i)
            c.write32(create + 4 * uint32_t(i), fields[i]);
        uint32_t veto = 0;
        if (const auto found = hooks->find(threadId()); found != hooks->end()) {
            if (const auto hook = object<WindowHook>(found->second)) {
                c.write32(create + 48, create);
                c.write32(create + 52, 0);
                if (Error error = c.call(hook->procedure, {kHcbtCreateWnd, handle, create + 48}, veto))
                    c.abort(error.message);
            }
        }
        const bool made = !veto && sendMessage(handle, kWmNcCreate, 0, create) != 0 &&
                          int32_t(sendMessage(handle, kWmCreate, 0, create)) != -1;
        memory().free(create);
        if (!made) {
            _windows.erase(handle);
            return 0u;
        }
        if ((style & kWsVisible) && !paintOnShow) {
            uint32_t ignored = 0;
            if (Error error = c.call(standIn("USER32.dll", "ShowWindow"), {handle, 5}, ignored))
                c.abort(error.message);
        } else if (style & kWsVisible) {
            _windows[handle].visible = true;
            sendMessage(handle, kWmShowWindow, 1, 0);
            if (const auto area = clientArea(handle)) {
                const Insets frame = frameOf(style, false, exStyle);
                sendMessage(handle, kWmMove, 0, point(x + frame.left, y + frame.top));
                sendMessage(handle, kWmSize, 0, point((*area)[2], (*area)[3]));
            }
            uint32_t invalidated = 0;
            if (Error error = c.call(standIn("USER32.dll", "InvalidateRect"), {handle, 0, 1}, invalidated))
                c.abort(error.message);
        }
        return handle;
    });
    const auto systemMenus = std::make_shared<std::map<uint32_t, uint32_t>>();
    const auto paints = std::make_shared<std::map<uint32_t, PaintRegion>>();
    const auto activeWindow = std::make_shared<uint32_t>(0);
    const auto timers = std::make_shared<std::map<std::pair<uint32_t, uint32_t>, WindowTimer>>();
    stdcall(u, "DestroyWindow", 1, [this, systemMenus, paints, activeWindow, timers](Cpu &c) {
        const uint32_t handle = c.arg(0);
        if (!_windows.count(handle))
            return 0u;
        if (revealBehindWindow && _windows.at(handle).visible)
            revealBehindWindow(handle);
        std::vector<uint32_t> children;
        for (const auto &[child, win] : _windows)
            if ((win.style & kWsChild) && win.parent == handle)
                children.push_back(child);
        sendMessage(handle, kWmDestroy, 0, 0);
        for (const uint32_t child : children) {
            uint32_t ignored = 0;
            if (Error error = c.call(standIn("USER32.dll", "DestroyWindow"), {child}, ignored))
                c.abort(error.message);
        }
        sendMessage(handle, kWmNcDestroy, 0, 0);
        _windows.erase(handle);
        _dialogs.erase(handle);
        std::erase_if(*timers, [handle](const auto &entry) { return entry.first.first == handle; });
        if (_captureWindow == handle)
            _captureWindow = 0;
        if (*activeWindow == handle)
            *activeWindow = 0;
        if (_focusWindow == handle)
            _focusWindow = 0;
        paints->erase(handle);
        if (const auto menu = systemMenus->find(handle); menu != systemMenus->end()) {
            closeHandle(menu->second);
            systemMenus->erase(menu);
        }
        return 1u;
    });
    stdcall(u, "GetSystemMenu", 2, [this, systemMenus](Cpu &c) {
        const uint32_t handle = c.arg(0);
        if (!window(handle))
            return 0u;
        const auto existing = systemMenus->find(handle);
        if (c.arg(1)) {
            if (existing != systemMenus->end()) {
                closeHandle(existing->second);
                systemMenus->erase(existing);
            }
            return 0u;
        }
        if (existing != systemMenus->end())
            return existing->second;
        auto menu = std::make_shared<Menu>();
        menu->items = {{0xf120, 0, 0, "Restore"},  {0xf010, 0, 0, "Move"},     {0xf000, 0, 0, "Size"},
                       {0xf020, 0, 0, "Minimize"}, {0xf030, 0, 0, "Maximize"}, {0, 0x0800, 0, ""},
                       {kScClose, 0, 0, "Close"}};
        const uint32_t result = addHandle(std::move(menu));
        systemMenus->emplace(handle, result);
        return result;
    });
    const auto findMenuItem = [](Menu &menu, uint32_t item, uint32_t flags) {
        if (flags & kMfByPosition)
            return menu.items.begin() + std::min<size_t>(item, menu.items.size());
        return std::find_if(menu.items.begin(), menu.items.end(),
                            [item](const Menu::Item &entry) { return entry.id == item; });
    };
    const auto menuItem = [](Cpu &c, uint32_t flags, uint32_t id, uint32_t data) {
        return Menu::Item{id, flags, data, data && !(flags & kMfNonString) ? c.string(data) : std::string()};
    };
    stdcall(u, "CreatePopupMenu", 0, [this](Cpu &) { return addHandle(std::make_shared<Menu>()); });
    stdcall(u, "DestroyMenu", 1, [this](Cpu &c) { return object<Menu>(c.arg(0)) && closeHandle(c.arg(0)) ? 1u : 0u; });
    stdcall(u, "AppendMenuA", 4, [this, menuItem](Cpu &c) {
        const auto menu = object<Menu>(c.arg(0));
        if (!menu)
            return 0u;
        menu->items.push_back(menuItem(c, c.arg(1), c.arg(2), c.arg(3)));
        return 1u;
    });
    stdcall(u, "InsertMenuA", 5, [this, findMenuItem, menuItem](Cpu &c) {
        const auto menu = object<Menu>(c.arg(0));
        if (!menu)
            return 0u;
        const uint32_t flags = c.arg(2);
        const auto before = findMenuItem(*menu, c.arg(1), flags);
        if (before == menu->items.end() && !(flags & kMfByPosition) && c.arg(1) != 0xffffffffu)
            return 0u;
        menu->items.insert(before, menuItem(c, flags, c.arg(3), c.arg(4)));
        return 1u;
    });
    stdcall(u, "EnableMenuItem", 3, [this, findMenuItem](Cpu &c) {
        const auto menu = object<Menu>(c.arg(0));
        if (!menu)
            return 0xffffffffu;
        const auto entry = findMenuItem(*menu, c.arg(1), c.arg(2));
        if (entry == menu->items.end())
            return 0xffffffffu;
        const uint32_t previous = entry->flags & kMfDisabled;
        entry->flags = (entry->flags & ~kMfDisabled) | (c.arg(2) & kMfDisabled);
        return previous;
    });
    stdcall(u, "TrackPopupMenu", 7, [this](Cpu &c) {
        const auto menu = object<Menu>(c.arg(0));
        const uint32_t flags = c.arg(1);
        const uint32_t owner = c.arg(5);
        if (!menu || !selectPopupMenu || !window(owner))
            return 0u;
        std::vector<PopupMenuItem> items;
        for (const auto &item : menu->items)
            items.push_back(
                {item.label, !(item.flags & (kMfDisabled | 0x10)), (item.flags & 8) != 0, (item.flags & 0x800) != 0});
        const auto selected = selectPopupMenu(items, int32_t(c.arg(2)), int32_t(c.arg(3)), flags);
        // The host processes the selection's button release inside the popup.
        _buttons &= ~1u;
        _keysDown[1] = false;
        if (!selected || *selected >= items.size() || !items[*selected].enabled || items[*selected].separator)
            return 0u;
        const uint32_t id = menu->items[*selected].id;
        if (flags & 0x100) // TPM_RETURNCMD
            return id;
        if (!(flags & 0x80)) // TPM_NONOTIFY
            postMessage(owner, kWmCommand, id, 0);
        return 1u;
    });
    stdcall(u, "SetCapture", 1,
            [this](Cpu &c) { return window(c.arg(0)) ? std::exchange(_captureWindow, c.arg(0)) : 0u; });
    stdcall(u, "GetCapture", 0, [this](Cpu &) { return _captureWindow; });
    stdcall(u, "ReleaseCapture", 0, [this](Cpu &) { return std::exchange(_captureWindow, 0) ? 1u : 0u; });
    stdcall(u, "ChildWindowFromPointEx", 4, [this](Cpu &c) {
        const uint32_t parent = c.arg(0);
        const auto bounds = clientArea(parent);
        const int x = int32_t(c.arg(1));
        const int y = int32_t(c.arg(2));
        if (!bounds || x < 0 || y < 0 || x >= (*bounds)[2] || y >= (*bounds)[3])
            return 0u;
        const uint32_t flags = c.arg(3);
        for (auto it = _windows.rbegin(); it != _windows.rend(); ++it) {
            const Window &child = it->second;
            if (child.parent != parent || !(child.style & kWsChild) || ((flags & 1) && !child.visible) ||
                ((flags & 2) && (child.style & kWsDisabled)) || ((flags & 4) && (child.exStyle & 0x20)))
                continue;
            if (x >= child.x && y >= child.y && x - child.x < child.width && y - child.y < child.height)
                return it->first;
        }
        return parent;
    });
    stdcall(u, "GetParent", 1, [this](Cpu &c) {
        const Window *win = window(c.arg(0));
        return win ? win->parent : 0u;
    });
    const auto topChild = [this](uint32_t parent) {
        for (auto it = _windows.rbegin(); it != _windows.rend(); ++it)
            if (it->second.parent == parent && (!parent || (it->second.style & kWsChild)))
                return it->first;
        return 0u;
    };
    stdcall(u, "GetTopWindow", 1, [topChild](Cpu &c) { return topChild(c.arg(0)); });
    stdcall(u, "GetWindow", 2, [this, topChild](Cpu &c) {
        if (c.arg(0) == kDesktopWindow && c.arg(1) == 5)
            return topChild(0);
        const auto found = _windows.find(c.arg(0));
        if (found == _windows.end())
            return 0u;
        const Window &win = found->second;
        const uint32_t parent = (win.style & kWsChild) ? win.parent : 0u;
        const auto belongs = [parent](const Window &candidate) {
            return (candidate.style & kWsChild) ? parent && candidate.parent == parent : !parent;
        };
        switch (c.arg(1)) {
        case 0: // GW_HWNDFIRST
            for (auto it = _windows.rbegin(); it != _windows.rend(); ++it)
                if (belongs(it->second))
                    return it->first;
            break;
        case 1: // GW_HWNDLAST
            for (const auto &[handle, candidate] : _windows)
                if (belongs(candidate))
                    return handle;
            break;
        case 2: // GW_HWNDNEXT
            for (auto it = std::make_reverse_iterator(found); it != _windows.rend(); ++it)
                if (belongs(it->second))
                    return it->first;
            break;
        case 3: // GW_HWNDPREV
            for (auto it = std::next(found); it != _windows.end(); ++it)
                if (belongs(it->second))
                    return it->first;
            break;
        case 4: // GW_OWNER
            return (win.style & kWsChild) ? 0u : win.parent;
        case 5: // GW_CHILD
            return topChild(found->first);
        default:
            break;
        }
        return 0u;
    });
    const auto callDialogStandIn = [](Cpu &c, uint32_t entry, const std::vector<uint32_t> &args) {
        uint32_t result = 0;
        if (Error error = c.call(entry, args, result))
            c.abort(error.message);
        return result;
    };
    const uint32_t getWindowText = provided(u, "GetWindowTextA");
    stdcall(u, "GetWindowTextA", 3, [this, getWindowText, callDialogStandIn](Cpu &c) {
        return paintOnShow ? sendMessage(c.arg(0), kWmGetText, c.arg(2), c.arg(1))
                           : callDialogStandIn(c, getWindowText, {c.arg(0), c.arg(1), c.arg(2)});
    });
    const uint32_t getWindowTextLength = provided(u, "GetWindowTextLengthA");
    stdcall(u, "GetWindowTextLengthA", 1, [this, getWindowTextLength, callDialogStandIn](Cpu &c) {
        return paintOnShow ? sendMessage(c.arg(0), kWmGetTextLength, 0, 0)
                           : callDialogStandIn(c, getWindowTextLength, {c.arg(0)});
    });
    const uint32_t setWindowText = provided(u, "SetWindowTextA");
    stdcall(u, "SetWindowTextA", 2, [this, setWindowText, callDialogStandIn](Cpu &c) {
        return paintOnShow ? sendMessage(c.arg(0), kWmSetText, 0, c.arg(1))
                           : callDialogStandIn(c, setWindowText, {c.arg(0), c.arg(1)});
    });
    stdcall(u, "EnumChildWindows", 3, [this](Cpu &c) {
        const uint32_t root = c.arg(0);
        const uint32_t callback = c.arg(1);
        const uint32_t data = c.arg(2);
        if (!callback || (root && root != kDesktopWindow && !window(root)))
            return 0u;
        std::vector<uint32_t> children;
        for (const auto &[handle, win] : _windows) {
            if (!root || root == kDesktopWindow) {
                if (!(win.style & kWsChild))
                    children.push_back(handle);
                continue;
            }
            const Window *child = &win;
            for (size_t depth = 0; child && (child->style & kWsChild) && depth < _windows.size(); ++depth) {
                if (child->parent == root) {
                    children.push_back(handle);
                    break;
                }
                child = window(child->parent);
            }
        }
        for (const uint32_t handle : children) {
            if (!window(handle))
                continue;
            uint32_t more = 0;
            if (Error error = c.call(callback, {handle, data}, more)) {
                c.abort(error.message);
                return 0u;
            }
            if (!more)
                break;
        }
        return 1u;
    });
    const auto windowLong = [this](uint32_t handle, int32_t index) -> uint32_t * {
        const auto found = _windows.find(handle);
        if (found == _windows.end())
            return nullptr;
        Window &win = found->second;
        switch (index) {
        case -4: // GWL_WNDPROC
            return &win.proc;
        case -6: // GWL_HINSTANCE
            return &win.instance;
        case -8: // GWL_HWNDPARENT
            return &win.parent;
        case -12: // GWL_ID
            return &win.controlId;
        case -16: // GWL_STYLE
            return &win.style;
        case -20: // GWL_EXSTYLE
            return &win.exStyle;
        case -21: // GWL_USERDATA
            return &win.userData;
        default: // the class's extra bytes, a long at a time
            if (index >= 0 && index % 4 == 0 && size_t(index / 4) < win.extra.size())
                return &win.extra[size_t(index / 4)];
            return nullptr;
        }
    };
    stdcall(u, "GetWindowLongA", 2, [this, windowLong](Cpu &c) {
        if (int32_t(c.arg(1)) == -16)
            if (const Window *win = window(c.arg(0)))
                return win->style | (win->visible ? kWsVisible : 0u);
        const uint32_t *value = windowLong(c.arg(0), int32_t(c.arg(1)));
        return value ? *value : 0u;
    });
    stdcall(u, "SetWindowLongA", 3, [this, windowLong](Cpu &c) {
        if (int32_t(c.arg(1)) == -16) {
            const auto found = _windows.find(c.arg(0));
            if (found == _windows.end())
                return 0u;
            Window &win = found->second;
            const uint32_t old = win.style | (win.visible ? kWsVisible : 0u);
            const bool show = c.arg(2) & kWsVisible;
            if (win.visible && !show && revealBehindWindow)
                revealBehindWindow(found->first);
            win.visible = show;
            win.style = c.arg(2) & ~kWsVisible;
            return old;
        }
        uint32_t *value = windowLong(c.arg(0), int32_t(c.arg(1)));
        return value ? std::exchange(*value, c.arg(2)) : 0u;
    });
    stdcall(u, "CallWindowProcA", 5, [](Cpu &c) {
        uint32_t result = 0;
        if (const uint32_t procedure = c.arg(0)) {
            if (Error error = c.call(procedure, {c.arg(1), c.arg(2), c.arg(3), c.arg(4)}, result))
                c.abort(error.message);
        }
        return result;
    });
    // FindWindowA(class, title): either may be 0, matching any.
    stdcall(u, "FindWindowA", 2, [this](Cpu &c) {
        const std::string cls = c.arg(0) >= 0x10000 ? lower(c.string(c.arg(0))) : std::string();
        const std::string title = c.arg(1) ? c.string(c.arg(1)) : std::string();
        for (const auto &[handle, w] : _windows)
            if ((cls.empty() || lower(w.className) == cls) && (!c.arg(1) || w.title == title))
                return handle;
        return 0u;
    });
    // ShowWindow: the first time it's shown, the window is activated and the
    // application with it (WM_ACTIVATEAPP, WM_ACTIVATE, WM_SETFOCUS), as the
    // foreground window's is. Returns whether it was visible.
    const auto focus = [this](uint32_t handle) {
        const uint32_t previous = std::exchange(_focusWindow, handle);
        if (previous != handle) {
            if (previous)
                sendMessage(previous, kWmKillFocus, handle, 0);
            if (handle)
                sendMessage(handle, kWmSetFocus, previous, 0);
        }
        return previous;
    };
    stdcall(u, "SetFocus", 1, [this, focus](Cpu &c) {
        const uint32_t handle = c.arg(0);
        const Window *win = window(handle);
        if (handle && (!win || (win->style & kWsDisabled)))
            return 0u;
        return focus(handle);
    });
    stdcall(u, "GetFocus", 0, [this](Cpu &) { return _focusWindow; });
    stdcall(u, "GetWindowThreadProcessId", 2, [this](Cpu &c) {
        if (!window(c.arg(0)))
            return 0u;
        if (c.arg(1) && c.valid(c.arg(1), 4))
            c.write32(c.arg(1), 0x100); // GetCurrentProcessId's value
        return window(c.arg(0))->thread;
    });
    // EnumThreadWindows(thread, callback, data): the top-level windows the
    // thread made, in the order they were made, until the callback says 0.
    stdcall(u, "EnumThreadWindows", 3, [this](Cpu &c) {
        std::vector<uint32_t> found;
        for (const auto &[handle, win] : _windows)
            if (!(win.style & kWsChild) && win.thread == c.arg(0))
                found.push_back(handle);
        for (const uint32_t handle : found) {
            if (!window(handle))
                continue;
            uint32_t more = 0;
            if (Error error = c.call(c.arg(1), {handle, c.arg(2)}, more)) {
                c.abort(error.message);
                return 0u;
            }
            if (!more)
                return 0u;
        }
        return 1u;
    });
    // The input of every thread is the engine's, given to whichever
    // window it's for, so there's no state to share.
    stdcall(u, "AttachThreadInput", 3, [](Cpu &) { return 1u; });
    const auto activate = [this, activeWindow, focus](uint32_t handle) {
        if (*activeWindow == handle)
            return;
        const uint32_t previous = std::exchange(*activeWindow, handle);
        const uint32_t previousFocus = _focusWindow;
        if (previous)
            sendMessage(previous, kWmActivate, 0, handle);
        else
            sendMessage(handle, kWmActivateApp, 1, 0);
        sendMessage(handle, kWmActivate, 1, previous); // WA_ACTIVE
        if (_focusWindow == previousFocus)
            focus(handle);
    };
    stdcall(u, "ShowWindow", 2, [this, activate](Cpu &c) {
        auto it = _windows.find(c.arg(0));
        if (it == _windows.end())
            return 0u;
        const uint32_t handle = it->first;
        const bool was = it->second.visible;
        const uint32_t command = c.arg(1);
        const bool show = command != 0;
        if (was && !show && revealBehindWindow)
            revealBehindWindow(handle);
        it->second.visible = show;
        uint32_t &style = it->second.style;
        if (command == 2 || command == 6 || command == 7 || command == 11)
            style = (style & ~kWsMaximize) | kWsMinimize;
        else if (command == 3)
            style = (style & ~kWsMinimize) | kWsMaximize;
        else if (command == 1 || command == 9)
            style &= ~(kWsMinimize | kWsMaximize);
        if (show != was)
            sendMessage(handle, kWmShowWindow, show, 0);
        if (const Window *win = window(handle); win && show && !was && !(win->style & kWsChild))
            activate(handle);
        if (paintOnShow && show && !was && window(handle)) {
            uint32_t result = 0;
            if (Error error = c.call(standIn("USER32.dll", "InvalidateRect"), {handle, 0, 1}, result))
                c.abort(error.message);
        }
        return was ? 1u : 0u;
    });
    stdcall(u, "BringWindowToTop", 1, [this, activate](Cpu &c) {
        const uint32_t hwnd = c.arg(0);
        const Window *win = window(hwnd);
        if (!win)
            return 0u;
        if (!(win->style & kWsChild))
            activate(hwnd);
        return 1u;
    });
    stdcall(u, "GetForegroundWindow", 0, [activeWindow](Cpu &) { return *activeWindow; });
    stdcall(u, "GetActiveWindow", 0, [activeWindow](Cpu &) { return *activeWindow; });
    stdcall(u, "SetActiveWindow", 1, [this, activeWindow, activate](Cpu &c) {
        const uint32_t handle = c.arg(0);
        const Window *win = window(handle);
        if (!win || (win->style & (kWsChild | kWsDisabled)))
            return 0u;
        const uint32_t previous = *activeWindow;
        activate(handle);
        return previous;
    });
    stdcall(u, "IsWindow", 1, [this](Cpu &c) { return window(c.arg(0)) || c.arg(0) == kDesktopWindow ? 1u : 0u; });
    stdcall(u, "IsWindowVisible", 1, [this](Cpu &c) {
        const Window *win = window(c.arg(0));
        for (size_t depth = 0; win && win->visible && depth < _windows.size(); ++depth) {
            if (!(win->style & kWsChild))
                return 1u;
            win = window(win->parent);
        }
        return 0u;
    });
    // CloseWindow minimizes a window, OpenIcon restores it; nothing is
    // shown either way.
    stdcall(u, "CloseWindow", 1, [this](Cpu &c) {
        auto it = _windows.find(c.arg(0));
        if (it == _windows.end())
            return 0u;
        it->second.style |= kWsMinimize;
        return 1u;
    });
    stdcall(u, "OpenIcon", 1, [this](Cpu &c) {
        auto it = _windows.find(c.arg(0));
        if (it == _windows.end())
            return 0u;
        it->second.style &= ~kWsMinimize;
        return 1u;
    });
    stdcall(u, "IsIconic", 1, [this](Cpu &c) {
        const Window *win = window(c.arg(0));
        return win && (win->style & kWsMinimize) ? 1u : 0u;
    });
    stdcall(u, "IsWindowEnabled", 1, [this](Cpu &c) {
        const Window *win = window(c.arg(0));
        return win && !(win->style & kWsDisabled) ? 1u : 0u;
    });
    stdcall(u, "EnableWindow", 2, [this](Cpu &c) {
        const uint32_t hwnd = c.arg(0);
        const auto found = _windows.find(hwnd);
        if (found == _windows.end())
            return 0u;
        uint32_t &style = found->second.style;
        const bool wasDisabled = (style & kWsDisabled) != 0;
        const bool enable = c.arg(1) != 0;
        if (enable)
            style &= ~kWsDisabled;
        else
            style |= kWsDisabled;
        if (wasDisabled == enable) {
            if (!enable)
                sendMessage(hwnd, kWmCancelMode, 0, 0);
            sendMessage(hwnd, kWmEnable, enable, 0);
        }
        return wasDisabled ? 1u : 0u;
    });
    stdcall(u, "IsZoomed", 1, [this](Cpu &c) {
        const Window *win = window(c.arg(0));
        return win && (win->style & kWsMaximize) ? 1u : 0u;
    });
    stdcall(u, "GetLastActivePopup", 1, [this](Cpu &c) {
        const uint32_t owner = c.arg(0);
        if (!window(owner))
            return 0u;
        for (auto it = _windows.rbegin(); it != _windows.rend(); ++it) {
            const Window &win = it->second;
            if (win.parent == owner && !(win.style & kWsChild) && win.visible)
                return it->first;
        }
        return owner;
    });
    const auto removePaintMessage = [this](uint32_t hwnd) {
        std::erase_if(_messages,
                      [hwnd](const Message &message) { return message.window == hwnd && message.message == kWmPaint; });
    };
    stdcall(u, "ValidateRect", 2, [this, paints, removePaintMessage](Cpu &c) {
        const uint32_t hwnd = c.arg(0);
        if (!window(hwnd))
            return 0u;
        if (!c.arg(1)) {
            paints->erase(hwnd);
            removePaintMessage(hwnd);
        }
        return 1u;
    });
    stdcall(u, "GetUpdateRect", 3, [this, paints, rect](Cpu &c) {
        const auto region = paints->find(c.arg(0));
        if (c.arg(1) && c.valid(c.arg(1), 16)) {
            if (region != paints->end()) {
                const auto &bounds = region->second.bounds;
                rect(c, c.arg(1), bounds[0], bounds[1], bounds[2], bounds[3]);
            } else {
                rect(c, c.arg(1), 0, 0, 0, 0);
            }
        }
        return region != paints->end() ? 1u : 0u;
    });
    stdcall(u, "InvalidateRect", 3, [this, paints](Cpu &c) {
        const uint32_t hwnd = c.arg(0);
        const auto area = clientArea(hwnd);
        const uint32_t address = c.arg(1);
        if (!area || (address && !c.valid(address, 16)))
            return 0u;
        std::array bounds{0, 0, (*area)[2], (*area)[3]};
        if (address) {
            for (uint32_t i = 0; i < 4; ++i)
                bounds[i] = std::clamp(int32_t(c.read32(address + i * 4)), 0, (*area)[2 + i % 2]);
        }
        if (bounds[0] >= bounds[2] || bounds[1] >= bounds[3])
            return 1u;
        const auto [region, added] = paints->try_emplace(hwnd, PaintRegion{bounds, c.arg(2) != 0});
        if (added) {
            postMessage(hwnd, kWmPaint, 0, 0);
        } else {
            for (uint32_t i = 0; i < 2; ++i) {
                region->second.bounds[i] = std::min(region->second.bounds[i], bounds[i]);
                region->second.bounds[2 + i] = std::max(region->second.bounds[2 + i], bounds[2 + i]);
            }
            region->second.erase |= c.arg(2) != 0;
        }
        return 1u;
    });
    stdcall(u, "UpdateWindow", 1, [this, paints, removePaintMessage](Cpu &c) {
        const uint32_t hwnd = c.arg(0);
        if (!window(hwnd))
            return 0u;
        if (paints->contains(hwnd)) {
            removePaintMessage(hwnd);
            sendMessage(hwnd, kWmPaint, 0, 0);
        }
        return 1u;
    });
    stdcall(u, "BeginPaint", 2, [this, paints, removePaintMessage](Cpu &c) {
        const uint32_t hwnd = c.arg(0);
        const uint32_t structure = c.arg(1);
        if (!window(hwnd) || !structure || !c.valid(structure, 64))
            return 0u;
        uint32_t dc = 0;
        if (Error error = c.call(standIn("USER32.dll", "GetDC"), {hwnd}, dc)) {
            c.abort(error.message);
            return 0u;
        }
        const auto region = paints->find(hwnd);
        const PaintRegion paint = region == paints->end() ? PaintRegion{} : region->second;
        for (uint32_t offset = 0; offset < 64; offset += 4)
            c.write32(structure + offset, 0);
        c.write32(structure, dc);
        c.write32(structure + 4, paint.erase);
        for (uint32_t i = 0; i < 4; ++i)
            c.write32(structure + 8 + i * 4, uint32_t(paint.bounds[i]));
        paints->erase(hwnd);
        removePaintMessage(hwnd);
        return dc;
    });
    stdcall(u, "EndPaint", 2, [this](Cpu &c) {
        const uint32_t hwnd = c.arg(0);
        const uint32_t structure = c.arg(1);
        if (!structure || !c.valid(structure, 64))
            return 0u;
        uint32_t result = 0;
        if (Error error = c.call(standIn("USER32.dll", "ReleaseDC"), {hwnd, c.read32(structure)}, result)) {
            c.abort(error.message);
            return 0u;
        }
        const Window *win = window(hwnd);
        if (paintOnShow && win && win->visible && !(win->style & kWsClipChildren)) {
            // A parent's paint can cover its children when the DC does not clip them.
            const uint32_t invalidate = standIn("USER32.dll", "InvalidateRect");
            for (const auto &[handle, child] : _windows) {
                if (child.parent != hwnd || !child.visible || !(child.style & kWsChild))
                    continue;
                uint32_t ignored = 0;
                if (Error error = c.call(invalidate, {handle, 0, 0}, ignored))
                    c.abort(error.message);
            }
        }
        return result;
    });
    // SetWindowPos(window, after, x, y, cx, cy, flags): SWP_NOSIZE 1,
    // SWP_NOMOVE 2, SWP_SHOWWINDOW 0x40, SWP_HIDEWINDOW 0x80.
    const auto setWindowPos = [this](const std::array<uint32_t, 7> &args) {
        auto it = _windows.find(args[0]);
        if (it == _windows.end())
            return 0u;
        Window &w = it->second;
        const uint32_t flags = args[6];
        if ((flags & 0x80) && w.visible && revealBehindWindow)
            revealBehindWindow(it->first);
        if (!(flags & 2))
            w.x = int32_t(args[2]), w.y = int32_t(args[3]);
        if (!(flags & 1))
            w.width = int32_t(args[4]), w.height = int32_t(args[5]);
        if (flags & 0x40)
            w.visible = true;
        if (flags & 0x80)
            w.visible = false;
        return 1u;
    };
    stdcall(u, "SetWindowPos", 7, [setWindowPos](Cpu &c) {
        return setWindowPos({c.arg(0), c.arg(1), c.arg(2), c.arg(3), c.arg(4), c.arg(5), c.arg(6)});
    });
    stdcall(u, "MoveWindow", 6, [this](Cpu &c) {
        const uint32_t hwnd = c.arg(0);
        const Window *win = window(hwnd);
        if (!win)
            return 0u;
        const int x = int32_t(c.arg(1));
        const int y = int32_t(c.arg(2));
        const int width = int32_t(c.arg(3));
        const int height = int32_t(c.arg(4));
        const bool moved = win->x != x || win->y != y;
        const bool resized = win->width != width || win->height != height;
        const Insets frame = frameOf(win->style, false, win->exStyle);
        moveWindow(hwnd, x, y, width, height);
        if (moved)
            sendMessage(hwnd, kWmMove, 0, point(x + frame.left, y + frame.top));
        if (resized)
            if (const auto area = clientArea(hwnd))
                sendMessage(hwnd, kWmSize, 0, point((*area)[2], (*area)[3]));
        if (c.arg(5)) {
            uint32_t result = 0;
            Error error = c.call(standIn("USER32.dll", "InvalidateRect"), {hwnd, 0, 1}, result);
            if (!error)
                error = c.call(standIn("USER32.dll", "UpdateWindow"), {hwnd}, result);
            if (error)
                c.abort(error.message);
        }
        return 1u;
    });
    stdcall(u, "BeginDeferWindowPos", 1, [this](Cpu &c) {
        return int32_t(c.arg(0)) < 0 ? 0u : addHandle(std::make_shared<DeferredWindowPositions>());
    });
    stdcall(u, "DeferWindowPos", 8, [this](Cpu &c) {
        const uint32_t handle = c.arg(0);
        const auto batch = object<DeferredWindowPositions>(handle);
        if (!batch)
            return 0u;
        if (!window(c.arg(1))) {
            closeHandle(handle);
            return 0u;
        }
        batch->changes.push_back({c.arg(1), c.arg(2), c.arg(3), c.arg(4), c.arg(5), c.arg(6), c.arg(7)});
        return handle;
    });
    stdcall(u, "EndDeferWindowPos", 1, [this, setWindowPos](Cpu &c) {
        const uint32_t handle = c.arg(0);
        const auto batch = object<DeferredWindowPositions>(handle);
        if (!batch)
            return 0u;
        closeHandle(handle);
        for (const auto &change : batch->changes)
            if (!window(change[0]))
                return 0u;
        for (const auto &change : batch->changes)
            setWindowPos(change);
        return 1u;
    });
    stdcall(u, "GetWindowPlacement", 2, [this, rect](Cpu &c) {
        const Window *win = window(c.arg(0));
        const uint32_t out = c.arg(1);
        constexpr uint32_t kPlacementSize = 44;
        if (!win || !out || !c.valid(out, kPlacementSize) || c.read32(out) != kPlacementSize)
            return 0u;
        c.write32(out + 4, 0);
        const uint32_t show = !win->visible ? 0 : (win->style & kWsMinimize) ? 2 : (win->style & kWsMaximize) ? 3 : 1;
        c.write32(out + 8, show);
        for (uint32_t offset = 12; offset < 28; offset += 4)
            c.write32(out + offset, 0xffffffffu);
        rect(c, out + 28, win->x, win->y, win->x + win->width, win->y + win->height);
        return 1u;
    });
    stdcall(u, "GetWindowRect", 2, [this, rect](Cpu &c) {
        if (!c.arg(1) || !c.valid(c.arg(1), 16))
            return 0u;
        if (c.arg(0) == kDesktopWindow) {
            rect(c, c.arg(1), 0, 0, screenWidth, screenHeight);
            return 1u;
        }
        const Window *w = window(c.arg(0));
        const auto area = clientArea(c.arg(0));
        if (!w || !area)
            return 0u;
        const Insets f = frameOf(w->style, false, w->exStyle);
        const int x = (*area)[0] - f.left;
        const int y = (*area)[1] - f.top;
        rect(c, c.arg(1), x, y, x + w->width, y + w->height);
        return 1u;
    });
    stdcall(u, "SetRect", 5, [rect](Cpu &c) {
        if (!c.valid(c.arg(0), 16))
            return 0u;
        rect(c, c.arg(0), int32_t(c.arg(1)), int32_t(c.arg(2)), int32_t(c.arg(3)), int32_t(c.arg(4)));
        return 1u;
    });
    stdcall(u, "SetRectEmpty", 1, [](Cpu &c) {
        const uint32_t address = c.arg(0);
        if (!address || !c.valid(address, 16))
            return 0u;
        for (uint32_t offset = 0; offset < 16; offset += 4)
            c.write32(address + offset, 0);
        return 1u;
    });
    stdcall(u, "EqualRect", 2, [](Cpu &c) {
        const uint32_t first = c.arg(0);
        const uint32_t second = c.arg(1);
        if (!first || !second || !c.valid(first, 16) || !c.valid(second, 16))
            return 0u;
        for (uint32_t offset = 0; offset < 16; offset += 4)
            if (c.read32(first + offset) != c.read32(second + offset))
                return 0u;
        return 1u;
    });
    stdcall(u, "CopyRect", 2, [](Cpu &c) {
        const uint32_t destination = c.arg(0);
        const uint32_t source = c.arg(1);
        if (!destination || !source || !c.valid(destination, 16) || !c.valid(source, 16))
            return 0u;
        const std::array bounds{c.read32(source), c.read32(source + 4), c.read32(source + 8), c.read32(source + 12)};
        for (uint32_t i = 0; i < bounds.size(); ++i)
            c.write32(destination + i * 4, bounds[i]);
        return 1u;
    });
    stdcall(u, "OffsetRect", 3, [](Cpu &c) {
        const uint32_t address = c.arg(0);
        if (!address || !c.valid(address, 16))
            return 0u;
        for (uint32_t i = 0; i < 4; ++i)
            c.write32(address + i * 4, c.read32(address + i * 4) + c.arg(1 + i % 2));
        return 1u;
    });
    stdcall(u, "GetClientRect", 2, [this, rect](Cpu &c) {
        const auto area = clientArea(c.arg(0));
        if (!area || !c.arg(1) || !c.valid(c.arg(1), 16))
            return 0u;
        rect(c, c.arg(1), 0, 0, (*area)[2], (*area)[3]);
        return 1u;
    });
    stdcall(u, "SystemParametersInfoA", 4, [this, rect](Cpu &c) {
        const uint32_t out = c.arg(2);
        if (c.arg(0) != 0x30 || !out || !c.valid(out, 16)) // SPI_GETWORKAREA
            return 0u;
        rect(c, out, 0, 0, screenWidth, screenHeight);
        return 1u;
    });
    stdcall(u, "GetDesktopWindow", 0, [](Cpu &) { return kDesktopWindow; });
    const auto mapPoint = [this](Cpu &c, uint32_t direction) {
        const auto area = clientArea(c.arg(0));
        const uint32_t point = c.arg(1);
        if (!area || !point || !c.valid(point, 8))
            return 0u;
        c.write32(point, c.read32(point) + uint32_t((*area)[0]) * direction);
        c.write32(point + 4, c.read32(point + 4) + uint32_t((*area)[1]) * direction);
        return 1u;
    };
    stdcall(u, "ClientToScreen", 2, [mapPoint](Cpu &c) { return mapPoint(c, 1); });
    // MapWindowPoints(from, to, points, count): from one window's client
    // coordinates to another's (0: the screen's); the move, x in the low
    // word and y in the high.
    stdcall(u, "MapWindowPoints", 4, [this](Cpu &c) {
        auto origin = [this](uint32_t handle) -> std::optional<std::pair<int, int>> {
            if (!handle || handle == kDesktopWindow)
                return std::pair{0, 0};
            const auto area = clientArea(handle);
            if (!area)
                return std::nullopt;
            return std::pair{(*area)[0], (*area)[1]};
        };
        const auto from = origin(c.arg(0));
        const auto to = origin(c.arg(1));
        if (!from || !to)
            return 0u;
        const int dx = from->first - to->first;
        const int dy = from->second - to->second;
        const uint32_t points = c.arg(2);
        if (!c.valid(points, c.arg(3) * 8))
            return 0u;
        for (uint32_t i = 0; i < c.arg(3); ++i) {
            c.write32(points + 8 * i, c.read32(points + 8 * i) + uint32_t(dx));
            c.write32(points + 8 * i + 4, c.read32(points + 8 * i + 4) + uint32_t(dy));
        }
        return (uint32_t(dx) & 0xffff) | uint32_t(dy) << 16;
    });
    stdcall(u, "ScreenToClient", 2, [mapPoint](Cpu &c) { return mapPoint(c, uint32_t(-1)); });
    // AdjustWindowRect(rect, style, menu): the window's rectangle for a
    // client rectangle.
    const auto adjustWindowRect = [](Cpu &c, uint32_t exStyle) {
        const uint32_t p = c.arg(0);
        if (!p || !c.valid(p, 16))
            return 0u;
        const Insets f = frameOf(c.arg(1), c.arg(2) != 0, exStyle);
        c.write32(p, c.read32(p) - uint32_t(f.left));
        c.write32(p + 4, c.read32(p + 4) - uint32_t(f.top));
        c.write32(p + 8, c.read32(p + 8) + uint32_t(f.right));
        c.write32(p + 12, c.read32(p + 12) + uint32_t(f.bottom));
        return 1u;
    };
    stdcall(u, "AdjustWindowRect", 3, [adjustWindowRect](Cpu &c) { return adjustWindowRect(c, 0); });
    stdcall(u, "AdjustWindowRectEx", 4, [adjustWindowRect](Cpu &c) { return adjustWindowRect(c, c.arg(3)); });
    // The menu bar (there's none), the window's painting and its being at
    // the front: nothing to do.
    stdcall(u, "GetMenu", 1, [](Cpu &) { return 0u; });
    stdcall(u, "SetMenu", 2, [this](Cpu &c) { return window(c.arg(0)) ? 1u : 0u; });
    stdcall(u, "DrawMenuBar", 1, [](Cpu &) { return 1u; });
    stdcall(u, "RedrawWindow", 4, [](Cpu &) { return 1u; });
    stdcall(u, "SetForegroundWindow", 1, [this](Cpu &c) { return _windows.count(c.arg(0)) ? 1u : 0u; });
    // ChangeDisplaySettingsA(DEVMODEA*, flags): the desktop takes the
    // size and depth asked for (dmFields says which are given), unless only
    // tested (CDS_TEST); none asked for is the registry's mode, as it is.
    stdcall(u, "ChangeDisplaySettingsA", 2, [this](Cpu &c) {
        constexpr uint32_t kTest = 2;
        constexpr uint32_t kBitsField = 0x40000;
        constexpr uint32_t kWidthField = 0x80000;
        constexpr uint32_t kHeightField = 0x100000;
        const uint32_t mode = c.arg(0);
        if (!mode)
            return 0u; // DISP_CHANGE_SUCCESSFUL
        if (!c.valid(mode, 116))
            return uint32_t(-5); // DISP_CHANGE_BADPARAM
        const uint32_t fields = c.read32(mode + 40);
        const uint32_t bits = fields & kBitsField ? c.read32(mode + 104) : uint32_t(screenBits);
        const uint32_t width = fields & kWidthField ? c.read32(mode + 108) : uint32_t(screenWidth);
        const uint32_t height = fields & kHeightField ? c.read32(mode + 112) : uint32_t(screenHeight);
        if ((bits != 8 && bits != 16 && bits != 24 && bits != 32) || width < 320 || height < 200 || width > 4096 ||
            height > 4096)
            return uint32_t(-2); // DISP_CHANGE_BADMODE
        if (!(c.arg(1) & kTest)) {
            screenBits = int(bits);
            screenWidth = int(width);
            screenHeight = int(height);
        }
        return 0u;
    });
    stdcall(u, "GetSystemMetrics", 1, [this](Cpu &c) {
        switch (c.arg(0)) {
        case 0:
            return uint32_t(screenWidth); // SM_CXSCREEN
        case 1:
            return uint32_t(screenHeight); // SM_CYSCREEN
        case 4:
            return uint32_t(kCaption); // SM_CYCAPTION
        case 5:
        case 6:
            return uint32_t(kBorder); // SM_CXBORDER, SM_CYBORDER
        case 7:
        case 8:
            return uint32_t(kFixedFrame); // SM_CXFIXEDFRAME, SM_CYFIXEDFRAME
        case 15:
            return uint32_t(kMenu); // SM_CYMENU
        case 16:
            return uint32_t(screenWidth); // SM_CXFULLSCREEN
        case 17:
            return uint32_t(screenHeight - kCaption); // SM_CYFULLSCREEN
        case 32:
        case 33:
            return uint32_t(kSizeFrame); // SM_CXFRAME, SM_CYFRAME
        case 43:
            return 3u; // SM_CMOUSEBUTTONS
        default:
            return 0u;
        }
    });

    // Messages.
    stdcall(u, "PostMessageA", 4, [this](Cpu &c) {
        postMessage(c.arg(0), c.arg(1), c.arg(2), c.arg(3));
        return 1u;
    });
    stdcall(u, "SendMessageA", 4, [this](Cpu &c) { return sendAcrossThreads(c.arg(0), c.arg(1), c.arg(2), c.arg(3)); });
    // SendNotifyMessageA: sent at once to a window of the calling thread,
    // else posted, without waiting for it to be handled.
    stdcall(u, "SendNotifyMessageA", 4, [this, threadId](Cpu &c) {
        const Window *win = window(c.arg(0));
        if (c.arg(0) == 0xffff) { // HWND_BROADCAST: the top-level windows
            for (const auto &[handle, top] : _windows)
                if (!(top.style & kWsChild))
                    postMessage(handle, c.arg(1), c.arg(2), c.arg(3));
            return 1u;
        }
        if (!win)
            return 0u;
        if (win->thread == threadId())
            sendMessage(c.arg(0), c.arg(1), c.arg(2), c.arg(3));
        else
            postMessage(c.arg(0), c.arg(1), c.arg(2), c.arg(3));
        return 1u;
    });
    // Messages are sent within a thread, so none waits on a reply.
    stdcall(u, "ReplyMessage", 1, [](Cpu &) { return 0u; });
    // PostThreadMessageA(thread, message, wParam, lParam): queued with no
    // window, for that thread's own message loop.
    stdcall(u, "PostThreadMessageA", 4, [this](Cpu &c) {
        postThreadMessage(c.arg(0), c.arg(1), c.arg(2), c.arg(3));
        return 1u;
    });
    // Window properties, by atom or by name (ignoring case, as an atom's
    // name is matched); removed with the window's own list by RemovePropA.
    const auto props = std::make_shared<std::map<std::pair<uint32_t, std::string>, uint32_t>>();
    const auto propKey = [](Cpu &c, uint32_t window, uint32_t name) {
        return std::pair{window, name < 0x10000 ? "#" + std::to_string(name) : lower(c.string(name))};
    };
    stdcall(u, "SetPropA", 3, [this, props, propKey](Cpu &c) {
        if (!window(c.arg(0)))
            return 0u;
        (*props)[propKey(c, c.arg(0), c.arg(1))] = c.arg(2);
        return 1u;
    });
    stdcall(u, "GetPropA", 2, [props, propKey](Cpu &c) {
        const auto it = props->find(propKey(c, c.arg(0), c.arg(1)));
        return it == props->end() ? 0u : it->second;
    });
    stdcall(u, "RemovePropA", 2, [props, propKey](Cpu &c) {
        const auto it = props->find(propKey(c, c.arg(0), c.arg(1)));
        if (it == props->end())
            return 0u;
        const uint32_t data = it->second;
        props->erase(it);
        return data;
    });
    // The host queue already grows to hold the messages the program posts.
    stdcall(u, "SetMessageQueue", 1, [](Cpu &) { return 1u; });
    stdcall(u, "PostQuitMessage", 1, [this](Cpu &c) {
        postMessage(0, kWmQuit, c.arg(0), 0);
        return 0u;
    });
    stdcall(u, "SetTimer", 4, [this, timers, nextId = uint32_t(1)](Cpu &c) mutable {
        const uint32_t hwnd = c.arg(0);
        uint32_t id = c.arg(1);
        if (hwnd && !window(hwnd))
            return 0u;
        if (!hwnd && !timers->contains({0, id}))
            id = nextId++;
        const uint32_t interval = std::clamp(c.arg(2), kUserTimerMinimum, kUserTimerMaximum);
        timers->insert_or_assign({hwnd, id}, WindowTimer{interval, milliseconds() + interval, c.arg(3)});
        return id ? id : 1u;
    });
    stdcall(u, "KillTimer", 2, [timers](Cpu &c) { return uint32_t(timers->erase({c.arg(0), c.arg(1)})); });
    // PeekMessageA(msg, window, first, last, remove): the oldest message for
    // the window (0: any) in the range (0, 0: any). WM_QUIT is for any window.
    struct MessagePosition {
        uint32_t time = 0;
        uint32_t point = 0;
    };
    const auto lastMessage = std::make_shared<MessagePosition>();
    stdcall(u, "GetMessageTime", 0, [lastMessage](Cpu &) { return lastMessage->time; });
    stdcall(u, "GetMessagePos", 0, [lastMessage](Cpu &) { return lastMessage->point; });
    const auto receiveMessage = [this, lastMessage, timers](Cpu &c, bool block) {
        const uint32_t out = c.arg(0);
        const uint32_t hwnd = c.arg(1);
        const uint32_t first = c.arg(2);
        const uint32_t last = c.arg(3);
        if (!out || !c.valid(out, 28))
            return block ? 0xffffffffu : 0u;
        if (hwnd && hwnd != 0xffffffffu && hwnd != kDesktopWindow && !window(hwnd))
            return block ? 0xffffffffu : 0u;
        const uint32_t self = runningThreadId();
        auto matches = [&](const Message &m) {
            if (m.thread != self)
                return false;
            if (m.message == kWmQuit)
                return true;
            const bool sameWindow = !hwnd || m.window == (hwnd == 0xffffffffu ? 0 : hwnd);
            return sameWindow && ((first == 0 && last == 0) || (m.message >= first && m.message <= last));
        };
        const auto findMessage = [&] { return std::find_if(_messages.begin(), _messages.end(), matches); };
        const auto ready = [&] {
            if (findMessage() != _messages.end())
                return true;
            if (timers->empty())
                return false;
            // WM_TIMER is low priority and does not accumulate missed ticks.
            const uint32_t now = milliseconds();
            for (auto &[key, timer] : *timers) {
                const auto [handle, id] = key;
                const Window *owner = window(handle);
                if (int32_t(now - timer.deadline) < 0 ||
                    !matches({handle, kWmTimer, id, timer.callback, owner ? owner->thread : self}))
                    continue;
                timer.deadline = now + timer.interval;
                postMessage(handle, kWmTimer, id, timer.callback);
                return true;
            }
            return false;
        };
        runThreads();
        takeSentMessages();
        if (findMessage() == _messages.end() && idle)
            idle();
        if (block) {
            // Some hosts pump their platform events through idle, not idleTick.
            while (!ready()) {
                if (ending())
                    return 0u;
                if (!_running)
                    return 0xffffffffu;
                if (!wait([&] { return sentMessageWaiting(self) || ready(); }, kUserTimerMinimum) && idle && !ending())
                    idle();
                takeSentMessages();
            }
        } else {
            ready();
        }
        // Seen messages no longer wake MsgWaitForMultipleObjects, as on Windows.
        for (Message &m : _messages)
            if (m.thread == self)
                m.seen = true;
        const auto it = findMessage();
        if (it == _messages.end())
            return 0u;
        const bool quit = it->message == kWmQuit;
        const uint32_t fields[7] = {it->window,     it->message,       it->wParam,       it->lParam,
                                    milliseconds(), uint32_t(cursorX), uint32_t(cursorY)};
        for (int i = 0; i < 7; ++i)
            c.write32(out + 4 * uint32_t(i), fields[i]);
        if (block || (c.arg(4) & 1)) { // PM_REMOVE
            lastMessage->time = fields[4];
            lastMessage->point = point(cursorX, cursorY);
            _messages.erase(it);
        }
        return block && quit ? 0u : 1u;
    };
    stdcall(u, "PeekMessageA", 5, [receiveMessage](Cpu &c) { return receiveMessage(c, false); });
    stdcall(u, "GetMessageA", 4, [receiveMessage](Cpu &c) { return receiveMessage(c, true); });
    // WaitMessage: until a message is queued, or the timers' shortest
    // period passes (the caller looks again either way, a timer's message
    // being made as it looks).
    stdcall(u, "WaitMessage", 0, [this](Cpu &) {
        runThreads();
        takeSentMessages();
        if (!messageQueued() && idle)
            idle();
        const uint32_t self = runningThreadId();
        if (!messageQueued() && _running)
            wait([this, self] { return messageQueued(self) || sentMessageWaiting(self); }, kUserTimerMinimum);
        takeSentMessages();
        return 1u;
    });
    stdcall(u, "DispatchMessageA", 1, [this](Cpu &c) {
        const uint32_t m = c.arg(0);
        if (!c.valid(m, 16))
            return 0u;
        if (c.read32(m + 4) == kWmTimer && c.read32(m + 12) && c.valid(m, 20)) {
            uint32_t result = 0;
            if (Error error =
                    c.call(c.read32(m + 12), {c.read32(m), kWmTimer, c.read32(m + 8), c.read32(m + 16)}, result))
                c.abort(error.message);
            return 0u;
        }
        return sendMessage(c.read32(m), c.read32(m + 4), c.read32(m + 8), c.read32(m + 12));
    });
    // TranslateMessage: a key that types a character (letters, digits,
    // marks, the keypad's, space, Enter, Backspace, Escape, Tab) queues
    // WM_CHAR for it, unshifted, as on a US keyboard.
    stdcall(u, "TranslateMessage", 1, [this](Cpu &c) {
        const uint32_t m = c.arg(0);
        if (!c.valid(m, 16) || c.read32(m + 4) != kWmKeyDown)
            return 0u;
        const uint32_t key = c.read32(m + 8);
        static const std::map<uint32_t, char> kMarks = {
            {0xba, ';'},  {0xbb, '='}, {0xbc, ','},  {0xbd, '-'}, {0xbe, '.'}, {0xbf, '/'}, {0xc0, '`'}, {0xdb, '['},
            {0xdc, '\\'}, {0xdd, ']'}, {0xde, '\''}, {0x6a, '*'}, {0x6b, '+'}, {0x6d, '-'}, {0x6e, '.'}, {0x6f, '/'},
        };
        uint32_t ch = 0;
        if (key >= 'A' && key <= 'Z')
            ch = key - 'A' + 'a';
        else if ((key >= '0' && key <= '9') || key == ' ' || key == 8 || key == 9 || key == 13 || key == 27)
            ch = key;
        else if (key >= 0x60 && key <= 0x69) // the keypad's digits
            ch = '0' + (key - 0x60);
        else if (auto mark = kMarks.find(key); mark != kMarks.end())
            ch = uint8_t(mark->second);
        if (!ch)
            return 0u;
        postMessage(c.read32(m), kWmChar, ch, c.read32(m + 12));
        return 1u;
    });
    stdcall(u, "LoadAcceleratorsA", 2, [this](Cpu &c) {
        const Module *module = moduleAt(c.arg(0) ? c.arg(0) : exeBase());
        if (!module)
            return 0u;
        const auto [address, size] = resourceData(*module, findModuleResource(*module, 9, c.arg(1)));
        if (size < 8)
            return 0u;
        auto table = std::make_shared<Accelerators>();
        // In the PE resource, each entry has a padding word and the last sets bit 7.
        for (uint32_t offset = 0; offset + 8 <= size; offset += 8) {
            const uint32_t entry = address + offset;
            const uint16_t flags = c.read16(entry);
            table->entries.push_back({flags, c.read16(entry + 2), c.read16(entry + 4)});
            if (flags & 0x80)
                return addHandle(std::move(table));
        }
        return 0u;
    });
    stdcall(u, "TranslateAcceleratorA", 3, [this](Cpu &c) {
        const auto table = object<Accelerators>(c.arg(1));
        const uint32_t message = c.arg(2);
        if (!table || !message || !c.valid(message, 16) || !window(c.arg(0)))
            return 0u;
        const uint32_t type = c.read32(message + 4);
        const uint32_t key = c.read32(message + 8);
        const uint32_t modifiers =
            (_keysDown[0x10] ? 4u : 0u) | (_keysDown[0x11] ? 8u : 0u) | (_keysDown[0x12] ? 16u : 0u);
        for (const auto &entry : table->entries) {
            const bool matchingType =
                (entry.flags & 1) ? type == kWmKeyDown || type == kWmSysKeyDown : type == kWmChar || type == kWmSysChar;
            if (matchingType && entry.key == key && (entry.flags & 0x1c) == modifiers) {
                sendMessage(c.arg(0), kWmCommand, 0x10000u | entry.command, 0);
                return 1u;
            }
        }
        return 0u;
    });
    // DefWindowProcA: closing destroys the window (WM_CLOSE, and the close
    // command); WM_NCCREATE goes on; everything else needs nothing.
    stdcall(u, "DefWindowProcA", 4, [this, paints](Cpu &c) {
        const uint32_t handle = c.arg(0);
        const uint32_t message = c.arg(1);
        const uint32_t wParam = c.arg(2);
        if (auto found = _windows.find(handle); found != _windows.end()) {
            auto &title = found->second.title;
            if (message == kWmSetText) {
                title = c.arg(3) ? c.string(c.arg(3)) : std::string();
                return 1u;
            }
            if (message == kWmGetTextLength)
                return uint32_t(title.size());
            if (message == kWmGetText)
                return c.arg(3) && c.writeString(c.arg(3), title, wParam)
                           ? uint32_t(std::min<size_t>(title.size(), wParam - 1))
                           : 0u;
        }
        if (message == kWmNcCreate)
            return 1u;
        // WM_SETCURSOR: a child's parent is asked first, and a TRUE from it
        // ends it; else, over the client area, the class's cursor is set.
        if (message == kWmSetCursor) {
            const Window *win = window(handle);
            if (!win)
                return 0u;
            if ((win->style & kWsChild) && win->parent && sendMessage(win->parent, kWmSetCursor, wParam, c.arg(3)))
                return 1u;
            if ((c.arg(3) & 0xffff) == kHtClient)
                if (auto cls = _classes.find(lower(win->className)); cls != _classes.end() && cls->second.fields[6])
                    _cursor = cls->second.fields[6];
            return 0u;
        }
        if (message == kWmSysCommand && (wParam & 0xfff0) == kScClose)
            return sendMessage(handle, kWmClose, 0, 0);
        if (message == kWmPaint) {
            paints->erase(handle);
            if (paintStockWindow)
                paintStockWindow(handle);
            if (const auto *win = window(handle); win && win->className == "#32770") {
                for (const auto &[child, control] : _windows)
                    if (control.parent == handle && control.visible)
                        postMessage(child, kWmPaint, 0, 0);
            }
        }
        if (message == kWmClose && window(handle)) {
            uint32_t result = 0;
            if (Error error = c.call(standIn("USER32.dll", "DestroyWindow"), {handle}, result))
                c.abort(error.message);
        }
        return 0u;
    });
    // Owner-drawn buttons leave their appearance to the parent's WM_DRAWITEM handler.
    stdcall(u, "ButtonWndProc", 4, [this](Cpu &c) {
        constexpr uint32_t kOwnerDraw = 0x0b;
        constexpr uint32_t kGetCheck = 0x00f0;
        constexpr uint32_t kSetCheck = 0x00f1;
        const uint32_t hwnd = c.arg(0);
        const uint32_t message = c.arg(1);
        const Window *button = window(hwnd);
        const uint32_t type = button ? button->style & kButtonTypeMask : 0;
        if (button && message == kGetCheck)
            return button->checkState;
        if (button && message == kSetCheck) {
            _windows.at(hwnd).checkState = std::min(c.arg(2), 2u);
            if (paintOnShow && button->visible)
                postMessage(hwnd, kWmPaint, 0, 0);
            return 0u;
        }
        if (button && !(button->style & kWsDisabled)) {
            if (message == kWmLButtonDown) {
                _captureWindow = hwnd;
                return 0u;
            }
            if (message == kWmLButtonDown + 1 && _captureWindow == hwnd) {
                _captureWindow = 0;
                const auto area = clientArea(hwnd);
                const int x = int16_t(c.arg(3));
                const int y = int16_t(c.arg(3) >> 16);
                if (area && x >= 0 && y >= 0 && x < (*area)[2] && y < (*area)[3]) {
                    const uint32_t parent = button->parent;
                    const uint32_t id = button->controlId;
                    if (type == kAutoCheckBox) {
                        sendMessage(hwnd, kSetCheck, button->checkState ? 0u : 1u, 0);
                    } else if (type == kAutoRadioButton) {
                        // WS_GROUP starts a new group in the order the dialog created its controls.
                        auto first = _windows.find(hwnd);
                        while (first != _windows.begin() && !(first->second.style & kWsGroup)) {
                            const auto previous = std::prev(first);
                            if (previous->second.parent != parent)
                                break;
                            first = previous;
                        }
                        for (auto item = first; item != _windows.end() && item->second.parent == parent; ++item) {
                            if (item != first && (item->second.style & kWsGroup))
                                break;
                            const uint32_t otherType = item->second.style & kButtonTypeMask;
                            if ((otherType == kRadioButton || otherType == kAutoRadioButton) &&
                                lower(item->second.className) == "button") {
                                item->second.checkState = item->first == hwnd ? 1u : 0u;
                                if (paintOnShow && item->second.visible)
                                    postMessage(item->first, kWmPaint, 0, 0);
                            }
                        }
                    }
                    sendMessage(parent, kWmCommand, id & 0xffff, hwnd);
                }
                return 0u;
            }
        }
        if (!button || message != kWmPaint || type != kOwnerDraw) {
            uint32_t result = 0;
            if (Error error =
                    c.call(standIn("USER32.dll", "DefWindowProcA"), {hwnd, message, c.arg(2), c.arg(3)}, result))
                c.abort(error.message);
            return result;
        }
        const auto area = clientArea(hwnd);
        const uint32_t parent = button->parent;
        const uint32_t id = button->controlId;
        const uint32_t state = ((button->style & kWsDisabled) ? 0x04u : 0u) | (_focusWindow == hwnd ? 0x10u : 0u);
        const uint32_t paint = memory().alloc(64 + 48);
        if (!area || !paint)
            return 0u;
        uint32_t dc = 0;
        Error error = c.call(standIn("USER32.dll", "BeginPaint"), {hwnd, paint}, dc);
        if (!error && dc) {
            const uint32_t draw = paint + 64;
            const uint32_t fields[] = {4, id, 0, 1, state, hwnd, dc, 0, 0, uint32_t((*area)[2]), uint32_t((*area)[3]),
                                       0};
            for (uint32_t i = 0; i < std::size(fields); ++i)
                c.write32(draw + i * 4, fields[i]);
            sendMessage(parent, kWmDrawItem, id, draw);
            uint32_t result = 0;
            error = c.call(standIn("USER32.dll", "EndPaint"), {hwnd, paint}, result);
        }
        memory().free(paint);
        if (error)
            c.abort(error.message);
        return 0u;
    });
    _classes["button"].fields[1] = standIn(u, "ButtonWndProc");
    const auto dialogs = std::make_shared<std::map<uint32_t, uint32_t>>();
    stdcall(u, "DialogWndProc", 4, [this, dialogs](Cpu &c) {
        const uint32_t handle = c.arg(0);
        const uint32_t message = c.arg(1);
        uint32_t result = 0;
        const auto found = dialogs->find(handle);
        if (found != dialogs->end()) {
            const uint32_t procedure = found->second;
            if (message == kWmNcDestroy)
                dialogs->erase(found);
            if (Error error = c.call(procedure, {handle, message, c.arg(2), c.arg(3)}, result)) {
                c.abort(error.message);
                return 0u;
            }
            if (result)
                return result;
        }
        if (Error error =
                c.call(standIn("USER32.dll", "DefWindowProcA"), {handle, message, c.arg(2), c.arg(3)}, result))
            c.abort(error.message);
        return result;
    });
    _classes["#32770"].fields[1] = standIn(u, "DialogWndProc");
    const uint32_t defaultProc = standIn(u, "DefWindowProcA");
    for (const char *cls : {"edit", "static", "listbox", "scrollbar"})
        _classes[cls].fields[1] = defaultProc;
    struct ComboBox {
        std::vector<std::string> items;
        uint32_t selection = 0xffffffffu;
    };
    const auto combos = std::make_shared<std::map<uint32_t, ComboBox>>();
    stdcall(u, "ComboBoxWndProc", 4, [this, combos, defaultProc](Cpu &c) {
        const uint32_t handle = c.arg(0);
        const uint32_t message = c.arg(1);
        const uint32_t index = c.arg(2);
        const uint32_t data = c.arg(3);
        constexpr uint32_t kCbError = 0xffffffffu;
        auto &combo = (*combos)[handle];
        auto changed = [&] {
            if (paintStockWindow)
                paintStockWindow(handle);
        };
        auto select = [&](uint32_t selection) {
            auto it = _windows.find(handle);
            if (it == _windows.end() || selection >= combo.items.size() || selection == combo.selection)
                return;
            combo.selection = selection;
            it->second.title = combo.items[selection];
            changed();
            sendMessage(it->second.parent, kWmCommand, (1u << 16) | it->second.controlId, handle);
        };
        switch (message) {
        case kWmLButtonDown: {
            uint32_t ignored = 0;
            if (Error error = c.call(standIn("USER32.dll", "SetFocus"), {handle}, ignored))
                c.abort(error.message);
            return 0u;
        }
        case kWmLButtonUp: {
            const Window *win = window(handle);
            auto area = clientArea(handle);
            const int x = int16_t(data & 0xffff);
            if (!win || !area || !selectComboItem || combo.items.empty() || (win->style & kWsDisabled))
                return 0u;
            const uint32_t style = win->style & kCbsTypeMask;
            if (style != kCbsDropdownList && (style != kCbsDropdown || x < (*area)[2] - kComboArrowWidth))
                return 0u;
            (*area)[3] = std::min((*area)[3], kComboFieldHeight);
            if (const auto selection = selectComboItem(combo.items, *area, combo.selection))
                select(uint32_t(*selection));
            return 0u;
        }
        case kWmKeyDown: {
            if ((index == 0x26 || index == 0x28) && !combo.items.empty()) {
                const uint32_t count = uint32_t(combo.items.size());
                const uint32_t selection = combo.selection >= count ? 0 : combo.selection;
                if (combo.selection >= count)
                    select(selection);
                else if (index == 0x26 && selection > 0)
                    select(selection - 1);
                else if (index == 0x28 && selection + 1 < count)
                    select(selection + 1);
            }
            return 0u;
        }
        case kWmChar: {
            auto it = _windows.find(handle);
            if (it == _windows.end())
                return 0u;
            auto &title = it->second.title;
            if (index == 8 && !title.empty())
                title.pop_back();
            else if (index >= 32 && index <= 255 && title.size() < 127)
                title.push_back(char(index));
            else
                return 0u;
            combo.selection = kCbError;
            changed();
            sendMessage(it->second.parent, kWmCommand, (5u << 16) | it->second.controlId, handle);
            return 0u;
        }
        case kWmNcDestroy:
            combos->erase(handle);
            break;
        case 0x143: { // CB_ADDSTRING
            if (!data)
                return kCbError;
            const std::string value = c.string(data);
            combo.items.push_back(value);
            return uint32_t(combo.items.size() - 1);
        }
        case 0x146: // CB_GETCOUNT
            return uint32_t(combo.items.size());
        case 0x147: // CB_GETCURSEL
            return combo.selection;
        case 0x148:   // CB_GETLBTEXT
        case 0x149: { // CB_GETLBTEXTLEN
            if (index >= combo.items.size())
                return kCbError;
            const auto &text = combo.items[index];
            if (message == 0x148 && (!data || !c.writeString(data, text, uint32_t(text.size() + 1))))
                return kCbError;
            return uint32_t(text.size());
        }
        case 0x14b: // CB_RESETCONTENT
            combo = ComboBox{};
            if (auto it = _windows.find(handle); it != _windows.end())
                it->second.title.clear();
            return 0u;
        case 0x158: { // CB_FINDSTRINGEXACT
            const auto &items = combo.items;
            if (!data || items.empty())
                return kCbError;
            const size_t start = index < items.size() ? size_t(index) + 1 : 0;
            const std::string query = c.string(data);
            for (size_t i = 0; i < items.size(); ++i) {
                const size_t at = (start + i) % items.size();
                if (text::equalsIgnoreCase(items[at], query))
                    return uint32_t(at);
            }
            return kCbError;
        }
        case 0x14e: { // CB_SETCURSEL
            auto it = _windows.find(handle);
            if (it == _windows.end())
                return kCbError;
            if (index == kCbError) {
                combo.selection = kCbError;
                it->second.title.clear();
            } else if (index < combo.items.size()) {
                combo.selection = index;
                it->second.title = combo.items[index];
            }
            return index < combo.items.size() ? index : kCbError;
        }
        default:
            break;
        }
        uint32_t result = 0;
        if (Error error = c.call(defaultProc, {handle, message, index, data}, result))
            c.abort(error.message);
        return result;
    });
    _classes["combobox"].fields[1] = standIn(u, "ComboBoxWndProc");
    const uint32_t endDialog = provided(u, "EndDialog");
    stdcall(u, "EndDialog", 2, [this, dialogs, endDialog, callDialogStandIn](Cpu &c) {
        const uint32_t handle = c.arg(0);
        if (!dialogs->contains(handle))
            return callDialogStandIn(c, endDialog, {handle, c.arg(1)});
        // MFC runs the modal loop itself and destroys the modeless dialog as it unwinds.
        uint32_t ignored = 0;
        if (Error error = c.call(standIn("USER32.dll", "ShowWindow"), {handle, 0}, ignored))
            c.abort(error.message);
        return 1u;
    });
    const uint32_t dialogMessage = provided(u, "IsDialogMessageA");
    stdcall(u, "IsDialogMessageA", 2, [this, dialogs, focus, dialogMessage, callDialogStandIn](Cpu &c) {
        const uint32_t dialog = c.arg(0);
        const uint32_t msg = c.arg(1);
        if (!dialogs->contains(dialog))
            return callDialogStandIn(c, dialogMessage, {dialog, msg});
        if (!msg || !c.valid(msg, 16) || c.read32(msg + 4) != kWmKeyDown)
            return 0u;
        const uint32_t key = c.read32(msg + 8);
        if (key == 9) {
            constexpr uint32_t kTabStop = 0x10000;
            std::vector<uint32_t> controls;
            for (const auto &[handle, control] : _windows)
                if (control.parent == dialog && control.visible && (control.style & kTabStop) &&
                    !(control.style & kWsDisabled))
                    controls.push_back(handle);
            if (controls.empty())
                return 0u;
            uint32_t next = 0;
            if (_keysDown[0x10]) {
                const auto position = std::lower_bound(controls.begin(), controls.end(), _focusWindow);
                next = position == controls.begin() ? controls.back() : *std::prev(position);
            } else {
                const auto position = std::upper_bound(controls.begin(), controls.end(), _focusWindow);
                next = position == controls.end() ? controls.front() : *position;
            }
            const uint32_t previous = focus(next);
            if (paintStockWindow && previous != next) {
                if (const auto *old = window(previous); old && old->parent == dialog)
                    paintStockWindow(previous);
                paintStockWindow(next);
            }
            return 1u;
        }
        if (key == 13 || key == 27) {
            sendMessage(dialog, kWmCommand, key == 13 ? 1u : 2u, 0);
            return 1u;
        }
        return 0u;
    });
    const uint32_t createDialogIndirect = provided(u, "CreateDialogIndirectParamA");
    stdcall(u, "CreateDialogIndirectParamA", 5, [this, dialogs, createDialogIndirect, callDialogStandIn](Cpu &c) {
        if (!paintOnShow)
            return callDialogStandIn(c, createDialogIndirect, {c.arg(0), c.arg(1), c.arg(2), c.arg(3), c.arg(4)});
        const uint32_t instance = c.arg(0);
        const uint32_t owner = c.arg(2);
        const uint32_t procedure = c.arg(3);
        const uint32_t parameter = c.arg(4);
        const auto dialog = readDialog(c, c.arg(1));
        if (!dialog || !procedure)
            return 0u;
        const auto create = [&](std::string_view cls, std::string_view title, uint32_t style, uint32_t exStyle,
                                const std::array<int, 4> &bounds, uint32_t parent, uint32_t id, uint32_t &handle) {
            const uint32_t clsSize = uint32_t(cls.size() + 1);
            const uint32_t titleSize = uint32_t(title.size() + 1);
            const uint32_t buffer = memory().alloc(clsSize + titleSize);
            if (!buffer)
                return Error::fail("Couldn't allocate dialog strings");
            c.writeString(buffer, cls, clsSize);
            c.writeString(buffer + clsSize, title, titleSize);
            Error error = c.call(standIn("USER32.dll", "CreateWindowExA"),
                                 {exStyle, buffer, buffer + clsSize, style, uint32_t(bounds[0]), uint32_t(bounds[1]),
                                  uint32_t(bounds[2]), uint32_t(bounds[3]), parent, id, instance, 0},
                                 handle);
            memory().free(buffer);
            return error;
        };
        auto bounds = dialog->bounds;
        const Insets frame = frameOf(dialog->style, false, dialog->exStyle);
        bounds[2] += frame.left + frame.right;
        bounds[3] += frame.top + frame.bottom;
        bounds[0] = std::max(0, (screenWidth - bounds[2]) / 2);
        bounds[1] = std::max(0, (screenHeight - bounds[3]) / 2);
        uint32_t handle = 0;
        Error error =
            create("#32770", dialog->title, dialog->style & ~kWsVisible, dialog->exStyle, bounds, owner, 0, handle);
        if (error || !handle) {
            if (error)
                c.abort(error.message);
            return 0u;
        }
        dialogs->emplace(handle, procedure);
        for (const auto &item : dialog->items) {
            uint32_t child = 0;
            error = create(item.className, item.title, item.style, item.exStyle, item.bounds, handle, item.id, child);
            if (error || !child) {
                uint32_t ignored = 0;
                c.call(standIn("USER32.dll", "DestroyWindow"), {handle}, ignored);
                if (error)
                    c.abort(error.message);
                return 0u;
            }
        }
        sendMessage(handle, kWmInitDialog, 0, parameter);
        if (dialog->style & kWsVisible) {
            uint32_t ignored = 0;
            if (Error showError = c.call(standIn("USER32.dll", "ShowWindow"), {handle, 5}, ignored))
                c.abort(showError.message);
        }
        return handle;
    });
    // MessageBoxW: MessageBoxA's, its UTF-16 text taken as Latin-1 ('?'
    // beyond); answered OK.
    stdcall(u, "MessageBoxW", 4, [this](Cpu &c) {
        auto wide = [&c](uint32_t at) {
            std::string out;
            for (uint32_t i = 0; at && i < 8192 && c.valid(at + i, 2); i += 2) {
                const uint16_t ch = c.read16(at + i);
                if (!ch)
                    break;
                out.push_back(ch < 256 ? char(ch) : '?');
            }
            return out;
        };
        const std::string text = wide(c.arg(1));
        const std::string caption = c.arg(2) ? wide(c.arg(2)) : std::string("Error");
        if (messageBox)
            messageBox(caption, text);
        else if (output)
            output("[" + caption + "] " + text + "\n");
        return 1u; // IDOK
    });
    stdcall(u, "MessageBeep", 1, [](Cpu &) { return 1u; });

    // MessageBoxA(window, text, caption, type): reported, and answered with
    // the button that lets the program go on: OK, Yes, or Cancel/Abort
    // where there's no OK.
    stdcall(u, "MessageBoxA", 4, [this](Cpu &c) {
        const std::string text = c.arg(1) ? c.string(c.arg(1)) : std::string();
        const std::string caption = c.arg(2) ? c.string(c.arg(2)) : std::string("Error");
        if (messageBox)
            messageBox(caption, text);
        else if (output)
            output("[" + caption + "] " + text + "\n");
        switch (c.arg(3) & 0xf) {
        case 2:
            return 3u; // MB_ABORTRETRYIGNORE: IDABORT
        case 3:        // MB_YESNOCANCEL
        case 4:
            return 6u; // MB_YESNO: IDYES
        case 5:
            return 2u; // MB_RETRYCANCEL: IDCANCEL
        default:
            return 1u; // IDOK
        }
    });

    // Icons, cursors and the mouse pointer.
    stdcall(u, "LoadIconA", 2, [](Cpu &c) { return kResourceHandles + (c.arg(1) & 0xffff); });
    // LoadCursorA(instance, name): a module's own cursor is read for its
    // picture, its group's 32 by 32 entry (else the first); Windows' own
    // (no instance) are numbers alone.
    static_assert(kArrowCursor == kResourceHandles + 32512);
    stdcall(u, "LoadCursorA", 2, [this](Cpu &c) {
        const uint32_t handle = kResourceHandles + (c.arg(1) & 0xffff);
        const Module *module = c.arg(0) ? moduleAt(c.arg(0)) : nullptr;
        if (!module || _cursorPictures.count(handle))
            return handle;
        constexpr uint32_t kRtCursor = 1;
        constexpr uint32_t kRtGroupCursor = 12;
        const auto [group, groupSize] = resourceData(*module, findModuleResource(*module, kRtGroupCursor, c.arg(1)));
        if (groupSize < 6)
            return handle;
        // The group: 6 bytes, then 14 an entry, its width first and its
        // cursor's number last.
        const uint32_t count = std::min<uint32_t>(c.read16(group + 4), (groupSize - 6) / 14);
        uint32_t id = 0;
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t entry = group + 6 + 14 * i;
            if (i == 0 || c.read16(entry) == 32)
                id = c.read16(entry + 12);
            if (c.read16(entry) == 32)
                break;
        }
        const auto [data, size] = resourceData(*module, findModuleResource(*module, kRtCursor, id));
        if (count && size && c.valid(data, size)) {
            Cursor picture = cursor::fromWindowsCursor(c.memory().data() + data, size);
            if (!picture.empty())
                _cursorPictures[handle] = std::move(picture);
        }
        return handle;
    });
    // SetCursor(cursor): the one shown from then on, none hiding the
    // pointer; the one before is returned.
    stdcall(u, "SetCursor", 1, [this](Cpu &c) { return std::exchange(_cursor, c.arg(0)); });
    stdcall(u, "GetCursorPos", 1, [this](Cpu &c) {
        if (!c.valid(c.arg(0), 8))
            return 0u;
        c.write32(c.arg(0), uint32_t(cursorX));
        c.write32(c.arg(0) + 4, uint32_t(cursorY));
        return 1u;
    });
    stdcall(u, "SetCursorPos", 2, [this](Cpu &c) {
        movePointerTo(std::clamp(int(int32_t(c.arg(0))), 0, screenWidth - 1),
                      std::clamp(int(int32_t(c.arg(1))), 0, screenHeight - 1), false);
        return 1u;
    });
    // ShowCursor(show): the display count after counting up or down.
    stdcall(u, "ShowCursor", 1, [this](Cpu &c) { return uint32_t(_cursorShown += c.arg(0) ? 1 : -1); });
    // ClipCursor(rect or 0): keeps the pointer within the rectangle.
    stdcall(u, "ClipCursor", 1, [this](Cpu &c) {
        if (c.arg(0) && c.valid(c.arg(0), 16)) {
            const uint32_t p = c.arg(0);
            _clip = std::array<int, 4>{int32_t(c.read32(p)), int32_t(c.read32(p + 4)), int32_t(c.read32(p + 8)),
                                       int32_t(c.read32(p + 12))};
            cursorX = std::clamp(cursorX, (*_clip)[0], std::max((*_clip)[0], (*_clip)[2] - 1));
            cursorY = std::clamp(cursorY, (*_clip)[1], std::max((*_clip)[1], (*_clip)[3] - 1));
        } else {
            _clip.reset();
        }
        return 1u;
    });
    // GetKeyState and GetAsyncKeyState(key): the top bit while it's down.
    auto keyState = [this](Cpu &c) {
        return _keysDown[c.arg(0) & 0xff] ? 0xffff8000u : 0u; // the mouse buttons are VK_LBUTTON and the like
    };
    stdcall(u, "GetKeyState", 1, keyState);
    stdcall(u, "GetAsyncKeyState", 1, keyState);
    // GetKeyboardState(keys): 256 bytes, the top bit of each key that's down.
    stdcall(u, "GetKeyboardState", 1, [this](Cpu &c) {
        if (!c.valid(c.arg(0), 256))
            return 0u;
        for (uint32_t i = 0; i < 256; ++i)
            c.write8(c.arg(0) + i, _keysDown[i] ? 0x80 : 0);
        return 1u;
    });

    // Device contexts.
    stdcall(u, "GetDC", 1, [](Cpu &c) { return kWindowDeviceContexts + (c.arg(0) & 0xffff); });
    stdcall(u, "ReleaseDC", 2, [](Cpu &) { return 1u; });
    // GetDeviceCaps(dc, index): the desktop's.
    stdcall(g, "GetDeviceCaps", 2, [this](Cpu &c) {
        switch (c.arg(1)) {
        case 8:
            return uint32_t(screenWidth); // HORZRES
        case 10:
            return uint32_t(screenHeight); // VERTRES
        case 12:
            return uint32_t(screenBits); // BITSPIXEL
        case 14:
            return 1u; // PLANES
        case 24:
            // NUMCOLORS: on a palette device, the twenty reserved colours; -1 above 8 bits.
            return screenBits <= 8 ? 20u : ~0u;
        case 38:
            return screenBits <= 8 ? 0x100u : 0u; // RASTERCAPS: RC_PALETTE
        case 88:
        case 90:
            return 96u; // LOGPIXELSX, LOGPIXELSY
        case 104:
            return screenBits <= 8 ? 256u : 0u; // SIZEPALETTE
        case 106:
            return screenBits <= 8 ? 20u : 0u; // NUMRESERVED
        case 116:
            return 60u; // VREFRESH
        default:
            return 0u;
        }
    });
    // GetSystemPaletteEntries: none unless the desktop has a palette, when
    // they're the palette last realized (screenPalette), greys before one is.
    stdcall(g, "GetSystemPaletteEntries", 4, [this](Cpu &c) {
        const uint32_t start = c.arg(1);
        const uint32_t count = c.arg(2);
        const uint32_t out = c.arg(3);
        if (screenBits > 8)
            return 0u;
        if (!out)
            return 256u;
        const std::vector<uint32_t> screen = screenPalette();
        uint32_t n = 0;
        for (; n < count && start + n < 256 && c.valid(out + 4 * n, 4); ++n) {
            const uint32_t v = start + n;
            const uint32_t argb = v < screen.size() ? screen[v] : v * 0x010101u;
            c.write32(out + 4 * n, (argb >> 16 & 0xff) | (argb & 0xff00) | (argb & 0xff) << 16);
        }
        return n;
    });
    stdcall(g, "CreateSolidBrush", 1,
            [this](Cpu &c) { return addHandle(std::make_shared<SolidBrush>(c.arg(0) & 0x00ffffffu)); });
    stdcall(g, "CreatePen", 3,
            [this](Cpu &c) { return addHandle(std::make_shared<Pen>(c.arg(0), c.arg(1), c.arg(2) & 0x00ffffffu)); });
    stdcall(g, "DeleteObject", 1, [this](Cpu &c) {
        const uint32_t handle = c.arg(0);
        return (object<SolidBrush>(handle) || object<Pen>(handle)) && closeHandle(handle);
    });
    stdcall(u, "GetSysColor", 1, [](Cpu &c) { return systemColor(c.arg(0)); });

    // Scroll bars: a window's own (SB_HORZ 0, SB_VERT 1, SB_BOTH 3 for
    // ShowScrollBar) or a scroll bar control (SB_CTL 2). Only kept; nothing
    // draws them, as the programs that use them draw their own.
    auto scrollBar = [this](uint32_t handle, uint32_t bar) -> Window::ScrollBar * {
        auto it = _windows.find(handle);
        return it == _windows.end() || bar > 2 ? nullptr : &it->second.scrollBars[bar];
    };
    // SetScrollRange(window, bar, min, max, redraw)
    stdcall(u, "SetScrollRange", 5, [scrollBar](Cpu &c) {
        Window::ScrollBar *b = scrollBar(c.arg(0), c.arg(1));
        if (!b)
            return 0u;
        b->min = int32_t(c.arg(2));
        b->max = int32_t(c.arg(3));
        b->pos = std::clamp(b->pos, b->min, std::max(b->min, b->max));
        return 1u;
    });
    // GetScrollRange(window, bar, int* min, int* max)
    stdcall(u, "GetScrollRange", 4, [scrollBar](Cpu &c) {
        const Window::ScrollBar *b = scrollBar(c.arg(0), c.arg(1));
        if (!b || !c.valid(c.arg(2), 4) || !c.valid(c.arg(3), 4))
            return 0u;
        c.write32(c.arg(2), uint32_t(b->min));
        c.write32(c.arg(3), uint32_t(b->max));
        return 1u;
    });
    // SetScrollPos(window, bar, pos, redraw): the place before, the new one
    // kept within the range.
    stdcall(u, "SetScrollPos", 4, [scrollBar](Cpu &c) {
        Window::ScrollBar *b = scrollBar(c.arg(0), c.arg(1));
        if (!b)
            return 0u;
        return uint32_t(std::exchange(b->pos, std::clamp(int32_t(c.arg(2)), b->min, std::max(b->min, b->max))));
    });
    stdcall(u, "GetScrollPos", 2, [scrollBar](Cpu &c) {
        const Window::ScrollBar *b = scrollBar(c.arg(0), c.arg(1));
        return b ? uint32_t(b->pos) : 0u;
    });
    // ShowScrollBar(window, bar, show)
    stdcall(u, "ShowScrollBar", 3, [scrollBar](Cpu &c) {
        const uint32_t bar = c.arg(1);
        bool any = false;
        for (uint32_t one : bar == 3 ? std::vector<uint32_t>{0, 1} : std::vector<uint32_t>{bar})
            if (Window::ScrollBar *b = scrollBar(c.arg(0), one)) {
                b->shown = c.arg(2) != 0;
                any = true;
            }
        return any ? 1u : 0u;
    });
    // WinHelpA(window, file, command, data): shown by the host if it can;
    // either way it answers as if Windows' viewer had opened, so the
    // program goes on.
    stdcall(u, "WinHelpA", 4, [this](Cpu &c) {
        constexpr uint32_t kHelpQuit = 2;
        if (help && c.arg(1) && c.arg(2) != kHelpQuit)
            help({c.string(c.arg(1)), c.arg(2), c.arg(3)});
        return 1u;
    });
    stdcall(g, "GetStockObject", 1, [](Cpu &c) { return kStockObjects + c.arg(0); });
}

} // namespace reluva::x86
