// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/com_values.h"
#include "emulation/x86/directx/dshow_state.h"

#include <algorithm>
#include <cstring>
#include <utility>

// A film's picture and the window it's in: IVideoWindow and IBasicVideo.

namespace reluva::x86::dshow {

namespace {

constexpr uint32_t kChild = 0x40000000;   // WS_CHILD
constexpr uint32_t kPopup = 0x80000000;   // WS_POPUP
constexpr uint32_t kVisible = 0x10000000; // WS_VISIBLE
constexpr uint32_t kFrame = 0x00c40000;   // WS_CAPTION and WS_THICKFRAME
constexpr uint32_t kLongestCaption = 1024;
constexpr uint32_t kStyle = uint32_t(-16); // GWL_STYLE
constexpr uint32_t kExStyle = uint32_t(-20);

// WS_DISABLED, WS_HSCROLL, WS_MINIMIZE, WS_MAXIMIZE and WS_VSCROLL, which
// the documentation says not to give it.
constexpr uint32_t kNotAllowed = 0x08000000 | 0x00100000 | 0x20000000 | 0x01000000 | 0x00200000;

// The part of a rectangle a method's name says it's about; null if none.
template<class Area>
int *side(Area &area, std::string_view name) {
    const auto ends = [name](std::string_view with) {
        return name.size() >= with.size() && name.substr(name.size() - with.size()) == with;
    };
    if (ends("Left"))
        return &area.left;
    if (ends("Top"))
        return &area.top;
    if (ends("Width"))
        return &area.width;
    return ends("Height") ? &area.height : nullptr;
}

} // namespace

uint32_t Graph::callUser(Cpu &c, const char *name, const std::vector<uint32_t> &arguments) const {
    return callLibrary(c, "USER32.dll", name, arguments);
}

// Windows has no way here to give a window another parent, so it's made
// again for that.
void Graph::makeWindow(Cpu &c) {
    const ProgramMovie &movie = *film()->movie;
    Win32Process &process = _s->process;
    const Win32Process::Window *old = process.window(_window);
    const bool visible = old && old->visible;
    dropWindow(c);
    uint32_t style = _fullScreen ? kPopup : _style;
    const uint32_t parent = _fullScreen ? 0 : _owner;
    Area area;
    if (_fullScreen) {
        area = {0, 0, process.screenWidth, process.screenHeight};
    } else if (_area) {
        area = *_area;
    } else {
        area = {0, 0, movie.width(), movie.height()};
        const uint32_t rect = process.memory().alloc(16);
        c.write32(rect, 0);
        c.write32(rect + 4, 0);
        c.write32(rect + 8, uint32_t(area.width));
        c.write32(rect + 12, uint32_t(area.height));
        if (style & kFrame && !(style & kChild))
            callUser(c, "AdjustWindowRect", {rect, style, 0});
        area.width = int32_t(c.read32(rect + 8) - c.read32(rect));
        area.height = int32_t(c.read32(rect + 12) - c.read32(rect + 4));
        process.memory().free(rect);
    }
    const auto classRoom = uint32_t(std::strlen(kWindowClass) + 1);
    const auto captionRoom = uint32_t(_caption.size() + 1);
    const uint32_t names = process.memory().alloc(classRoom + captionRoom);
    c.writeString(names, kWindowClass, classRoom);
    c.writeString(names + classRoom, _caption, captionRoom);
    _window = callUser(c, "CreateWindowExA",
                       {_exStyle, names, names + classRoom, style, uint32_t(area.left), uint32_t(area.top),
                        uint32_t(area.width), uint32_t(area.height), parent, 0, 0, 0});
    process.memory().free(names);
    if (visible)
        reveal(c);
}

void Graph::dropWindow(Cpu &c) {
    const uint32_t window = std::exchange(_window, 0);
    if (window && _s->process.window(window))
        callUser(c, "DestroyWindow", {window});
}

void Graph::reveal(Cpu &c) {
    const Win32Process::Window *window = _s->process.window(_window);
    if (window && !window->visible && _autoShow && !_closed) {
        callUser(c, "ShowWindow", {_window, 5}); // SW_SHOW
        if (!(_style & kChild) || _fullScreen)
            callUser(c, "SetForegroundWindow", {_window});
    }
    draw();
}

void Graph::place(Cpu &c, const Area &area) {
    constexpr uint32_t kNoOrderOrFocus = 0x14; // SWP_NOZORDER and SWP_NOACTIVATE
    _area = area;
    if (_fullScreen)
        return;
    callUser(c, "SetWindowPos",
             {_window, 0, uint32_t(area.left), uint32_t(area.top), uint32_t(area.width), uint32_t(area.height),
              kNoOrderOrFocus});
    draw();
}

Graph::Area Graph::placed() const {
    if (_fullScreen && _area)
        return *_area;
    const Win32Process::Window *window = _s->process.window(_window);
    return window ? Area{window->x, window->y, window->width, window->height} : Area();
}

Graph::Area Graph::sourceArea() const {
    return _source ? *_source : Area{0, 0, film()->movie->width(), film()->movie->height()};
}

Graph::Area Graph::destination() const {
    if (_destination)
        return *_destination;
    const auto client = _s->process.clientArea(_window);
    return client ? Area{0, 0, (*client)[2], (*client)[3]} : Area();
}

void Graph::draw() const {
    if (!film())
        return;
    ProgramMovie &movie = *film()->movie;
    movie.show(frame());
    const Win32Process::Window *window = _s->process.window(_window);
    const auto client = _s->process.clientArea(_window);
    if (!window || !window->visible || !client || (*client)[2] <= 0 || (*client)[3] <= 0)
        return;
    const int width = (*client)[2];
    const int height = (*client)[3];
    const uint32_t border =
        (_borderColor & 0xff) << 16 | (_borderColor & 0xff00) | (_borderColor >> 16 & 0xff); // red is lowest in it
    std::vector<uint32_t> pixels(size_t(width) * size_t(height), border);
    const Surface &from = movie.picture();
    const Area part = sourceArea();
    const Area to = destination();
    const int first = std::max(0, to.left);
    const int last = std::min(width, to.left + to.width);
    std::vector<int> columns; // of the film's, for each of the window's drawn on
    for (int x = first; x < last; ++x)
        columns.push_back(part.left + int(int64_t(x - to.left) * part.width / to.width));
    for (int y = std::max(0, to.top); y < std::min(height, to.top + to.height); ++y) {
        const int row = part.top + int(int64_t(y - to.top) * part.height / to.height);
        if (row < 0 || row >= from.h)
            continue;
        for (int x = first; x < last; ++x) {
            const int column = columns[size_t(x - first)];
            if (column < 0 || column >= from.w)
                continue;
            const uint8_t *p = from.row(row) + 4 * std::ptrdiff_t(column);
            pixels[size_t(y) * size_t(width) + size_t(x)] = uint32_t(p[0]) << 16 | uint32_t(p[1]) << 8 | p[2];
        }
    }
    _s->process.drawIntoWindow(_window, 0, 0, width, height, pixels.data());
}

std::optional<uint32_t> Graph::message(Cpu &c, uint32_t message, uint32_t wParam, uint32_t lParam) {
    constexpr uint32_t kClose = 0x10;
    constexpr uint32_t kEraseBackground = 0x14;
    constexpr uint32_t kSetCursor = 0x20;
    const bool isInput = (message >= 0x100 && message <= 0x108) || // WM_KEYDOWN to WM_DEADCHAR
                         (message >= 0x200 && message <= 0x209) || // WM_MOUSEMOVE to WM_MBUTTONDBLCLK
                         (message >= 0xa0 && message <= 0xa9);     // the same outside its client area
    if (isInput && _drain)
        _s->process.postMessage(_drain, message, wParam, lParam);
    if (message == kClose) {
        _closed = true;
        callUser(c, "ShowWindow", {_window, 0}); // SW_HIDE
        post({kEventUserAbort, 0, 0});
        return 0;
    }
    if (message == kEraseBackground)
        return 1;
    if (message == kSetCursor && _hidesCursor) {
        callUser(c, "SetCursor", {0});
        return 1;
    }
    return std::nullopt;
}

uint32_t Graph::setFullScreen(Cpu &c, bool full) {
    if (full == _fullScreen)
        return kSFalse;
    if (full)
        _area = placed();
    _fullScreen = full;
    makeWindow(c);
    return kSOk;
}

std::optional<uint32_t> Graph::windowMethod(std::string_view m, Cpu &c) {
    if (!film())
        return kENoInterface;
    Win32Process &process = _s->process;
    const uint32_t value = c.arg(1);
    const Win32Process::Window *window = process.window(_window);
    const auto putArea = [&](const Area &area) {
        put32(c, c.arg(1), uint32_t(area.left));
        put32(c, c.arg(2), uint32_t(area.top));
        put32(c, c.arg(3), uint32_t(area.width));
        put32(c, c.arg(4), uint32_t(area.height));
        return kSOk;
    };
    if (m == "put_Caption") {
        _caption = readWide(c, value, kLongestCaption);
        const auto room = uint32_t(_caption.size() + 1);
        const uint32_t text = process.memory().alloc(room);
        c.writeString(text, _caption, room);
        callUser(c, "SetWindowTextA", {_window, text});
        process.memory().free(text);
        return kSOk;
    }
    if (m == "get_Caption") {
        // A BSTR: its length in bytes comes before it.
        const auto room = uint32_t(_caption.size() + 1);
        const uint32_t text = process.memory().alloc(4 + 2 * room);
        if (!text)
            return kEOutOfMemory;
        c.write32(text, 2 * (room - 1));
        writeWide(c, text + 4, _caption, room);
        put32(c, value, text + 4);
        return kSOk;
    }
    if (m == "put_WindowStyle" || m == "put_WindowStyleEx") {
        const bool isExtended = m == "put_WindowStyleEx";
        if (!isExtended && value & kNotAllowed)
            return kEInvalidArg;
        (isExtended ? _exStyle : _style) = isExtended ? value : value & ~kVisible;
        if (!_fullScreen)
            callUser(c, "SetWindowLongA",
                     {_window, isExtended ? kExStyle : kStyle,
                      isExtended ? value : _style | (window && window->visible ? kVisible : 0)});
        draw();
        return kSOk;
    }
    if (m == "get_WindowStyle") {
        put32(c, value, _style | (window && window->visible ? kVisible : 0));
    } else if (m == "get_WindowStyleEx") {
        put32(c, value, _exStyle);
    } else if (m == "put_AutoShow") {
        _autoShow = value != 0;
    } else if (m == "get_AutoShow") {
        put32(c, value, oaBool(_autoShow));
    } else if (m == "put_WindowState" || m == "put_Visible") {
        callUser(c, "ShowWindow", {_window, m == "put_WindowState" ? value : value ? 5u : 0u});
        _closed = false;
        draw();
    } else if (m == "get_WindowState") {
        put32(c, value, window && window->visible ? 5 : 0); // SW_SHOW, SW_HIDE
    } else if (m == "get_Visible") {
        put32(c, value, oaBool(window && window->visible));
    } else if (m == "put_BackgroundPalette") {
        _palette = oaBool(value != 0);
    } else if (m == "get_BackgroundPalette") {
        put32(c, value, _palette);
    } else if (m == "put_Owner") {
        if (value && !process.window(value))
            return kEInvalidArg;
        if (!_fullScreen)
            _area = placed();
        _owner = value;
        _style = value ? _style | kChild : _style & ~kChild;
        if (!_fullScreen)
            makeWindow(c);
    } else if (m == "get_Owner") {
        put32(c, value, _owner);
    } else if (m == "put_MessageDrain") {
        _drain = value;
    } else if (m == "get_MessageDrain") {
        put32(c, value, _drain);
    } else if (m == "put_BorderColor") {
        _borderColor = value;
        draw();
    } else if (m == "get_BorderColor") {
        put32(c, value, _borderColor);
    } else if (m == "put_FullScreenMode") {
        return setFullScreen(c, value != 0);
    } else if (m == "get_FullScreenMode") {
        put32(c, value, oaBool(_fullScreen));
    } else if (m == "SetWindowForeground") {
        if (value)
            callUser(c, "SetForegroundWindow", {_window});
    } else if (m == "SetWindowPosition") {
        place(c, {int32_t(value), int32_t(c.arg(2)), int32_t(c.arg(3)), int32_t(c.arg(4))});
    } else if (m == "GetWindowPosition") {
        return putArea(_fullScreen ? Area{0, 0, process.screenWidth, process.screenHeight} : placed());
    } else if (m == "GetRestorePosition") {
        return putArea(placed());
    } else if (m == "GetMinIdealImageSize" || m == "GetMaxIdealImageSize") {
        put32(c, value, uint32_t(film()->movie->width()));
        put32(c, c.arg(2), uint32_t(film()->movie->height()));
    } else if (m == "HideCursor") {
        _hidesCursor = value != 0;
    } else if (m == "IsCursorHidden") {
        put32(c, value, oaBool(_hidesCursor));
    } else if (Area area = placed(); int *part = side(area, m)) {
        if (m.substr(0, 4) == "get_") {
            put32(c, value, uint32_t(*part));
        } else {
            *part = int32_t(value);
            place(c, area);
        }
    }
    return kSOk; // NotifyOwnerMessage has nothing here to pass on
}

std::optional<uint32_t> Graph::picture(std::string_view m, Cpu &c) {
    if (!film())
        return kENoInterface;
    const ProgramMovie &movie = *film()->movie;
    const uint32_t value = c.arg(1);
    if (m == "get_AvgTimePerFrame") {
        putDouble(c, value, movie.frameMs() / 1000);
    } else if (m == "get_BitRate" || m == "get_BitErrorRate") {
        put32(c, value, 0);
    } else if (m == "get_VideoWidth") {
        put32(c, value, uint32_t(movie.width()));
    } else if (m == "get_VideoHeight") {
        put32(c, value, uint32_t(movie.height()));
    } else if (m == "GetVideoSize" || m == "GetPreferredAspectRatio") {
        put32(c, value, uint32_t(movie.width()));
        put32(c, c.arg(2), uint32_t(movie.height()));
    } else if (m == "GetVideoPaletteEntries") {
        put32(c, c.arg(3), 0);
        return kNoPalette;
    } else if (m == "GetCurrentImage") {
        return currentImage(c);
    } else if (m == "IsUsingDefaultSource") {
        return _source ? kSFalse : kSOk;
    } else if (m == "IsUsingDefaultDestination") {
        return _destination ? kSFalse : kSOk;
    } else {
        // The rectangles, whole or a part of one.
        const bool ofSource = m.find("Source") != std::string_view::npos;
        std::optional<Area> &chosen = ofSource ? _source : _destination;
        Area area = ofSource ? sourceArea() : destination();
        if (m.substr(0, 10) == "SetDefault") {
            chosen.reset();
            draw();
            return kSOk;
        }
        if (m.substr(0, 3) == "Get") {
            put32(c, c.arg(1), uint32_t(area.left));
            put32(c, c.arg(2), uint32_t(area.top));
            put32(c, c.arg(3), uint32_t(area.width));
            put32(c, c.arg(4), uint32_t(area.height));
            return kSOk;
        }
        if (m.substr(0, 4) == "get_") {
            put32(c, value, uint32_t(*side(area, m)));
            return kSOk;
        }
        if (m.substr(0, 3) == "Set")
            area = {int32_t(c.arg(1)), int32_t(c.arg(2)), int32_t(c.arg(3)), int32_t(c.arg(4))};
        else
            *side(area, m) = int32_t(value);
        const bool outside = area.left < 0 || area.top < 0 || area.width > movie.width() - area.left ||
                             area.height > movie.height() - area.top;
        if (area.width <= 0 || area.height <= 0 || (ofSource && outside))
            return kEInvalidArg;
        chosen = area;
        draw();
    }
    return kSOk;
}

uint32_t Graph::currentImage(Cpu &c) const {
    constexpr uint32_t kHeader = 40; // a BITMAPINFOHEADER
    ProgramMovie &movie = *film()->movie;
    const auto width = uint32_t(movie.width());
    const auto height = uint32_t(movie.height());
    const uint32_t pitch = (width * 3 + 3) & ~3u;
    const uint32_t needed = kHeader + pitch * height;
    const uint32_t size = c.arg(1);
    const uint32_t to = c.arg(2);
    if (!c.valid(size, 4))
        return kEPointer;
    if (!to) {
        c.write32(size, needed);
        return kSOk;
    }
    if (_state != kPaused)
        return kNotPaused;
    if (c.read32(size) < needed || !c.valid(to, needed))
        return kEOutOfMemory;
    movie.show(frame());
    std::memset(c.memory().data() + to, 0, needed);
    c.write32(to, kHeader);
    c.write32(to + 4, width);
    c.write32(to + 8, height); // its rows go up from the bottom one
    c.write16(to + 12, 1);
    c.write16(to + 14, 24);
    c.write32(to + 20, pitch * height);
    const Surface &from = movie.picture();
    for (uint32_t y = 0; y < height; ++y) {
        const uint8_t *row = from.row(int(height - 1 - y));
        uint8_t *out = c.memory().data() + to + kHeader + size_t(y) * pitch;
        for (uint32_t x = 0; x < width; ++x)
            for (uint32_t i = 0; i < 3; ++i)
                out[3 * x + i] = row[4 * x + 2 - i];
    }
    return kSOk;
}

} // namespace reluva::x86::dshow
