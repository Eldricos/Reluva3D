// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A window's frame: its border, caption and scroll bars, drawn and used;
// and what Windows does with the messages a program leaves to it.

#include "emulation/x86/win16_block.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace reluva::x86 {

using namespace win16;

namespace {

// Scroll messages' codes, which stand for the bar's parts as well (SB_).
enum ScrollPart {
    kLineUp,
    kLineDown,
    kPageUp,
    kPageDown,
    kThumbPosition,
    kThumbTrack,
    kEndScroll = 8,
};
constexpr int kRepeatDelay = 250; // milliseconds a part is held before it repeats, and between
constexpr int kRepeatEvery = 50;

enum Direction { kPointsUp, kPointsDown, kPointsLeft, kPointsRight };

} // namespace

// Where its parts are, on the screen.

int Win16User::borderOf(const Window &w) {
    if (w.style & kMinimized)
        return 0;
    if (w.style & kThickFrame || w.extended & kModalFrameEx)
        return kFrameSize;
    if ((w.style & kCaption) == kDialogFrame)
        return kFrameSize;
    return w.style & kBorder ? 1 : 0;
}

bool Win16User::hasCaption(const Window &w) {
    return (w.style & kCaption) == kCaption && !(w.style & kMinimized);
}

// A bar with nothing to scroll isn't there.
bool Win16User::hasScrollBar(const Window &w, int bar) const {
    const ScrollBar &b = w.scrollBars[size_t(bar)];
    return w.style & (bar ? kVScrollBar : kHScrollBar) && b.most > b.least && !(w.style & kMinimized);
}

Rect Win16User::captionOf(const Window &w) const {
    if (!hasCaption(w))
        return {};
    const int border = borderOf(w);
    return {w.frame.left + border, w.frame.top + border, w.frame.right - border,
            w.frame.top + border + kCaptionHeight - 1};
}

Rect Win16User::menuBarOf(const Window &w) const {
    if (w.style & (kChild | kMinimized) || !w.menu)
        return {};
    const int border = borderOf(w);
    const int top = hasCaption(w) ? captionOf(w).bottom : w.frame.top + border;
    // As tall as it was when the client area was last worked out.
    return {w.frame.left + border, top, w.frame.right - border, std::max(top, w.client.top)};
}

Rect Win16User::clientOf(const Window &w, const Rect &frame) {
    // WM_NCCALCSIZE: the program may give another.
    Block block(_process, 32);
    writeRect16(_cpu, block.at(), frame);
    send(w.handle, kNcCalcSize, 0, block.at());
    Rect r = readRect16(_cpu, block.at());
    r.right = std::max(r.right, r.left);
    r.bottom = std::max(r.bottom, r.top);
    return r;
}

Rect Win16User::scrollBarOf(const Window &w, int bar) const {
    const Rect &c = w.client;
    if (!hasScrollBar(w, bar))
        return {};
    // Its line is also the frame's beside it, or the other bar's.
    const int shared = borderOf(w) ? 1 : 0;
    const int end = shared || hasScrollBar(w, 1 - bar) ? 1 : 0;
    return bar ? Rect(c.right, c.top - shared, c.right + kScrollBarSize, c.bottom + end)
               : Rect(c.left - shared, c.bottom, c.right + end, c.bottom + kScrollBarSize);
}

Rect Win16User::captionButton(const Window &w, int hit) const {
    const Rect c = captionOf(w);
    if (hit == kHitSystemMenu)
        return w.style & kSystemMenu ? Rect(c.left, c.top, c.left + kCaptionButton, c.bottom) : Rect();
    int right = c.right;
    if (w.style & kMaximizeBox) {
        if (hit == kHitMaximize)
            return {right - kCaptionButton, c.top, right, c.bottom};
        right -= kCaptionButton;
    }
    if (hit == kHitMinimize && w.style & kMinimizeBox)
        return {right - kCaptionButton, c.top, right, c.bottom};
    return {};
}

int Win16User::hitTest(const Window &w, Point p) const {
    if (!w.frame.contains(p))
        return kHitNowhere;
    if (w.style & kMinimized)
        return kHitCaption;
    if (w.client.contains(p))
        return kHitClient;
    for (const int button : {kHitSystemMenu, kHitMinimize, kHitMaximize})
        if (captionButton(w, button).contains(p))
            return button;
    if (captionOf(w).contains(p))
        return kHitCaption;
    if (menuBarOf(w).contains(p))
        return kHitMenu;
    if (scrollBarOf(w, 0).contains(p))
        return kHitHScroll;
    if (scrollBarOf(w, 1).contains(p))
        return kHitVScroll;
    if (!(w.style & kThickFrame) || w.style & kMaximized)
        return kHitBorder;
    // A corner is as long as a caption's button.
    constexpr int kCorner = kFrameSize + kCaptionButton;
    const bool left = p.x < w.frame.left + kCorner;
    const bool right = p.x >= w.frame.right - kCorner;
    if (p.y < w.frame.top + kFrameSize || p.y >= w.frame.bottom - kFrameSize) {
        const int middle = p.y < w.frame.top + kFrameSize ? kHitTop : kHitBottom;
        return middle + (left ? 1 : right ? 2 : 0);
    }
    if (p.x >= w.frame.left + kFrameSize && p.x < w.frame.right - kFrameSize)
        return kHitBorder;
    const int side = p.x < w.frame.left + kFrameSize ? kHitLeft : kHitRight;
    if (p.y < w.frame.top + kCorner)
        return side == kHitLeft ? kHitTopLeft : kHitTopRight;
    if (p.y >= w.frame.bottom - kCorner)
        return side == kHitLeft ? kHitBottomLeft : kHitBottomRight;
    return side;
}

// Drawing them. Contexts here are of the whole window.

// A raised button's edges, or a pressed one's.
void Win16User::drawEdge(Win16Gdi::DeviceContext &dc, const Rect &r, bool pressed) {
    _gdi.fill(dc, r, color(kColorButtonFace));
    const uint32_t light = color(kColorButtonHighlight);
    const uint32_t dark = color(kColorButtonShadow);
    if (pressed) {
        _gdi.fill(dc, Rect(r.left, r.top, r.right, r.top + 1), dark);
        _gdi.fill(dc, Rect(r.left, r.top, r.left + 1, r.bottom), dark);
        return;
    }
    for (int i = 0; i < 2; ++i) {
        _gdi.fill(dc, Rect(r.left + i, r.bottom - 1 - i, r.right, r.bottom - i), dark);
        _gdi.fill(dc, Rect(r.right - 1 - i, r.top + i, r.right - i, r.bottom), dark);
    }
    _gdi.fill(dc, Rect(r.left, r.top, r.right - 1, r.top + 1), light);
    _gdi.fill(dc, Rect(r.left, r.top, r.left + 1, r.bottom - 1), light);
}

// A head of four rows, and for a scroll bar's a shaft of three.
void Win16User::drawArrow(Win16Gdi::DeviceContext &dc, const Rect &r, int direction, uint32_t color, bool shaft) {
    constexpr int kHead = 4;
    const int rows = shaft ? kHead + 3 : kHead;
    const int x = (r.left + r.right) / 2;
    const int y = (r.top + r.bottom) / 2;
    for (int i = 0; i < rows; ++i) { // from its point
        const int along = direction == kPointsUp || direction == kPointsLeft ? i - rows / 2 : (rows - 1) / 2 - i;
        const int half = i < kHead ? i : 1;
        if (direction == kPointsUp || direction == kPointsDown)
            _gdi.fill(dc, Rect(x - half, y + along, x + half + 1, y + along + 1), color);
        else
            _gdi.fill(dc, Rect(x + along, y - half, x + along + 1, y + half + 1), color);
    }
}

// The box within a bar, from the bar's own corner; empty if there's no room for it.
Rect Win16User::scrollBox(const Rect &r, bool down, const ScrollBar &bar) {
    const int length = down ? r.height() : r.width();
    const int room = length - 3 * kScrollBarSize;
    if (room < 0 || bar.most <= bar.least)
        return {};
    const int at = bar.dragged >= 0 ? std::min(bar.dragged, room)
                                    : int(int64_t(room) * (bar.position - bar.least) / (bar.most - bar.least));
    const int start = kScrollBarSize + at;
    return down ? Rect(0, start, r.width(), start + kScrollBarSize)
                : Rect(start, 0, start + kScrollBarSize, r.height());
}

void Win16User::drawScrollBar(Win16Gdi::DeviceContext &dc, const Rect &r, bool down, const ScrollBar &bar,
                              bool enabled) {
    const int length = down ? r.height() : r.width();
    const int arrow = std::min(kScrollBarSize, length / 2);
    _gdi.fill(dc, r, color(kColorScrollBar));
    _gdi.frame(dc, r, color(kColorWindowFrame));
    const Rect first =
        down ? Rect(r.left, r.top, r.right, r.top + arrow) : Rect(r.left, r.top, r.left + arrow, r.bottom);
    const Rect last =
        down ? Rect(r.left, r.bottom - arrow, r.right, r.bottom) : Rect(r.right - arrow, r.top, r.right, r.bottom);
    const auto button = [&](const Rect &at, bool pressed) {
        _gdi.frame(dc, at, color(kColorWindowFrame));
        drawEdge(dc, Rect(at.left + 1, at.top + 1, at.right - 1, at.bottom - 1), pressed);
    };
    const uint32_t ink = color(enabled ? kColorButtonText : kColorGrayText);
    button(first, bar.pressed == kLineUp);
    drawArrow(dc, first, down ? kPointsUp : kPointsLeft, ink, true);
    button(last, bar.pressed == kLineDown);
    drawArrow(dc, last, down ? kPointsDown : kPointsRight, ink, true);
    Rect box = scrollBox(r, down, bar);
    if (enabled && !box.isEmpty()) {
        box.translate(r.left, r.top);
        button(box, false);
    }
}

void Win16User::drawCaption(Win16Gdi::DeviceContext &dc, const Window &w) {
    Rect c = captionOf(w);
    c.translate(-w.frame.left, -w.frame.top);
    _gdi.fill(dc, Rect(c.left, c.top, c.right, c.bottom - 1),
              color(w.active ? kColorActiveCaption : kColorInactiveCaption));
    _gdi.fill(dc, Rect(c.left, c.bottom - 1, c.right, c.bottom), color(kColorWindowFrame));
    int left = c.left;
    int right = c.right;
    for (const int which : {kHitSystemMenu, kHitMinimize, kHitMaximize}) {
        Rect b = captionButton(w, which);
        if (b.isEmpty())
            continue;
        b.translate(-w.frame.left, -w.frame.top);
        const uint32_t line = color(kColorWindowFrame);
        if (which == kHitSystemMenu) {
            left = b.right;
            _gdi.fill(dc, Rect(b.left, b.top, b.right - 1, b.bottom - 1), color(kColorButtonFace));
            _gdi.fill(dc, Rect(b.right - 1, b.top, b.right, b.bottom), line);
            const int y = (b.top + b.bottom) / 2 - 2;
            _gdi.fill(dc, Rect(b.left + 4, y + 1, b.right - 4, y + 4), color(kColorButtonShadow));
            _gdi.fill(dc, Rect(b.left + 3, y, b.right - 5, y + 3), color(kColorButtonHighlight));
            _gdi.frame(dc, Rect(b.left + 3, y, b.right - 5, y + 3), line);
            continue;
        }
        right = std::min(right, b.left);
        _gdi.fill(dc, Rect(b.left, b.top, b.left + 1, b.bottom), line);
        drawEdge(dc, Rect(b.left + 1, b.top, b.right, b.bottom - 1), false);
        const uint32_t ink = color(kColorButtonText);
        if (which == kHitMinimize) {
            drawArrow(dc, b, kPointsDown, ink);
        } else if (w.style & kMaximized) { // back to its size: both ways
            drawArrow(dc, Rect(b.left, b.top - 3, b.right, b.bottom - 3), kPointsUp, ink);
            drawArrow(dc, Rect(b.left, b.top + 3, b.right, b.bottom + 3), kPointsDown, ink);
        } else {
            drawArrow(dc, b, kPointsUp, ink);
        }
    }
    std::string text = captionText(w);
    const Point size = _gdi.measure(dc, text);
    const int x = std::max(left + 2, (c.left + c.right - size.x) / 2);
    while (!text.empty() && x + _gdi.measure(dc, text).x > right)
        text.pop_back();
    _gdi.text(dc, x, c.top + (c.height() - 1 - size.y) / 2, text,
              color(w.active ? kColorCaptionText : kColorInactiveCaptionText));
}

void Win16User::paintFrame(uint16_t window) {
    Window *w = find(window);
    if (!w || !isVisible(window))
        return;
    const uint16_t handle = contextFor(window, true);
    Win16Gdi::DeviceContext *dc = _gdi.context(handle);
    if (!dc)
        return;
    const Rect all(0, 0, w->frame.width(), w->frame.height());
    if (w->style & kMinimized) {
        _gdi.fill(*dc, all, color(kColorDesktop));
        if (const auto icon = _pictures.find(w->type->icon); icon != _pictures.end())
            _gdi.picture(*dc, 2, 2, icon->second.picture.w, icon->second.picture.h, icon->second.picture.rgba);
        _gdi.deleteContext(handle);
        return;
    }
    const int border = borderOf(*w);
    if (border == 1) {
        _gdi.frame(*dc, all, color(kColorWindowFrame));
    } else if (border) {
        // A line around it, its colour, and a line inside.
        const bool dialog = !(w->style & kThickFrame);
        const uint32_t fill = color(dialog      ? (w->active ? kColorActiveCaption : kColorInactiveCaption)
                                    : w->active ? kColorActiveBorder
                                                : kColorInactiveBorder);
        for (int i = 0; i < border; ++i)
            _gdi.frame(*dc, Rect(i, i, all.right - i, all.bottom - i),
                       i == 0 || i == border - 1 ? color(kColorWindowFrame) : fill);
        if (!dialog) { // a line across it where each corner ends, in line with the caption's
            constexpr int kCorner = kFrameSize + kCaptionButton;
            const uint32_t line = color(kColorWindowFrame);
            for (const int x : {kCorner, all.right - 1 - kCorner}) {
                _gdi.fill(*dc, Rect(x, 0, x + 1, border), line);
                _gdi.fill(*dc, Rect(x, all.bottom - border, x + 1, all.bottom), line);
            }
            for (const int y : {kCorner, all.bottom - 1 - kCorner}) {
                _gdi.fill(*dc, Rect(0, y, border, y + 1), line);
                _gdi.fill(*dc, Rect(all.right - border, y, all.right, y + 1), line);
            }
        }
    }
    if (hasCaption(*w))
        drawCaption(*dc, *w);
    if (!menuBarOf(*w).isEmpty())
        drawMenuBar(*dc, *w);
    for (const int bar : {0, 1})
        if (Rect r = scrollBarOf(*w, bar); !r.isEmpty()) {
            r.translate(-w->frame.left, -w->frame.top);
            drawScrollBar(*dc, r, bar == 1, w->scrollBars[size_t(bar)], true);
        }
    if (hasScrollBar(*w, 0) && hasScrollBar(*w, 1)) { // the corner between them
        const int size = kScrollBarSize - (border ? 1 : 0);
        Rect corner(w->client.right + 1, w->client.bottom + 1, w->client.right + size, w->client.bottom + size);
        corner.translate(-w->frame.left, -w->frame.top);
        _gdi.fill(*dc, corner, color(kColorScrollBar));
    }
    _gdi.deleteContext(handle);
}

// Using them.

void Win16User::redrawScrollBar(uint16_t window, int bar) {
    const Window *w = find(window);
    if (!w || !isVisible(window))
        return;
    if (w->type->name == "SCROLLBAR") {
        redraw(window);
        updateWindow(window);
        return;
    }
    Rect r = scrollBarOf(*w, bar);
    if (r.isEmpty())
        return;
    r.translate(-w->frame.left, -w->frame.top);
    const uint16_t handle = contextFor(window, true);
    if (Win16Gdi::DeviceContext *dc = _gdi.context(handle))
        drawScrollBar(*dc, r, bar == 1, w->scrollBars[size_t(bar)], true);
    _gdi.deleteContext(handle);
}

void Win16User::setScroll(uint16_t window, int bar, std::optional<std::array<int, 2>> range,
                          std::optional<int> position, bool redraw) {
    Window *w = find(window);
    if (!w)
        return;
    ScrollBar &b = w->scrollBars[size_t(bar)];
    const bool control = w->type->name == "SCROLLBAR";
    const bool before = hasScrollBar(*w, bar);
    if (range) {
        b.least = (*range)[0];
        b.most = std::max((*range)[0], (*range)[1]);
    }
    b.position = std::clamp(position.value_or(b.position), b.least, b.most);
    // With nothing to scroll, a window's bar goes, and its room with it.
    if (!control && hasScrollBar(*w, bar) != before)
        setPosition(window, 0, {}, kNoMove | kNoSize | kNoOrder | kNoActivate | kFrameChanged);
    else if (redraw)
        redrawScrollBar(window, bar);
}

int Win16User::scrollPart(const Rect &r, bool down, const ScrollBar &bar, Point p) {
    if (!r.contains(p))
        return -1;
    const int length = down ? r.height() : r.width();
    const int at = down ? p.y - r.top : p.x - r.left;
    const int arrow = std::min(kScrollBarSize, length / 2);
    if (at < arrow)
        return kLineUp;
    if (at >= length - arrow)
        return kLineDown;
    const Rect box = scrollBox(r, down, bar);
    if (box.isEmpty())
        return -1;
    if (at < (down ? box.top : box.left))
        return kPageUp;
    return at >= (down ? box.bottom : box.right) ? kPageDown : kThumbPosition;
}

// The button is held on a bar: its part repeats while the mouse is on it, or
// the box follows the mouse. A window's own, or a SCROLLBAR (bar 2: across, 3: down).
void Win16User::trackScrollBar(uint16_t window, int bar, Point p) {
    const bool control = bar >= 2;
    const bool down = bar & 1;
    const size_t index = control ? 0 : size_t(bar);
    const uint16_t to = control ? find(window)->parent : window;
    const uint32_t from = control ? uint32_t(window) << 16 : 0;
    const auto place = [&] { return control ? find(window)->client : scrollBarOf(*find(window), bar); };
    const auto tell = [&](int code, int position) {
        send(to, down ? kVScroll : kHScroll, uint16_t(code), from | uint16_t(position));
        return find(window) != nullptr;
    };
    const int part = scrollPart(place(), down, find(window)->scrollBars[index], p);
    if (part < 0)
        return;
    setCapture(window);
    const Rect box = scrollBox(place(), down, find(window)->scrollBars[index]);
    const int grip = down ? p.y - place().top - box.top : p.x - place().left - box.left;
    const bool dragging = part == kThumbPosition;
    int position = find(window)->scrollBars[index].position;
    if (!dragging) {
        find(window)->scrollBars[index].pressed = part;
        redrawScrollBar(window, int(index));
        if (!tell(part, 0))
            return;
    }
    // A timer of its own makes it repeat, as messages are given out meanwhile.
    constexpr uint16_t kRepeatTimer = 0xfff8;
    uint32_t next = now() + kRepeatDelay;
    if (!dragging)
        _timers.push_back({0, kRepeatTimer, 1, next, 0});
    bool over = true;
    // Also until the program, looking for input itself, has had the release.
    while (!_ending && find(window) && _keys[kKeyLeftButton] & 0x80) {
        idle(false);
        if (!_input.empty()) {
            const Input i = _input.front();
            _input.pop_front();
            takeKeyState(i);
            _pointer = i.at;
            if (i.message == kLeftUp)
                break;
            if (i.message != kMouseMove)
                continue;
            over = scrollPart(place(), down, find(window)->scrollBars[index], i.at) == part;
            if (!dragging)
                continue;
            ScrollBar &b = find(window)->scrollBars[index];
            const int room = (down ? place().height() : place().width()) - 3 * kScrollBarSize;
            const int at = (down ? i.at.y - place().top : i.at.x - place().left) - grip - kScrollBarSize;
            b.dragged = std::clamp(at, 0, std::max(room, 0));
            position = room > 0 ? b.least + int((int64_t(b.dragged) * (b.most - b.least) + room / 2) / room) : b.least;
            redrawScrollBar(window, int(index));
            if (!tell(kThumbTrack, position))
                break;
            continue;
        }
        if (!dragging && over && int32_t(now() - next) >= 0) {
            next = now() + kRepeatEvery;
            if (!tell(part, 0))
                break;
        }
        Message m;
        if (nextMessage(m, 0, 0, 0, true)) {
            if (m.window || m.word != kRepeatTimer)
                dispatch(m);
        } else {
            idle(true);
        }
    }
    killTimer(0, kRepeatTimer);
    if (_capture == window)
        setCapture(0);
    if (Window *w = find(window)) {
        w->scrollBars[index].dragged = -1;
        w->scrollBars[index].pressed = -1;
        redrawScrollBar(window, int(index));
        if (!dragging || tell(kThumbPosition, position))
            tell(kEndScroll, 0);
    }
}

// The window follows the mouse until the button is let go, or Esc puts it back.
void Win16User::dragWindow(uint16_t window, uint16_t hit, Point from) {
    Window *w = find(window);
    if (!w || w->style & kMaximized)
        return;
    const Rect start = w->frame;
    Point size;
    Point position;
    Point least;
    Point most;
    minMaxInfo(*w, size, position, least, most);
    setCapture(window);
    Input i;
    while (nextInput(i, true) && find(window) && i.message != kLeftUp) {
        Rect to = start;
        const int dx = i.at.x - from.x;
        const int dy = i.at.y - from.y;
        const bool escaped = i.message == kKeyDown && i.key == kKeyEscape;
        if (!escaped && i.message != kMouseMove)
            continue;
        if (escaped) {
        } else if (hit == kHitCaption) {
            to.translate(dx, dy);
        } else {
            const bool left = hit == kHitLeft || hit == kHitTopLeft || hit == kHitBottomLeft;
            const bool right = hit == kHitRight || hit == kHitTopRight || hit == kHitBottomRight;
            const bool top = hit >= kHitTop && hit <= kHitTopRight;
            const bool bottom = hit >= kHitBottom && hit <= kHitBottomRight;
            if (left)
                to.left = std::clamp(to.left + dx, to.right - std::max(most.x, least.x), to.right - least.x);
            if (right)
                to.right = std::clamp(to.right + dx, to.left + least.x, to.left + std::max(most.x, least.x));
            if (top)
                to.top = std::clamp(to.top + dy, to.bottom - std::max(most.y, least.y), to.bottom - least.y);
            if (bottom)
                to.bottom = std::clamp(to.bottom + dy, to.top + least.y, to.top + std::max(most.y, least.y));
        }
        const Rect parent = find(find(window)->parent)->client;
        to.translate(-parent.left, -parent.top);
        setPosition(window, 0, to, kNoOrder | kNoActivate);
        if (escaped)
            break;
    }
    if (_capture == window)
        setCapture(0);
}

// A caption's button is held; it does what it's for if it's let go on it.
void Win16User::trackButton(uint16_t window, uint16_t hit) {
    setCapture(window);
    Input i;
    while (nextInput(i, true) && find(window) && i.message != kLeftUp) {}
    if (_capture == window)
        setCapture(0);
    const Window *w = find(window);
    if (_ending || !w || !captionButton(*w, hit).contains(i.at))
        return;
    const uint16_t command = hit == kHitMinimize     ? kCommandMinimize
                             : w->style & kMaximized ? kCommandRestore
                                                     : kCommandMaximize;
    send(window, kSysCommand, command, wordPair(i.at.x, i.at.y));
}

void Win16User::frameMouseDown(uint16_t window, uint16_t hit, uint32_t at) {
    const Point p(signedWord(at), signedWord(at >> 16));
    switch (hit) {
    case kHitSystemMenu:
    case kHitMenu:
        send(window, kSysCommand, uint16_t(kCommandMouseMenu + hit), at);
        break;
    case kHitHScroll:
        send(window, kSysCommand, uint16_t(kCommandHScroll + hit), at);
        break;
    case kHitVScroll:
        send(window, kSysCommand, uint16_t(kCommandVScroll + hit), at);
        break;
    case kHitMinimize:
    case kHitMaximize:
        trackButton(window, hit);
        break;
    case kHitCaption:
        if (const Window *w = find(window)) {
            if (w->style & kChild)
                bringToTop(window);
            else
                activate(window, true);
            send(window, kSysCommand, uint16_t(kCommandMove + hit), at);
        }
        break;
    default:
        if (hit >= kHitLeft && hit <= kHitBottomRight)
            dragWindow(window, hit, p);
        break;
    }
}

uint32_t Win16User::systemCommand(uint16_t window, uint16_t command, uint32_t at) {
    const Point p(signedWord(at), signedWord(at >> 16));
    const uint16_t hit = command & 0xf;
    switch (command & 0xfff0) {
    case kCommandMove:
    case kCommandSize:
        // From the menu there's no button held to follow.
        if (hit && _keys[kKeyLeftButton] & 0x80)
            dragWindow(window, hit, p);
        break;
    case kCommandMinimize:
        showWindow(window, 6);
        break;
    case kCommandMaximize:
        showWindow(window, 3);
        break;
    case kCommandRestore:
        showWindow(window, 9);
        break;
    case kCommandClose:
        send(window, kClose, 0, 0);
        break;
    case kCommandHScroll:
        trackScrollBar(window, 0, p);
        break;
    case kCommandVScroll:
        trackScrollBar(window, 1, p);
        break;
    case kCommandMouseMenu: {
        const Window *w = find(window);
        if (hit == kHitSystemMenu && w) {
            const Rect button = captionButton(*w, kHitSystemMenu);
            trackMenu(window, systemMenuOf(window), Point(button.left, button.bottom), -1, false);
        } else if (w) {
            trackMenu(window, 0, p, -1, false);
        }
        break;
    }
    case kCommandKeyMenu:
        keyMenu(window, uint8_t(at));
        break;
    default:
        break;
    }
    return 0;
}

// DefWindowProc.
uint32_t Win16User::defaultProcedure(uint16_t window, uint16_t message, uint16_t word, uint32_t data) {
    Window *w = find(window);
    if (!w)
        return 0;
    switch (message) {
    case kNcCreate:
        w->text = _cpu.string(_cpu.read32(data + 22)); // CREATESTRUCT's name
        return 1;
    case kNcCalcSize: {
        Rect r = readRect16(_cpu, data);
        const int border = borderOf(*w);
        r = Rect(r.left + border, r.top + border, r.right - border, r.bottom - border);
        if (hasCaption(*w))
            r.top += kCaptionHeight - 1;
        if (!(w->style & (kChild | kMinimized)) && w->menu)
            r.top += menuBarHeight(*w, r.width());
        const int barSize = kScrollBarSize - (border ? 1 : 0); // the frame has one of its lines
        if (hasScrollBar(*w, 0))
            r.bottom -= barSize;
        if (hasScrollBar(*w, 1))
            r.right -= barSize;
        writeRect16(_cpu, data, r);
        return 0;
    }
    case kNcPaint:
        paintFrame(window);
        return 0;
    case kNcActivate:
        w->active = word;
        paintFrame(window);
        return 1;
    case kNcHitTest:
        return uint16_t(hitTest(*w, Point(signedWord(data), signedWord(data >> 16))));
    case kNcLeftDown:
        frameMouseDown(window, word, data);
        return 0;
    case kNcLeftDouble:
        if (word == kHitSystemMenu)
            post(window, kSysCommand, kCommandClose, data);
        else if (word == kHitCaption && w->style & (kMinimized | kMaximized))
            post(window, kSysCommand, kCommandRestore, data);
        else if (word == kHitCaption && w->style & kMaximizeBox)
            post(window, kSysCommand, kCommandMaximize, data);
        else
            frameMouseDown(window, word, data);
        return 0;
    case kSysCommand:
        return systemCommand(window, word, data);
    case kEraseBackground:
    case 0x27: { // WM_ICONERASEBKGND
        const uint16_t background = w->type->background;
        Win16Gdi::DeviceContext *dc = _gdi.context(word);
        if (!background || !dc)
            return 0;
        const Rect all(0, 0, w->client.width(), w->client.height());
        if (background <= kSystemColors)
            _gdi.fill(*dc, all, color(background - 1));
        else
            _gdi.fillWithBrush(*dc, all, background);
        return 1;
    }
    case kPaint: {
        Block block(_process, 32);
        beginPaint(window, block.at());
        endPaint(block.at());
        return 0;
    }
    case kClose:
        destroyWindow(window);
        return 0;
    case kQueryOpen:
    case kQueryEndSession:
        return 1;
    case kSetText:
        w->text = _cpu.string(data);
        if (isVisible(window) && hasCaption(*w))
            send(window, kNcPaint, 1, 0);
        return 1;
    case kGetText: {
        if (!word)
            return 0;
        const size_t length = std::min<size_t>(w->text.size(), word - 1u);
        uint8_t *to = _cpu.at(data, uint32_t(length + 1));
        if (!to)
            return 0;
        std::copy_n(w->text.begin(), length, to);
        to[length] = 0;
        return uint32_t(length);
    }
    case kGetTextLength:
        return uint32_t(w->text.size());
    case kSetCursor: {
        const int hit = signedWord(data);
        // Parents may have one for all that's in them.
        if (w->style & kChild && send(w->parent, kSetCursor, word, data))
            return 1;
        constexpr uint16_t kArrow = 0x7f00;
        const Window *over = find(word);
        if (hit == kHitClient && over) {
            if (over->type->cursor)
                setCursor(over->type->cursor);
        } else {
            constexpr uint16_t kSlanted = 0x7f82; // IDC_SIZENWSE, and those after it
            switch (hit) {
            case kHitTopLeft:
            case kHitBottomRight:
                setCursor(kSlanted);
                break;
            case kHitTopRight:
            case kHitBottomLeft:
                setCursor(kSlanted + 1);
                break;
            case kHitLeft:
            case kHitRight:
                setCursor(kSlanted + 2);
                break;
            case kHitTop:
            case kHitBottom:
                setCursor(kSlanted + 3);
                break;
            default:
                setCursor(kArrow);
                break;
            }
        }
        return 0;
    }
    case kMouseActivate:
        if (w->style & kChild)
            if (const uint32_t answer = send(w->parent, kMouseActivate, word, data))
                return answer;
        return 1;
    case kActivate:
        if (word && !(w->style & kMinimized))
            setFocus(isWithin(w->lastFocus, window) ? w->lastFocus : window);
        return 0;
    case kWindowPosChanged: {
        const uint16_t flags = _cpu.read16(data + 12);
        const Window *parent = find(w->parent);
        const Point origin = w->style & kChild ? Point(parent->client.left, parent->client.top) : Point();
        const Rect client = w->client;
        const uint16_t how = w->style & kMinimized ? 1 : w->style & kMaximized ? 2 : 0;
        if (!(flags & kNoMove))
            send(window, win16::kMove, 0, wordPair(client.left - origin.x, client.top - origin.y));
        if (!(flags & kNoSize))
            send(window, win16::kSize, how, wordPair(client.width(), client.height()));
        return 0;
    }
    case kControlColor: {
        constexpr int kStatic = 6; // CTLCOLOR_STATIC, and the rest but scroll bars
        constexpr int kScroll = 5;
        const int kind = int(data >> 16);
        if (Win16Gdi::DeviceContext *dc = _gdi.context(word)) {
            dc->state.textColor = color(kColorWindowText);
            dc->state.backColor = color(kColorWindow);
        }
        return kind == kScroll || kind > kStatic ? 0 : Win16Gdi::stock(0);
    }
    case kSysKeyDown:
        if (word == kKeyF4 && data & 1u << 29) {
            post(topLevel(window), kSysCommand, kCommandClose, 0);
        } else if (word == kKeyF10) {
            _altAlone = true;
        }
        return 0;
    case kSysKeyUp:
        if ((word == kKeyAlt || word == kKeyF10) && std::exchange(_altAlone, false))
            send(topLevel(window), kSysCommand, kCommandKeyMenu, 0);
        return 0;
    case kSysCharacter:
        if (word != kKeyEnter && word != kKeyTab && word != kKeyEscape)
            send(topLevel(window), kSysCommand, kCommandKeyMenu, word);
        return 0;
    default:
        return 0;
    }
}

} // namespace reluva::x86
