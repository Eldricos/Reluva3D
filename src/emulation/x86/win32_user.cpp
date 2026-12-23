// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// USER32's windows and messages, and the little of GDI32 that's asked for,
// as Microsoft documents them. A window is a record of its class's
// procedure, place and size, which the engine shows however it likes; with
// drawWindows, Windows' own drawing of them is done too (gdi.h), and their
// scroll bars and caption buttons work. Messages the engine posts (its
// input) wait in one queue, which PeekMessageA reads and DispatchMessageA
// hands to the window's procedure. The sizes of frames and captions are
// Windows 98's at 96 dpi.

#include "emulation/x86/win32.h"

#include "common/events.h"
#include "common/text.h"
#include "emulation/x86/format.h"
#include "emulation/x86/gdi.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <fstream>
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
    kWmSetCursor = 0x20,
    kWmNcCreate = 0x81,
    kWmNcDestroy = 0x82,
    kWmNcHitTest = 0x84,
    kWmNcMouseMove = 0xa0,
    kWmNcLButtonDown = 0xa1,
    kWmKeyDown = 0x100,
    kWmChar = 0x102,
    kWmSysKeyDown = 0x104,
    kWmSysChar = 0x106,
    kWmInitDialog = 0x110,
    kWmCommand = 0x111,
    kWmSysCommand = 0x112,
    kWmTimer = 0x113,
    kWmHScroll = 0x114,
    kWmVScroll = 0x115,
};
constexpr uint32_t kUserTimerMinimum = 10;
constexpr uint32_t kUserTimerMaximum = 0x7fffffff;
constexpr uint32_t kScClose = 0xf060;
constexpr uint32_t kScMinimize = 0xf020;
constexpr uint32_t kScMaximize = 0xf030;
constexpr uint32_t kScRestore = 0xf120;
constexpr uint32_t kHtClient = 1;
constexpr uint32_t kHtHScroll = 6;
constexpr uint32_t kHtVScroll = 7;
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
constexpr uint32_t kWsSysMenu = 0x00080000;
constexpr uint32_t kWsMinimizeBox = 0x00020000;
constexpr uint32_t kWsMaximizeBox = 0x00010000;
constexpr uint32_t kWsVScroll = 0x00200000;
constexpr uint32_t kWsHScroll = 0x00100000;
constexpr uint32_t kCwUseDefault = 0x80000000u;
constexpr int kCaption = 19;
constexpr int kMenu = 19;
constexpr int kFixedFrame = 3;
constexpr int kSizeFrame = 4;
constexpr int kBorder = 1;
constexpr int kScrollBar = 16; // SM_CXVSCROLL, SM_CYHSCROLL
// The scroll messages' requests.
constexpr uint32_t kSbLineUp = 0;
constexpr uint32_t kSbLineDown = 1;
constexpr uint32_t kSbPageUp = 2;
constexpr uint32_t kSbPageDown = 3;
constexpr uint32_t kSbThumbPosition = 4;
constexpr uint32_t kSbThumbTrack = 5;
constexpr uint32_t kSbEndScroll = 8;
constexpr int kScrollThumb = 4; // scrollPart's answer for the thumb
// A held arrow or track scrolls again after a pause, then steadily.
constexpr uint64_t kScrollFirstRepeatMs = 400;
constexpr uint64_t kScrollRepeatMs = 50;
// Handles that are only ever passed back: icons and cursors, GDI's stock
// objects, device contexts.
constexpr uint32_t kResourceHandles = 0x20000;
constexpr uint32_t kStockObjects = 0x28000;
constexpr uint32_t kFileCursors = 0x2c000; // LoadCursorFromFileA's handles, in the order made
// IDC_ARROW to IDC_HELP: Windows' own cursors, as LoadCursorA numbers them.
constexpr uint32_t kFirstStandardCursor = 32512;
constexpr uint32_t kLastStandardCursor = 32651;
constexpr uint32_t kNullBrush = 5;
// GetSysColor's: the classic Windows colour scheme, in COLORREF byte order.
constexpr uint32_t kSysColors[] = {
    0xc0c0c0, 0x808000, 0x800000, 0x808080, 0xc0c0c0, 0xffffff, 0x000000, 0x000000, 0x000000,
    0xffffff, 0xc0c0c0, 0xc0c0c0, 0x808080, 0x800000, 0xffffff, 0xc0c0c0, 0x808080, 0x808080,
    0x000000, 0xc0c0c0, 0xffffff, 0x000000, 0xdfdfdf, 0x000000, 0xe1ffff,
};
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
// With `scrollBars`, a window's scroll bars (WS_VSCROLL, WS_HSCROLL) lie
// outside its client area, on its right and bottom, as Windows has them.
Insets frameOf(uint32_t style, bool menu, uint32_t exStyle = 0, bool scrollBars = false) {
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
    if (!scrollBars)
        return {edge, top, edge, edge};
    return {edge, top, edge + ((style & kWsVScroll) ? kScrollBar : 0), edge + ((style & kWsHScroll) ? kScrollBar : 0)};
}

} // namespace

const Win32Process::Window *Win32Process::window(uint32_t handle) const {
    auto it = _windows.find(handle);
    return it == _windows.end() ? nullptr : &it->second;
}

std::optional<std::array<int, 4>> Win32Process::windowArea(uint32_t handle) const {
    if (handle == kDesktopWindow)
        return std::array<int, 4>{0, 0, screenWidth, screenHeight};
    const Window *w = window(handle);
    if (!w)
        return std::nullopt;
    int x = w->x;
    int y = w->y;
    const Window *child = w;
    for (size_t depth = 0; (child->style & kWsChild) && depth < _windows.size(); ++depth) {
        const Window *parent = window(child->parent);
        if (!parent)
            break;
        const Insets parentFrame = frameOf(parent->style, false, parent->exStyle, drawWindows);
        x += parent->x + parentFrame.left;
        y += parent->y + parentFrame.top;
        child = parent;
    }
    return std::array<int, 4>{x, y, w->width, w->height};
}

std::optional<std::array<int, 4>> Win32Process::clientArea(uint32_t handle) const {
    if (handle == kDesktopWindow)
        return std::array<int, 4>{0, 0, screenWidth, screenHeight};
    const Window *w = window(handle);
    const auto a = windowArea(handle);
    if (!w || !a)
        return std::nullopt;
    const Insets f = frameOf(w->style, false, w->exStyle, drawWindows);
    return std::array<int, 4>{(*a)[0] + f.left, (*a)[1] + f.top, std::max(0, w->width - f.left - f.right),
                              std::max(0, w->height - f.top - f.bottom)};
}

bool Win32Process::shown(uint32_t handle) const {
    for (size_t depth = 0; handle && depth <= _windows.size(); ++depth) {
        const Window *w = window(handle);
        if (!w || !w->visible)
            return false;
        if (!(w->style & kWsChild))
            return true;
        handle = w->parent;
    }
    return true;
}

uint32_t Win32Process::windowAt(int x, int y) const {
    auto inside = [&](uint32_t h) {
        const auto a = windowArea(h);
        return a && x >= (*a)[0] && x < (*a)[0] + (*a)[2] && y >= (*a)[1] && y < (*a)[1] + (*a)[3];
    };
    uint32_t found = 0;
    for (const auto &[h, w] : _windows)
        if (!(w.style & kWsChild) && w.visible && inside(h))
            found = h; // the handles go up as they're made: the last is on top
    for (bool deeper = found != 0; deeper;) {
        deeper = false;
        for (const auto &[h, w] : _windows)
            if ((w.style & kWsChild) && w.parent == found && w.visible && !(w.style & kWsDisabled) && inside(h)) {
                found = h;
                deeper = true;
            }
    }
    return found;
}

uint32_t Win32Process::mouseTarget(int &x, int &y) const {
    uint32_t target = _captureWindow && window(_captureWindow) ? _captureWindow : windowAt(cursorX, cursorY);
    if (!target)
        target = mainWindow();
    const Window *w = window(target);
    const auto area = clientArea(target);
    if (!w || !area || (w->style & kWsDisabled))
        return 0;
    x = cursorX - (*area)[0];
    y = cursorY - (*area)[1];
    return target;
}

void Win32Process::uncover(const std::array<int, 4> &area) {
    if (!drawWindows)
        return;
    _gdi->paintDesktop(area);
    for (const auto &[h, w] : _windows) {
        const auto a = windowArea(h);
        if (!a || !shown(h) || (*a)[0] >= area[0] + area[2] || area[0] >= (*a)[0] + (*a)[2] ||
            (*a)[1] >= area[1] + area[3] || area[1] >= (*a)[1] + (*a)[3])
            continue;
        // Its frame now, as Windows paints it; its client area when the
        // program has painted it. The oldest first, so those above come last.
        _gdi->paintFrame(h, area);
        const bool queued = std::any_of(_messages.begin(), _messages.end(),
                                        [&](const Message &m) { return m.window == h && m.message == kWmPaint; });
        if (!queued)
            postMessage(h, kWmPaint, 0, 0);
    }
}

std::optional<std::array<int, 4>> Win32Process::scrollBarArea(uint32_t handle, int bar) const {
    const Window *w = window(handle);
    const auto inside = clientArea(handle);
    if (!drawWindows || !w || !inside || !(w->style & (bar ? kWsVScroll : kWsHScroll)))
        return std::nullopt;
    const auto [x, y, width, height] = *inside;
    if (bar)
        return std::array<int, 4>{x + width, y, kScrollBar, height};
    return std::array<int, 4>{x, y + height, width, kScrollBar};
}

std::optional<std::array<int, 4>> Win32Process::captionArea(uint32_t handle) const {
    const Window *w = window(handle);
    const auto whole = windowArea(handle);
    if (!w || !whole || (w->style & kWsCaption) != kWsCaption)
        return std::nullopt;
    const int sunken = (w->exStyle & kWsExClientEdge) ? 2 : (w->exStyle & kWsExStaticEdge) ? 1 : 0;
    const int border = frameOf(w->style, false, w->exStyle).left - sunken;
    return std::array<int, 4>{(*whole)[0] + border, (*whole)[1] + border, (*whole)[2] - 2 * border, kCaption - 1};
}

// Windows 98's: 16 by 14, 2 pixels in from the bar's right and centred on
// it; maximize 2 pixels left of close, minimize against maximize.
std::optional<std::array<int, 4>> Win32Process::captionButtonArea(uint32_t handle, int button) const {
    constexpr int kWidth = 16;
    constexpr int kHeight = 14;
    const Window *w = window(handle);
    const auto bar = captionArea(handle);
    if (!bar || !(w->style & kWsSysMenu) || (button > 0 && !(w->style & (kWsMinimizeBox | kWsMaximizeBox))))
        return std::nullopt;
    const int right = (*bar)[0] + (*bar)[2] - 2;
    const int left = right - kWidth * (button + 1) - (button > 0 ? 2 : 0);
    return std::array<int, 4>{left, (*bar)[1] + ((*bar)[3] - kHeight) / 2, kWidth, kHeight};
}

int Win32Process::scrollThumb(uint32_t handle, int bar) const {
    const Window *w = window(handle);
    const auto area = scrollBarArea(handle, bar);
    if (!w || !area)
        return -1;
    const Window::ScrollBar &b = w->scroll[size_t(bar)];
    // Between the two arrows, less the thumb itself.
    const int track = (bar ? (*area)[3] : (*area)[2]) - 3 * kScrollBar;
    if (track < 0 || b.max <= b.min)
        return -1;
    const int pos = std::clamp(b.pos, b.min, b.max);
    return kScrollBar + int(int64_t(pos - b.min) * track / (b.max - b.min));
}

int Win32Process::scrollPart(uint32_t handle, int bar, int x, int y) const {
    const auto area = scrollBarArea(handle, bar);
    if (!area || x < (*area)[0] || x >= (*area)[0] + (*area)[2] || y < (*area)[1] || y >= (*area)[1] + (*area)[3])
        return -1;
    const int along = bar ? y - (*area)[1] : x - (*area)[0];
    const int length = bar ? (*area)[3] : (*area)[2];
    const int thumb = scrollThumb(handle, bar);
    if (along < kScrollBar)
        return int(kSbLineUp);
    if (along >= length - kScrollBar)
        return int(kSbLineDown);
    if (thumb >= 0 && along >= thumb && along < thumb + kScrollBar)
        return kScrollThumb;
    return int(thumb >= 0 && along < thumb ? kSbPageUp : kSbPageDown);
}

// Due while the pointer stays on the part pressed: a page goes on until
// the thumb reaches the pointer.
bool Win32Process::scrollRepeatDue() const {
    if (!_scrollHold || _scrollHold->thumb || milliseconds() < _scrollHold->nextMs)
        return false;
    return scrollPart(_scrollHold->window, _scrollHold->bar, cursorX, cursorY) == int(_scrollHold->request);
}

// Posted, where Windows' own loop would send it: the program takes it in
// its own loop, as its window procedure would have.
void Win32Process::repeatScroll() {
    if (!scrollRepeatDue())
        return;
    postMessage(_scrollHold->window, _scrollHold->bar ? kWmVScroll : kWmHScroll, _scrollHold->request, 0);
    _scrollHold->nextMs = milliseconds() + kScrollRepeatMs;
}

// A thumb dragged to the pointer: the position it stands for, told as it
// changes.
void Win32Process::scrollDrag() {
    ScrollHold &h = *_scrollHold;
    const Window *w = window(h.window);
    const auto area = scrollBarArea(h.window, h.bar);
    if (!w || !area) {
        _scrollHold.reset();
        return;
    }
    const Window::ScrollBar &b = w->scroll[size_t(h.bar)];
    const int track = (h.bar ? (*area)[3] : (*area)[2]) - 3 * kScrollBar;
    const int along = (h.bar ? cursorY - (*area)[1] : cursorX - (*area)[0]) - kScrollBar - h.grab;
    const int pos = track > 0 ? std::clamp(b.min + int(int64_t(along) * (b.max - b.min) / track), b.min, b.max) : b.min;
    if (pos == h.pos)
        return;
    h.pos = pos;
    sendMessage(h.window, h.bar ? kWmVScroll : kWmHScroll, kSbThumbTrack | uint32_t(uint16_t(pos)) << 16, 0);
}

void Win32Process::scrollRelease() {
    const ScrollHold h = *_scrollHold;
    _scrollHold.reset();
    if (!window(h.window))
        return;
    const uint32_t message = h.bar ? kWmVScroll : kWmHScroll;
    if (h.thumb)
        sendMessage(h.window, message, kSbThumbPosition | uint32_t(uint16_t(h.pos)) << 16, 0);
    sendMessage(h.window, message, kSbEndScroll, 0);
}

void Win32Process::paintShown(uint32_t handle) {
    if (!drawWindows || !shown(handle))
        return;
    _gdi->paintFrame(handle);
    const bool queued = std::any_of(_messages.begin(), _messages.end(),
                                    [&](const Message &m) { return m.window == handle && m.message == kWmPaint; });
    if (!queued)
        postMessage(handle, kWmPaint, 0, 0);
    for (const auto &[h, w] : _windows)
        if ((w.style & kWsChild) && w.parent == handle && w.visible)
            paintShown(h);
}

uint32_t Win32Process::setFocus(uint32_t h) {
    const uint32_t before = _focusWindow;
    if (h == before)
        return before;
    _focusWindow = h;
    if (before && _windows.count(before))
        sendMessage(before, kWmKillFocus, h, 0);
    if (h && _windows.count(h))
        sendMessage(h, kWmSetFocus, before, 0);
    return before;
}

uint32_t Win32Process::setCapture(uint32_t h) {
    const uint32_t before = _captureWindow;
    if (h == before)
        return before;
    _captureWindow = h;
    // The loser is told, with the gainer or 0, after the change, so
    // GetCapture there already answers the gainer.
    if (before && _windows.count(before))
        sendMessage(before, 0x0215, 0, h); // WM_CAPTURECHANGED
    return before;
}

void Win32Process::moveFocusFrom(uint32_t hidden) {
    bool inside = false;
    for (uint32_t h = _focusWindow; h && !inside; h = window(h) ? window(h)->parent : 0)
        inside = h == hidden;
    if (!inside)
        return;
    // Keys go to the focus window only, so one left on a hidden window
    // would take them unseen.
    const Window *w = window(hidden);
    uint32_t next = w ? w->parent : 0;
    if (!next || !shown(next))
        next = mainWindow();
    setFocus(next && next != hidden && shown(next) ? next : 0);
}

uint32_t Win32Process::timerFires(uint32_t deadline) const {
    if (!drawWindows)
        return deadline;
    // Windows NT and XP look at their timers on each tick of the system
    // clock, 64 a second (15.625 ms, in eighths of a millisecond), so a
    // timer goes off at the first tick after it's due.
    const uint64_t ticks = (uint64_t(deadline) * 8 + 124) / 125;
    return uint32_t((ticks * 125 + 7) / 8);
}

bool Win32Process::timerDue(uint32_t thread) const {
    const uint32_t now = milliseconds();
    for (const auto &[key, timer] : _windowTimers) {
        const Window *owner = window(key.first);
        if ((owner ? owner->thread : runningThreadId()) == thread && int32_t(now - timerFires(timer.deadline)) >= 0)
            return true;
    }
    return false;
}

std::vector<uint32_t> Win32Process::windows() const {
    std::vector<uint32_t> out;
    for (const auto &[h, w] : _windows)
        out.push_back(h);
    return out;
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

// As Windows does before each of the mouse's messages, without a capture:
// WM_NCHITTEST asks the window what's at the pointer, and WM_SETCURSOR
// lets it set its pointer for that and the message to come. Captured, the
// window gets its messages as on its client area.
uint32_t Win32Process::hitTest(uint32_t window, uint32_t message) {
    if (_captureWindow && window == _captureWindow)
        return kHtClient;
    const uint32_t hit = sendMessage(window, kWmNcHitTest, 0, point(cursorX, cursorY));
    // The window may be gone by now.
    if (_windows.count(window))
        sendMessage(window, kWmSetCursor, window, (hit & 0xffff) | message << 16);
    return hit;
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
    if (drawWindows) {
        // A scroll bar held takes the mouse, as Windows' own loop does.
        if (_scrollHold) {
            if (_scrollHold->thumb)
                scrollDrag();
            return;
        }
        int cx = 0;
        int cy = 0;
        const uint32_t w = mouseTarget(cx, cy);
        if (!w)
            return;
        const uint32_t hit = hitTest(w, kWmMouseMove);
        if (hit == kHtClient)
            postMessage(w, kWmMouseMove, _buttons, point(cx, cy));
        else
            postMessage(w, kWmNcMouseMove, hit, point(cursorX, cursorY));
        return;
    }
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
    if (drawWindows && _scrollHold) {
        if (button == 0 && !down)
            scrollRelease();
        return;
    }
    int cx = 0;
    int cy = 0;
    const uint32_t w = drawWindows ? mouseTarget(cx, cy) : pointerWindow();
    auto area = w ? clientArea(w) : std::nullopt;
    if (!area)
        return;
    if (!drawWindows)
        cx = cursorX - (*area)[0], cy = cursorY - (*area)[1];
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
    const uint32_t hit = drawWindows ? hitTest(w, message) : kHtClient;
    if (hit == kHtClient)
        postMessage(w, message, _buttons, point(cx, cy));
    else // WM_NCLBUTTONDOWN and the others, with the hit-test code
        postMessage(w, message - kWmMouseMove + kWmNcMouseMove, hit, point(cursorX, cursorY));
}

void Win32Process::mouseWheel(int delta) {
    notify({RawInput::Kind::kWheel, delta, 0});
    // With drawWindows, to the focus window, as Windows sends it; its point is on the screen.
    if (const uint32_t w = drawWindows && window(_focusWindow) ? _focusWindow : mainWindow())
        postMessage(w, kWmMouseWheel, _buttons | uint32_t(uint16_t(int16_t(delta))) << 16, point(cursorX, cursorY));
}

// WM_KEYDOWN and WM_KEYUP: lParam has the repeat count (1), the scan
// code, and for a release the previous-state and transition bits.
void Win32Process::key(uint32_t virtualKey, uint32_t scanCode, bool down) {
    const bool was = _keysDown[virtualKey & 0xff] != 0;
    _keysDown[virtualKey & 0xff] = down;
    notify({RawInput::Kind::kKey, int(scanCode), down});
    const uint32_t w = (paintOnShow || drawWindows) && window(_focusWindow) ? _focusWindow : mainWindow();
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
    if (!drawWindows) {
        it->second.x = x, it->second.y = y, it->second.width = width, it->second.height = height;
        return;
    }
    // As Windows does: WM_MOVE with the client area's new corner (on the
    // screen, or a child's in its parent's client area), WM_SIZE with its
    // new size, and, shown, what it left uncovered and the window itself
    // painted.
    Window &w = it->second;
    const bool moved = x != w.x || y != w.y;
    const bool sized = width != w.width || height != w.height;
    if (!moved && !sized)
        return;
    const auto before = windowArea(handle);
    w.x = x, w.y = y, w.width = width, w.height = height;
    const Insets f = frameOf(w.style, false, w.exStyle, true);
    if (moved)
        sendMessage(handle, kWmMove, 0, point(x + f.left, y + f.top));
    if (sized)
        sendMessage(handle, kWmSize, (w.style & kWsMaximize) ? 2u : 0u, // SIZE_MAXIMIZED, SIZE_RESTORED
                    point(std::max(0, width - f.left - f.right), std::max(0, height - f.top - f.bottom)));
    if (shown(handle)) {
        if (before)
            uncover(*before);
        paintShown(handle);
    }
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
    if (systemColors && brush >= 1 && brush <= std::size(kSysColors))
        return kSysColors[brush - 1];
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
        uint32_t proc = cls->second.fields[1];
        if (drawWindows) {
            // Windows' own controls, drawn and working.
            static const char *const kControls[] = {"button", "edit", "static", "listbox", "scrollbar", "combobox"};
            if (std::find(std::begin(kControls), std::end(kControls), cls->first) != std::end(kControls))
                proc = provided("RELUVA", "ControlProc");
            // Made maximized, the place given is ignored: a window fills the
            // screen (its frame past the edges), a child its parent's client area.
            if (style & kWsMaximize) {
                const auto inside = (style & kWsChild) ? clientArea(parent) : std::nullopt;
                const Insets f = frameOf(style, false, exStyle, true);
                x = -f.left;
                y = -f.top;
                w = (inside ? (*inside)[2] : screenWidth) + f.left + f.right;
                h = (inside ? (*inside)[3] : screenHeight) + f.top + f.bottom;
            }
        }
        const uint32_t handle = _nextWindow;
        _nextWindow += 4;
        Window &win = _windows[handle];
        win.className = c.string(className);
        win.title = title ? c.string(title) : std::string();
        win.proc = proc;
        win.classStyle = cls->second.fields[0];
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
    stdcall(u, "DestroyWindow", 1, [this, systemMenus, paints, activeWindow](Cpu &c) {
        const uint32_t handle = c.arg(0);
        if (!_windows.count(handle))
            return 0u;
        if (revealBehindWindow && _windows.at(handle).visible)
            revealBehindWindow(handle);
        // What it covered is painted again once it's gone, with its children
        // and the windows it owns.
        const bool wasShown = shown(handle);
        const auto area = windowArea(handle);
        std::vector<uint32_t> children;
        for (const auto &[child, win] : _windows)
            if (win.parent == handle && ((win.style & kWsChild) || drawWindows))
                children.push_back(child);
        sendMessage(handle, kWmDestroy, 0, 0);
        for (const uint32_t child : children) {
            uint32_t ignored = 0;
            if (Error error = c.call(standIn("USER32.dll", "DestroyWindow"), {child}, ignored))
                c.abort(error.message);
        }
        sendMessage(handle, kWmNcDestroy, 0, 0);
        _windows.erase(handle);
        // A WM_PAINT is made from a window's update region, so it goes with the window.
        std::erase_if(_messages, [handle](const Message &m) { return m.window == handle && m.message == kWmPaint; });
        _dialogs.erase(handle);
        std::erase_if(_windowTimers, [handle](const auto &entry) { return entry.first.first == handle; });
        _controls.erase(handle);
        _dialogResults.erase(handle);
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
        if (wasShown && area && !window(handle))
            uncover(*area);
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
    stdcall(u, "SetCapture", 1, [this](Cpu &c) { return window(c.arg(0)) ? setCapture(c.arg(0)) : 0u; });
    stdcall(u, "GetCapture", 0, [this](Cpu &) { return _captureWindow; });
    stdcall(u, "ReleaseCapture", 0, [this](Cpu &) {
        setCapture(0);
        return 1u;
    });
    // WindowFromPoint(point by value).
    stdcall(u, "WindowFromPoint", 2, [this](Cpu &c) { return windowAt(int32_t(c.arg(0)), int32_t(c.arg(1))); });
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
        return paintOnShow || drawWindows ? sendMessage(c.arg(0), kWmGetText, c.arg(2), c.arg(1))
                                          : callDialogStandIn(c, getWindowText, {c.arg(0), c.arg(1), c.arg(2)});
    });
    const uint32_t getWindowTextLength = provided(u, "GetWindowTextLengthA");
    stdcall(u, "GetWindowTextLengthA", 1, [this, getWindowTextLength, callDialogStandIn](Cpu &c) {
        return paintOnShow || drawWindows ? sendMessage(c.arg(0), kWmGetTextLength, 0, 0)
                                          : callDialogStandIn(c, getWindowTextLength, {c.arg(0)});
    });
    const uint32_t setWindowText = provided(u, "SetWindowTextA");
    stdcall(u, "SetWindowTextA", 2, [this, setWindowText, callDialogStandIn](Cpu &c) {
        return paintOnShow || drawWindows ? sendMessage(c.arg(0), kWmSetText, 0, c.arg(1))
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
        default: // a class's extra bytes, a dialog's DWL_*: kept as set
            return &win.longs[index];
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
    const auto focus = [this](uint32_t handle) { return setFocus(handle); };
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
        const auto before = windowArea(handle);
        it->second.visible = show;
        uint32_t &style = it->second.style;
        if (command == 2 || command == 6 || command == 7 || command == 11)
            style = (style & ~kWsMaximize) | kWsMinimize;
        else if (command == 3)
            style = (style & ~kWsMinimize) | kWsMaximize;
        else if (command == 1 || command == 9)
            style &= ~(kWsMinimize | kWsMaximize);
        if (drawWindows && command == 3) { // SW_MAXIMIZE: the screen, or a child its parent's client area
            Window &w = it->second;
            const auto inside = (w.style & kWsChild) ? clientArea(w.parent) : std::nullopt;
            const Insets f = frameOf(w.style, false, w.exStyle, true);
            w.x = -f.left;
            w.y = -f.top;
            w.width = (inside ? (*inside)[2] : screenWidth) + f.left + f.right;
            w.height = (inside ? (*inside)[3] : screenHeight) + f.top + f.bottom;
        }
        if (show != was)
            sendMessage(handle, kWmShowWindow, show, 0);
        if (const Window *win = window(handle); win && show && !was && !(win->style & kWsChild))
            activate(handle);
        if (paintOnShow && show && !was && window(handle)) {
            uint32_t result = 0;
            if (Error error = c.call(standIn("USER32.dll", "InvalidateRect"), {handle, 0, 1}, result))
                c.abort(error.message);
        }
        if (drawWindows && show && !was)
            paintShown(handle);
        if (drawWindows && !show && was) {
            if (before)
                uncover(*before);
            moveFocusFrom(handle);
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
        const uint32_t flags = args[6];
        if (drawWindows) {
            {
                const Window &w = it->second;
                moveWindow(args[0], (flags & 2) ? w.x : int32_t(args[2]), (flags & 2) ? w.y : int32_t(args[3]),
                           (flags & 1) ? w.width : int32_t(args[4]), (flags & 1) ? w.height : int32_t(args[5]));
            }
            it = _windows.find(args[0]); // its procedure may have destroyed it
            if (it == _windows.end())
                return 1u;
            Window &w = it->second;
            const bool was = w.visible;
            if (flags & 0x40)
                w.visible = true;
            if (flags & 0x80)
                w.visible = false;
            if (w.visible && !was)
                paintShown(args[0]);
            if (!w.visible && was)
                if (const auto area = windowArea(args[0]))
                    uncover(*area);
            return 1u;
        }
        Window &w = it->second;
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
        if (drawWindows) { // its messages sent, and it painted
            moveWindow(hwnd, x, y, width, height);
            return 1u;
        }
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
        const auto a = windowArea(c.arg(0));
        if (!a)
            return 0u;
        rect(c, c.arg(1), (*a)[0], (*a)[1], (*a)[0] + (*a)[2], (*a)[1] + (*a)[3]);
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
    struct R {
        int32_t l;
        int32_t t;
        int32_t r;
        int32_t b;
    };
    auto readR = [](Cpu &c, uint32_t p) {
        return R{int32_t(c.read32(p)), int32_t(c.read32(p + 4)), int32_t(c.read32(p + 8)), int32_t(c.read32(p + 12))};
    };
    auto writeR = [rect](Cpu &c, uint32_t p, R x) { rect(c, p, x.l, x.t, x.r, x.b); };
    auto empty = [](R x) { return x.r <= x.l || x.b <= x.t; };
    stdcall(u, "IsRectEmpty", 1, [readR, empty](Cpu &c) { return empty(readR(c, c.arg(0))) ? 1u : 0u; });
    stdcall(u, "InflateRect", 3, [readR, writeR](Cpu &c) {
        R x = readR(c, c.arg(0));
        const int32_t dx = int32_t(c.arg(1));
        const int32_t dy = int32_t(c.arg(2));
        writeR(c, c.arg(0), {x.l - dx, x.t - dy, x.r + dx, x.b + dy});
        return 1u;
    });
    stdcall(u, "IntersectRect", 3, [readR, writeR, empty](Cpu &c) {
        const R a = readR(c, c.arg(1));
        const R b = readR(c, c.arg(2));
        const R x{std::max(a.l, b.l), std::max(a.t, b.t), std::min(a.r, b.r), std::min(a.b, b.b)};
        if (empty(a) || empty(b) || empty(x)) {
            writeR(c, c.arg(0), {0, 0, 0, 0});
            return 0u;
        }
        writeR(c, c.arg(0), x);
        return 1u;
    });
    stdcall(u, "UnionRect", 3, [readR, writeR, empty](Cpu &c) {
        const R a = readR(c, c.arg(1));
        const R b = readR(c, c.arg(2));
        if (empty(a) && empty(b)) {
            writeR(c, c.arg(0), {0, 0, 0, 0});
            return 0u;
        }
        writeR(c, c.arg(0),
               empty(a)   ? b
               : empty(b) ? a
                          : R{std::min(a.l, b.l), std::min(a.t, b.t), std::max(a.r, b.r), std::max(a.b, b.b)});
        return 1u;
    });
    // PtInRect(rect, point) takes the POINT by value: x and y as two arguments.
    stdcall(u, "PtInRect", 3, [readR](Cpu &c) {
        const R x = readR(c, c.arg(0));
        const int32_t px = int32_t(c.arg(1));
        const int32_t py = int32_t(c.arg(2));
        return px >= x.l && px < x.r && py >= x.t && py < x.b ? 1u : 0u;
    });
    stdcall(u, "IsCharAlphaNumericA", 1, [](Cpu &c) {
        const uint8_t ch = uint8_t(c.arg(0));
        // Code page 1252's letters above ASCII: 0xc0 to 0xff but for the
        // multiplication and division signs, and Š, Œ, Ž, š, œ, ž, Ÿ.
        const bool latin = (ch >= 0xc0 && ch != 0xd7 && ch != 0xf7) || ch == 0x8a || ch == 0x8c || ch == 0x8e ||
                           ch == 0x9a || ch == 0x9c || ch == 0x9e || ch == 0x9f;
        return std::isalnum(ch) || latin ? 1u : 0u;
    });
    stdcall(u, "GetClientRect", 2, [this, rect](Cpu &c) {
        const auto area = clientArea(c.arg(0));
        if (!area || !c.arg(1) || !c.valid(c.arg(1), 16))
            return 0u;
        rect(c, c.arg(1), 0, 0, (*area)[2], (*area)[3]);
        return 1u;
    });
    // SystemParametersInfoA(action, parameter, pointer, flags): the work
    // area is the screen; the screen saver isn't on; settings are taken.
    stdcall(u, "SystemParametersInfoA", 4, [this, rect](Cpu &c) {
        const uint32_t out = c.arg(2);
        switch (c.arg(0)) {
        case 0x30: // SPI_GETWORKAREA
            if (!out || !c.valid(out, 16))
                return 0u;
            rect(c, out, 0, 0, screenWidth, screenHeight);
            return 1u;
        case 0x03: // SPI_GETMOUSE: the two thresholds and the acceleration, Windows' defaults
            if (!c.valid(out, 12))
                return 0u;
            c.write32(out, 6);
            c.write32(out + 4, 10);
            c.write32(out + 8, 1);
            return 1u;
        case 0x04: // SPI_SETMOUSE
        case 0x10: // SPI_GETSCREENSAVEACTIVE
        case 0x0e: // SPI_GETSCREENSAVETIMEOUT
            if (c.valid(out, 4))
                c.write32(out, 0);
            return 1u;
        case 0x11: // SPI_SETSCREENSAVEACTIVE
        case 0x0f: // SPI_SETSCREENSAVETIMEOUT
        case 0x61: // SPI_SCREENSAVERRUNNING
            return 1u;
        default:
            return 0u;
        }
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
        case 11:
        case 12:
        case 13:
        case 14:
            return 32u; // SM_CXICON, SM_CYICON, SM_CXCURSOR, SM_CYCURSOR
        case 19:
            return 1u; // SM_MOUSEPRESENT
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
    stdcall(u, "SetTimer", 4, [this, nextId = uint32_t(1)](Cpu &c) mutable {
        const uint32_t hwnd = c.arg(0);
        uint32_t id = c.arg(1);
        if (hwnd && !window(hwnd))
            return 0u;
        if (!hwnd && !_windowTimers.contains({0, id}))
            id = nextId++;
        const uint32_t interval = std::clamp(c.arg(2), kUserTimerMinimum, kUserTimerMaximum);
        _windowTimers.insert_or_assign({hwnd, id}, WindowTimer{interval, milliseconds() + interval, c.arg(3)});
        return id ? id : 1u;
    });
    stdcall(u, "KillTimer", 2, [this](Cpu &c) { return uint32_t(_windowTimers.erase({c.arg(0), c.arg(1)})); });
    // PeekMessageA(msg, window, first, last, remove): the oldest message for
    // the window (0: any) in the range (0, 0: any). WM_QUIT is for any window.
    struct MessagePosition {
        uint32_t time = 0;
        uint32_t point = 0;
    };
    const auto lastMessage = std::make_shared<MessagePosition>();
    stdcall(u, "GetMessageTime", 0, [lastMessage](Cpu &) { return lastMessage->time; });
    stdcall(u, "GetMessagePos", 0, [lastMessage](Cpu &) { return lastMessage->point; });
    const auto receiveMessage = [this, lastMessage](Cpu &c, bool block) {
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
            if (drawWindows)
                repeatScroll();
            if (findMessage() != _messages.end())
                return true;
            if (_windowTimers.empty())
                return false;
            // WM_TIMER is low priority and does not accumulate missed ticks.
            const uint32_t now = milliseconds();
            for (auto &[key, timer] : _windowTimers) {
                const auto [handle, id] = key;
                const Window *owner = window(handle);
                if (int32_t(now - timerFires(timer.deadline)) < 0 ||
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
    // WM_CHAR for it, as a US keyboard types it, Shift held or not.
    stdcall(u, "TranslateMessage", 1, [this](Cpu &c) {
        const uint32_t m = c.arg(0);
        if (!c.valid(m, 16) || c.read32(m + 4) != kWmKeyDown)
            return 0u;
        const uint32_t key = c.read32(m + 8);
        const bool shift = _keysDown[0x10] || _keysDown[0xa0] || _keysDown[0xa1];
        static const std::map<uint32_t, std::pair<char, char>> kMarks = {
            {0xba, {';', ':'}},  {0xbb, {'=', '+'}}, {0xbc, {',', '<'}},  {0xbd, {'-', '_'}},
            {0xbe, {'.', '>'}},  {0xbf, {'/', '?'}}, {0xc0, {'`', '~'}},  {0xdb, {'[', '{'}},
            {0xdc, {'\\', '|'}}, {0xdd, {']', '}'}}, {0xde, {'\'', '"'}}, {0x6a, {'*', '*'}},
            {0x6b, {'+', '+'}},  {0x6d, {'-', '-'}}, {0x6e, {'.', '.'}},  {0x6f, {'/', '/'}},
        };
        static const char kDigitsShifted[] = ")!@#$%^&*(";
        uint32_t ch = 0;
        if (key >= 'A' && key <= 'Z')
            ch = shift ? key : key - 'A' + 'a';
        else if (key >= '0' && key <= '9')
            ch = shift ? uint8_t(kDigitsShifted[key - '0']) : key;
        else if (key == ' ' || key == 8 || key == 9 || key == 13 || key == 27)
            ch = key;
        else if (key >= 0x60 && key <= 0x69) // the keypad's digits
            ch = '0' + (key - 0x60);
        else if (auto mark = kMarks.find(key); mark != kMarks.end())
            ch = uint8_t(shift ? mark->second.second : mark->second.first);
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
        // WM_NCHITTEST: what's at a point on the screen, by the window's
        // frame: its client area, a scroll bar, a caption's button, the
        // caption, its border, or nowhere of it.
        if (message == kWmNcHitTest) {
            const int x = int16_t(c.arg(3) & 0xffff);
            const int y = int16_t(c.arg(3) >> 16);
            const auto whole = windowArea(handle);
            const auto inside = clientArea(handle);
            auto within = [&](const std::array<int, 4> &a) {
                return x >= a[0] && x < a[0] + a[2] && y >= a[1] && y < a[1] + a[3];
            };
            if (!whole || !inside || !within(*whole))
                return 0u; // HTNOWHERE
            if (within(*inside))
                return kHtClient;
            for (int bar = 0; bar < 2; ++bar)
                if (const auto a = scrollBarArea(handle, bar); a && within(*a))
                    return bar ? kHtVScroll : kHtHScroll;
            // HTCLOSE, HTMAXBUTTON, HTMINBUTTON
            for (const auto &[button, hit] : {std::pair{0, 20u}, std::pair{1, 9u}, std::pair{2, 8u}})
                if (const auto a = captionButtonArea(handle, button); a && within(*a))
                    return hit;
            const Window *w = window(handle);
            const Insets f = frameOf(w->style, false, w->exStyle);
            const bool caption = (w->style & kWsCaption) == kWsCaption && y >= (*whole)[1] + f.left &&
                                 y < (*inside)[1] && x >= (*inside)[0] && x < (*inside)[0] + (*inside)[2];
            return caption ? 2u : 18u; // HTCAPTION, HTBORDER
        }
        // With drawWindows, WM_SETCURSOR as Windows answers it: a child's
        // parent is asked first; on the client area the class's pointer is
        // set, if it has one (and the answer says so), elsewhere the arrow.
        if (drawWindows && message == kWmSetCursor) {
            const Window *w = window(handle);
            if (w && (w->style & kWsChild) && w->parent)
                if (const uint32_t r = sendMessage(w->parent, kWmSetCursor, wParam, c.arg(3)))
                    return r;
            if ((c.arg(3) & 0xffff) != kHtClient) {
                _cursor = kResourceHandles + kFirstStandardCursor; // IDC_ARROW
                return 0u;
            }
            auto cls = w ? _classes.find(lower(w->className)) : _classes.end();
            if (cls != _classes.end() && cls->second.fields[6])
                _cursor = cls->second.fields[6];
            return 1u;
        }
        // With drawWindows, WM_NCLBUTTONDOWN on a scroll bar: an arrow
        // scrolls a line, the track a page, again and again while it's
        // held; the thumb is dragged. The bar is held until the button's
        // let go.
        if (drawWindows && message == kWmNcLButtonDown && (wParam == kHtHScroll || wParam == kHtVScroll)) {
            const int bar = wParam == kHtVScroll ? 1 : 0;
            const auto area = scrollBarArea(handle, bar);
            if (!area)
                return 0u;
            const int x = int16_t(c.arg(3) & 0xffff);
            const int y = int16_t(c.arg(3) >> 16);
            const int part = scrollPart(handle, bar, x, y);
            if (part < 0)
                return 0u;
            ScrollHold h;
            h.window = handle;
            h.bar = bar;
            h.pos = window(handle)->scroll[size_t(bar)].pos;
            h.thumb = part == kScrollThumb;
            if (h.thumb) {
                const int along = bar ? y - (*area)[1] : x - (*area)[0];
                h.grab = along - scrollThumb(handle, bar);
            }
            h.request = h.thumb ? 0 : uint32_t(part);
            h.nextMs = milliseconds() + kScrollFirstRepeatMs;
            _scrollHold = h;
            if (!h.thumb)
                sendMessage(handle, bar ? kWmVScroll : kWmHScroll, h.request, 0);
            return 0u;
        }
        // A caption's button: its command, on the press (Windows waits for
        // the release over it).
        if (drawWindows && message == kWmNcLButtonDown && (wParam == 20 || wParam == 9 || wParam == 8)) {
            const Window *w = window(handle);
            const uint32_t command = wParam == 20                    ? kScClose
                                     : wParam == 8                   ? kScMinimize
                                     : w && (w->style & kWsMaximize) ? kScRestore
                                                                     : kScMaximize;
            postMessage(handle, kWmSysCommand, command, c.arg(3));
            return 0u;
        }
        // With drawWindows, minimized, the player's own window is put away,
        // for the system to bring back (restored()); the program is told as
        // Windows tells it.
        if (drawWindows && message == kWmSysCommand && (wParam & 0xfff0) == kScMinimize) {
            auto it = _windows.find(handle);
            if (!minimize || it == _windows.end() || (it->second.style & (kWsChild | kWsMinimize)))
                return 0u;
            it->second.style |= kWsMinimize;
            sendMessage(handle, kWmActivate, 0x10000, 0); // WA_INACTIVE, minimized
            sendMessage(handle, kWmActivateApp, 0, 0);
            sendMessage(handle, kWmSize, 1, 0); // SIZE_MINIMIZED
            minimize();
            return 0u;
        }
        // Maximized to fill the screen (a child its parent), its place kept;
        // restored to it.
        if (drawWindows && message == kWmSysCommand &&
            ((wParam & 0xfff0) == kScMaximize || (wParam & 0xfff0) == kScRestore)) {
            auto it = _windows.find(handle);
            if (it == _windows.end())
                return 0u;
            Window &w = it->second;
            if ((wParam & 0xfff0) == kScMaximize && !(w.style & kWsMaximize)) {
                w.restored = {w.x, w.y, w.width, w.height};
                const auto inside = (w.style & kWsChild) ? clientArea(w.parent) : std::nullopt;
                const Insets f = frameOf(w.style, false, w.exStyle, true);
                w.style |= kWsMaximize;
                moveWindow(handle, -f.left, -f.top, (inside ? (*inside)[2] : screenWidth) + f.left + f.right,
                           (inside ? (*inside)[3] : screenHeight) + f.top + f.bottom);
            } else if ((wParam & 0xfff0) == kScRestore && (w.style & kWsMaximize)) {
                w.style &= ~kWsMaximize;
                const std::array<int, 4> r = w.restored;
                moveWindow(handle, r[0], r[1], r[2], r[3]);
            }
            return 0u;
        }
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
    // LoadIconA(instance, name): a handle by number; the module a program's
    // own came from is kept, for its picture in a drawn caption.
    stdcall(u, "LoadIconA", 2, [this](Cpu &c) {
        const uint32_t handle = kResourceHandles + (c.arg(1) & 0xffff);
        if (c.arg(0) && c.arg(1) < 0x10000)
            _iconModules[handle] = c.arg(0);
        return handle;
    });
    stdcall(u, "LoadCursorA", 2, [](Cpu &c) { return kResourceHandles + (c.arg(1) & 0xffff); });
    // LoadCursorFromFileA(file): a cursor (.cur) or animated cursor (.ani)
    // file, a handle of its own while the file's there, else NULL; its
    // pictures are read when it's first shown.
    stdcall(u, "LoadCursorFromFileA", 1, [this](Cpu &c) {
        const std::string name = c.string(c.arg(0));
        const auto host = mapPath ? mapPath(fullPath(name), false) : std::nullopt;
        std::error_code ec;
        if (!host || !std::filesystem::is_regular_file(*host, ec)) {
            setLastError(2); // ERROR_FILE_NOT_FOUND
            return 0u;
        }
        _fileCursors.push_back(*host);
        return kFileCursors + uint32_t(_fileCursors.size() - 1);
    });
    stdcall(u, "SetCursor", 1, [this](Cpu &c) {
        const uint32_t was = _cursor;
        _cursor = c.arg(0);
        return was;
    });
    stdcall(u, "GetCursor", 0, [this](Cpu &) { return _cursor; });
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
            return screenBits <= 8 ? 256u : ~0u; // NUMCOLORS: -1 above 8 bits
        case 38:
            return screenBits <= 8 ? 0x100u : 0u; // RASTERCAPS: RC_PALETTE
        case 88:
        case 90:
            return 96u; // LOGPIXELSX, LOGPIXELSY
        case 104:
            return screenBits <= 8 ? 256u : 0u; // SIZEPALETTE
        case 116:
            return 60u; // VREFRESH
        default:
            return 0u;
        }
    });
    // GetSystemPaletteEntries: none unless the desktop has a palette, when
    // they're greys.
    stdcall(g, "GetSystemPaletteEntries", 4, [this](Cpu &c) {
        const uint32_t start = c.arg(1);
        const uint32_t count = c.arg(2);
        const uint32_t out = c.arg(3);
        if (screenBits > 8)
            return 0u;
        if (!out)
            return 256u;
        uint32_t n = 0;
        for (; n < count && start + n < 256 && c.valid(out + 4 * n, 4); ++n) {
            const uint32_t v = start + n;
            c.write32(out + 4 * n, v | v << 8 | v << 16);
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
    stdcall(u, "GetSysColor", 1, [](Cpu &c) { return c.arg(0) < std::size(kSysColors) ? kSysColors[c.arg(0)] : 0u; });
    stdcall(g, "GetStockObject", 1, [](Cpu &c) { return kStockObjects + c.arg(0); });
}

const Cursor *Win32Process::pointer() {
    if (_cursorShown < 0 || !_cursor)
        return nullptr;
    // Windows' own (LoadCursorA's IDC_ numbers) are all shown as Reluva's arrow.
    if (const uint32_t id = cursorResource(_cursor); id >= kFirstStandardCursor && id <= kLastStandardCursor) {
        if (_arrow.empty())
            _arrow = standardArrow();
        return &_arrow;
    }
    if (_cursor < kFileCursors || _cursor - kFileCursors >= _fileCursors.size())
        return nullptr;
    auto it = _cursorPictures.find(_cursor);
    if (it == _cursorPictures.end()) {
        CursorFile file;
        std::ifstream in(_fileCursors[_cursor - kFileCursors], std::ios::binary);
        const std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (Error e = readCursorFile(data, file)) {
            if (output)
                output("The cursor " + _fileCursors[_cursor - kFileCursors].filename().string() + " " + e.message +
                       "\n");
            file = CursorFile();
        }
        it = _cursorPictures.emplace(_cursor, std::move(file)).first;
    }
    return it->second.at(milliseconds ? milliseconds() : 0);
}

const Cursor *Win32Process::windowIcon(Cpu &c, uint32_t window) {
    const Window *w = this->window(window);
    if (!w)
        return nullptr;
    const auto cls = _classes.find(lower(w->className));
    if (cls == _classes.end() || !cls->second.fields[5])
        return nullptr;
    const uint32_t handle = cls->second.fields[5];
    const auto from = _iconModules.find(handle);
    if (from == _iconModules.end())
        return nullptr;
    auto it = _iconPictures.find(handle);
    if (it == _iconPictures.end())
        it = _iconPictures.emplace(handle, readIcon(c, from->second, handle - kResourceHandles)).first;
    return it->second.empty() ? nullptr : &it->second;
}

// An icon resource as Windows keeps it: a group (RT_GROUP_ICON) listing
// its sizes, each a picture of its own (RT_ICON) laid out as in an .ico
// file but for the header, which is made here for readCursorFile. The 16
// by 16 picture if there is one, else the smallest, scaled.
Cursor Win32Process::readIcon(Cpu &c, uint32_t instance, uint32_t id) const {
    const Module *m = moduleAt(instance);
    const auto [group, size] = m ? resourceData(*m, findModuleResource(*m, 14, id)) : std::pair<uint32_t, uint32_t>{};
    if (!group || size < 6)
        return {};
    const uint32_t count = std::min<uint32_t>(c.read16(group + 4), (size - 6) / 14);
    uint32_t best = 0;
    int bestWidth = 0;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t entry = group + 6 + 14 * i;
        const int width = c.read8(entry) ? c.read8(entry) : 256;
        if (!best || (width == 16) > (bestWidth == 16) || (bestWidth != 16 && width < bestWidth))
            best = entry, bestWidth = width;
    }
    if (!best)
        return {};
    const auto [picture, pictureSize] = resourceData(*m, findModuleResource(*m, 3, c.read16(best + 12)));
    if (!picture || !pictureSize)
        return {};
    std::vector<uint8_t> file = {0, 0, 1, 0, 1, 0};
    for (uint32_t i = 0; i < 8; ++i)
        file.push_back(c.read8(best + i));
    for (int i = 0; i < 4; ++i)
        file.push_back(uint8_t(pictureSize >> (8 * i)));
    file.insert(file.end(), {22, 0, 0, 0});
    for (uint32_t i = 0; i < pictureSize; ++i)
        file.push_back(c.read8(picture + i));
    CursorFile read;
    if (readCursorFile(file, read) || read.frames.empty())
        return {};
    const Cursor &from = read.frames[0];
    Cursor out;
    out.w = out.h = 16;
    out.rgba.resize(16 * 16 * 4);
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x)
            std::copy_n(from.pixel(x * from.w / 16, y * from.h / 16), 4, out.pixel(x, y));
    return out;
}

void Win32Process::restored() {
    for (auto &[handle, w] : _windows) {
        if (!(w.style & kWsMinimize))
            continue;
        w.style &= ~kWsMinimize;
        const auto area = clientArea(handle);
        sendMessage(handle, kWmActivateApp, 1, 0);
        sendMessage(handle, kWmActivate, 1, 0); // WA_ACTIVE
        sendMessage(handle, kWmSize, 0, area ? uint32_t((*area)[2]) | uint32_t((*area)[3]) << 16 : 0);
        setFocus(handle);
        paintShown(handle);
    }
}

} // namespace reluva::x86
