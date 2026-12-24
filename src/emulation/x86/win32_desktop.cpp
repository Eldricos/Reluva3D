// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What a program of Windows 98's desktop calls of USER32, SHELL32 and
// comdlg32 besides its windows and messages, as Microsoft documents it:
// the classes of windows and finding windows by them, rectangles, edges
// and focus rectangles, cursors, and opening documents.

#include "emulation/x86/win32.h"
#include "emulation/x86/win32_gdi_era.h"

#include "common/text.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace reluva::x86 {

namespace {

constexpr uint32_t kErrorClassMissing = 1411;    // ERROR_CLASS_DOES_NOT_EXIST
constexpr uint32_t kErrorClassHasWindows = 1412; // ERROR_CLASS_HAS_WINDOWS
constexpr uint32_t kErrorInvalidIndex = 1413;
constexpr uint32_t kWsChild = 0x40000000;
constexpr uint32_t kDesktopWindow = 0x10004;
constexpr uint32_t kNoAssociation = 31; // SE_ERR_NOASSOC

using Bounds = std::array<int32_t, 4>; // left, top, right, bottom

std::optional<Bounds> readBounds(const Cpu &c, uint32_t at) {
    if (!at || !c.valid(at, 16))
        return std::nullopt;
    return Bounds{int32_t(c.read32(at)), int32_t(c.read32(at + 4)), int32_t(c.read32(at + 8)),
                  int32_t(c.read32(at + 12))};
}

void writeBounds(Cpu &c, uint32_t at, const Bounds &bounds) {
    for (uint32_t i = 0; i < 4; ++i)
        c.write32(at + i * 4, uint32_t(bounds[i]));
}

/** CreateCursor's: its picture isn't kept, as nothing draws it. */
struct MadeCursor : KernelObject {};

/** Where GetClassLongA's index is in a WNDCLASSA's fields; none for the class's extra bytes. */
std::optional<size_t> classField(uint32_t index) {
    switch (int32_t(index)) {
    case -26: // GCL_STYLE
        return 0;
    case -24: // GCL_WNDPROC
        return 1;
    case -20: // GCL_CBCLSEXTRA
        return 2;
    case -18: // GCL_CBWNDEXTRA
        return 3;
    case -16: // GCL_HMODULE
        return 4;
    case -14: // GCL_HICON
        return 5;
    case -12: // GCL_HCURSOR
        return 6;
    case -10: // GCL_HBRBACKGROUND
        return 7;
    case -8: // GCL_MENUNAME
        return 8;
    default:
        return std::nullopt;
    }
}

} // namespace

void Win32Process::addDesktopStandIns() {
    const char *u = "USER32.dll";

    // Classes.
    const auto field = [this](Cpu &c) -> uint32_t * {
        const Window *win = window(c.arg(0));
        const auto found = win ? _classes.find(text::toLower(win->className)) : _classes.end();
        const auto index = classField(c.arg(1));
        if (found == _classes.end() || !index) {
            _lastError = kErrorInvalidIndex;
            return nullptr;
        }
        return &found->second.fields[*index];
    };
    stdcall(u, "GetClassLongA", 2, [field](Cpu &c) {
        const uint32_t *value = field(c);
        return value ? *value : 0u;
    });
    // A new style is the class's other windows' too; a new procedure, only
    // of windows made from now on.
    stdcall(u, "SetClassLongA", 3, [this, field](Cpu &c) {
        uint32_t *value = field(c);
        if (!value)
            return 0u;
        const std::string name = text::toLower(window(c.arg(0))->className);
        if (classField(c.arg(1)) == size_t(0))
            for (auto &[handle, win] : _windows)
                if (text::toLower(win.className) == name)
                    win.classStyle = c.arg(2);
        return std::exchange(*value, c.arg(2));
    });
    // GetClassNameA(window, buffer, size): cut to fit.
    stdcall(u, "GetClassNameA", 3, [this](Cpu &c) {
        const Window *win = window(c.arg(0));
        const uint32_t size = c.arg(2);
        if (!win || int32_t(size) <= 0 || !c.writeString(c.arg(1), win->className, size))
            return 0u;
        return uint32_t(std::min<size_t>(win->className.size(), size - 1));
    });
    // UnregisterClassA(name, instance): atoms aren't looked up.
    stdcall(u, "UnregisterClassA", 2, [this](Cpu &c) {
        const std::string name = c.arg(0) >= 0x10000 ? text::toLower(c.string(c.arg(0))) : std::string();
        const auto found = _classes.find(name);
        if (found == _classes.end()) {
            _lastError = kErrorClassMissing;
            return 0u;
        }
        for (const auto &[handle, win] : _windows)
            if (text::toLower(win.className) == name) {
                _lastError = kErrorClassHasWindows;
                return 0u;
            }
        _classes.erase(found);
        return 1u;
    });

    // Finding windows.
    // FindWindowExA(parent, after, class, title): among a window's children,
    // or the top-level windows for 0 and the desktop, from the top down.
    stdcall(u, "FindWindowExA", 4, [this](Cpu &c) {
        const uint32_t parent = c.arg(0) == kDesktopWindow ? 0 : c.arg(0);
        const uint32_t after = c.arg(1);
        const std::string name = c.arg(2) >= 0x10000 ? text::toLower(c.string(c.arg(2))) : std::string();
        const std::optional<std::string> title = c.arg(3) ? std::optional(c.string(c.arg(3))) : std::nullopt;
        const auto belongs = [parent](const Window &win) {
            return win.style & kWsChild ? parent && win.parent == parent : !parent;
        };
        auto it = _windows.rbegin();
        if (after) {
            const auto found = _windows.find(after);
            if (found == _windows.end() || !belongs(found->second))
                return 0u;
            it = std::make_reverse_iterator(found);
        }
        for (; it != _windows.rend(); ++it) {
            const Window &win = it->second;
            if (belongs(win) && (name.empty() || text::toLower(win.className) == name) &&
                (!title || win.title == *title))
                return it->first;
        }
        return 0u;
    });
    stdcall(u, "IsChild", 2, [this](Cpu &c) {
        const Window *win = window(c.arg(1));
        for (size_t depth = 0; win && (win->style & kWsChild) && depth < _windows.size(); ++depth) {
            if (win->parent == c.arg(0))
                return 1u;
            win = window(win->parent);
        }
        return 0u;
    });
    // The only process there is, is this one, which isn't starting.
    stdcall(u, "WaitForInputIdle", 2, [](Cpu &) { return 0u; });

    // Rectangles.
    stdcall(u, "IntersectRect", 3, [](Cpu &c) {
        const auto a = readBounds(c, c.arg(1));
        const auto b = readBounds(c, c.arg(2));
        if (!a || !b || !c.arg(0) || !c.valid(c.arg(0), 16))
            return 0u;
        const Bounds both{std::max((*a)[0], (*b)[0]), std::max((*a)[1], (*b)[1]), std::min((*a)[2], (*b)[2]),
                          std::min((*a)[3], (*b)[3])};
        const bool meet = both[0] < both[2] && both[1] < both[3];
        writeBounds(c, c.arg(0), meet ? both : Bounds{});
        return meet ? 1u : 0u;
    });
    // PtInRect(rect, x, y): the POINT is passed by value.
    stdcall(u, "PtInRect", 3, [](Cpu &c) {
        const auto r = readBounds(c, c.arg(0));
        const int32_t x = int32_t(c.arg(1));
        const int32_t y = int32_t(c.arg(2));
        return r && x >= (*r)[0] && x < (*r)[2] && y >= (*r)[1] && y < (*r)[3] ? 1u : 0u;
    });

    // DrawEdge(dc, RECT*, edge, flags): an outer line and an inner one
    // along the sides asked for, in the 3D colours. BF_DIAGONAL's lines
    // aren't drawn.
    stdcall(u, "DrawEdge", 4, [this](Cpu &c) {
        constexpr uint32_t kLeft = 1;
        constexpr uint32_t kTop = 2;
        constexpr uint32_t kRight = 4;
        constexpr uint32_t kBottom = 8;
        constexpr uint32_t kMiddle = 0x800;
        constexpr uint32_t kSoft = 0x1000;
        constexpr uint32_t kAdjust = 0x2000;
        constexpr uint32_t kFlat = 0x4000;
        constexpr uint32_t kMono = 0x8000;
        // GetSysColor's.
        constexpr uint32_t kWindow = 5;
        constexpr uint32_t kWindowFrame = 6;
        constexpr uint32_t kFace = 15;
        constexpr uint32_t kShadow = 16;
        constexpr uint32_t kHighlight = 20;
        constexpr uint32_t kDarkShadow = 21;
        constexpr uint32_t kLight = 22;
        const auto given = readBounds(c, c.arg(1));
        if (!given)
            return 0u;
        Bounds r = *given;
        const uint32_t edge = c.arg(2);
        const uint32_t flags = c.arg(3);
        const DeviceContext &dc = deviceContext(c.arg(0));
        const int dx = -dc.viewportX; // which fillRect doesn't count
        const int dy = -dc.viewportY;
        const auto fill = [&](int left, int top, int right, int bottom, uint32_t color) {
            fillRect(c, c.arg(0), left + dx, top + dy, right + dx, bottom + dy, brushColor(color + 1, true));
        };
        const auto line = [&](uint32_t topLeft, uint32_t bottomRight) {
            if (flags & kFlat)
                topLeft = bottomRight = kShadow;
            if (flags & kMono)
                topLeft = bottomRight = kWindowFrame;
            if (flags & kLeft)
                fill(r[0], r[1], r[0] + 1, r[3], topLeft);
            if (flags & kTop)
                fill(r[0], r[1], r[2], r[1] + 1, topLeft);
            if (flags & kRight)
                fill(r[2] - 1, r[1], r[2], r[3], bottomRight);
            if (flags & kBottom)
                fill(r[0], r[3] - 1, r[2], r[3], bottomRight);
            r[0] += flags & kLeft ? 1 : 0;
            r[1] += flags & kTop ? 1 : 0;
            r[2] -= flags & kRight ? 1 : 0;
            r[3] -= flags & kBottom ? 1 : 0;
        };
        const bool soft = flags & kSoft;
        if (edge & 1) // BDR_RAISEDOUTER
            line(soft ? kHighlight : kLight, kDarkShadow);
        else if (edge & 2) // BDR_SUNKENOUTER
            line(soft ? kDarkShadow : kShadow, kHighlight);
        if (edge & 4) // BDR_RAISEDINNER
            line(soft ? kLight : kHighlight, kShadow);
        else if (edge & 8) // BDR_SUNKENINNER
            line(soft ? kShadow : kDarkShadow, kLight);
        if (flags & kMiddle)
            fill(r[0], r[1], r[2], r[3], flags & kMono ? kWindow : kFace);
        if (flags & kAdjust)
            writeBounds(c, c.arg(1), r);
        return 1u;
    });
    // DrawFocusRect(dc, RECT*): every other pixel around it inverted, so
    // that a second call takes it away.
    stdcall(u, "DrawFocusRect", 2, [this](Cpu &c) {
        const auto r = readBounds(c, c.arg(1));
        if (!r)
            return 0u;
        const DeviceContext &dc = deviceContext(c.arg(0));
        if (!dc.target || !dc.target->pixelOf || !dc.target->colorOf)
            return 1u;
        const GdiBitmap &b = *dc.target;
        const auto area = dc.clip.value_or(std::array<int, 4>{0, 0, b.width, b.height});
        const int left = (*r)[0] - dc.originX + dc.viewportX;
        const int top = (*r)[1] - dc.originY + dc.viewportY;
        const int right = (*r)[2] - dc.originX + dc.viewportX;
        const int bottom = (*r)[3] - dc.originY + dc.viewportY;
        for (int y = std::max({top, area[1], 0}); y < std::min({bottom, area[3], b.height}); ++y)
            for (int x = std::max({left, area[0], 0}); x < std::min({right, area[2], b.width}); ++x) {
                const bool side = x == left || x == right - 1 || y == top || y == bottom - 1;
                if (side && ((x + y) & 1))
                    gdi::writePixel(c, b, x, y, b.pixelOf(~b.colorOf(gdi::readPixel(c, b, x, y)) & 0xffffff));
            }
        drawnOn(c.arg(0));
        return 1u;
    });

    // CreateCursor(instance, hot x, hot y, width, height, AND mask, XOR
    // mask): cursorResource() has no number for one, so an engine that goes
    // by it hides the pointer. That's right for the empty cursor a game
    // that draws its own pointer makes.
    stdcall(u, "CreateCursor", 7, [this](Cpu &) { return addHandle(std::make_shared<MadeCursor>()); });
    // One LoadCursorA gave is shared, and stays.
    stdcall(u, "DestroyCursor", 1, [this](Cpu &c) {
        if (object<MadeCursor>(c.arg(0)))
            return closeHandle(c.arg(0)) ? 1u : 0u;
        return cursorResource(c.arg(0)) ? 1u : 0u;
    });

    // Documents and web pages: no program is there to open one.
    const auto cannotOpen = [this](const char *call, const std::string &what) {
        if (output)
            output(std::string("not opened (") + call + "): " + what + "\n");
        return kNoAssociation;
    };
    // ShellExecuteA(window, verb, file, parameters, folder, show)
    stdcall("SHELL32.dll", "ShellExecuteA", 6, [cannotOpen](Cpu &c) {
        return cannotOpen("ShellExecuteA", c.arg(2) ? c.string(c.arg(2)) : std::string());
    });
    // FindExecutableA(file, folder, result)
    stdcall("SHELL32.dll", "FindExecutableA", 3, [](Cpu &c) {
        if (c.arg(2))
            c.writeString(c.arg(2), "", 1);
        return kNoAssociation;
    });
    // Answered as by a player who cancels.
    stdcall("comdlg32.dll", "GetSaveFileNameA", 1, [cannotOpen](Cpu &) {
        cannotOpen("GetSaveFileNameA", "a dialog to choose a file");
        return 0u;
    });
}

} // namespace reluva::x86
