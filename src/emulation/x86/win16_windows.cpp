// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The windows there are, their order, and what of each is in sight.

#include "emulation/x86/win16_block.h"

#include "common/text.h"

#include <algorithm>
#include <utility>

namespace reluva::x86 {

using namespace win16;

namespace {

constexpr uint16_t kFirstWindow = 0x2004;
constexpr uint16_t kLastWindow = 0x3ffc;
constexpr uint16_t kOwnContext = 0x20; // CS_OWNDC
constexpr int kUseDefault = -0x8000;   // CW_USEDEFAULT
constexpr uint32_t kDrawnStays = 60;   // milliseconds: just over a tick of the PC's clock
// ShowWindow's.
constexpr uint16_t kShowHide = 0;
constexpr uint16_t kShowNormal = 1;
constexpr uint16_t kShowMinimized = 2;
constexpr uint16_t kShowMaximized = 3;
constexpr uint16_t kShowNoActivate = 4;
constexpr uint16_t kShowMinimize = 6;
constexpr uint16_t kShowMinNoActive = 7;
constexpr uint16_t kShowNoActivateNow = 8;
constexpr uint16_t kShowRestore = 9;

} // namespace

Win16User::Window *Win16User::find(uint16_t handle) {
    const auto found = _windows.find(handle);
    return found == _windows.end() ? nullptr : found->second.get();
}

const Win16User::Window *Win16User::find(uint16_t handle) const {
    const auto found = _windows.find(handle);
    return found == _windows.end() ? nullptr : found->second.get();
}

uint16_t Win16User::topLevel(uint16_t handle) const {
    const Window *w = find(handle);
    while (w && w->style & kChild && w->parent != kDesktop)
        w = find(w->parent);
    return w ? w->handle : 0;
}

bool Win16User::isVisible(uint16_t handle) const {
    const Window *w = find(handle);
    while (w && w->handle != kDesktop) {
        if (!(w->style & kVisible))
            return false;
        const Window *parent = find(w->parent);
        if (parent && parent->style & kMinimized)
            return false;
        w = parent;
    }
    return w;
}

bool Win16User::isWithin(uint16_t handle, uint16_t ancestor) const {
    while (const Window *w = find(handle)) {
        if (handle == ancestor)
            return true;
        handle = w->parent;
    }
    return false;
}

// Classes.

std::shared_ptr<Win16User::Class> Win16User::findClass(const std::string &name) const {
    const auto found = _classes.find(text::toUpper(name));
    return found == _classes.end() ? nullptr : found->second;
}

// WNDCLASS: a style, the procedure, bytes to add to the class and to each
// window, the instance, icon, cursor, background, and the menu's and class's names.
uint16_t Win16User::registerClass(FarPointer from) {
    auto c = std::make_shared<Class>();
    c->style = _cpu.read16(from);
    c->procedure = _cpu.read32(from + 2);
    c->extra.resize(_cpu.read16(from + 6));
    c->windowExtra = _cpu.read16(from + 8);
    c->instance = _cpu.read16(from + 10);
    c->icon = _cpu.read16(from + 12);
    c->cursor = _cpu.read16(from + 14);
    c->background = _cpu.read16(from + 16);
    c->name = nameAt(_cpu.read32(from + 22));
    if (const FarPointer menu = _cpu.read32(from + 18))
        c->menu = menu >> 16 ? _cpu.string(menu) : '#' + std::to_string(menu);
    if (c->name.empty() || findClass(c->name))
        return 0;
    const uint16_t atom = atomOf(c->name);
    _classes[text::toUpper(c->name)] = std::move(c);
    return atom;
}

// Into a WNDCLASS; its names are the program's to know.
bool Win16User::describeClass(const std::string &name, FarPointer to) const {
    const auto c = findClass(name);
    if (!c)
        return false;
    _cpu.write16(to, c->style);
    _cpu.write32(to + 2, c->procedure);
    _cpu.write16(to + 6, uint16_t(c->extra.size()));
    uint32_t at = to + 8;
    for (const uint16_t v : {c->windowExtra, c->instance, c->icon, c->cursor, c->background}) {
        _cpu.write16(at, v);
        at += 2;
    }
    _cpu.write32(to + 18, 0);
    return true;
}

void Win16User::addNativeClass(const char *name, uint16_t style, uint16_t cursor, uint16_t background,
                               uint32_t (Win16User::*procedure)(uint16_t, uint16_t, uint16_t, uint32_t)) {
    auto c = std::make_shared<Class>();
    c->name = name;
    c->style = style;
    c->cursor = cursor;
    c->background = background;
    c->procedure = _cpu.addNative(std::string(name) + "'s window procedure", [this, procedure](Cpu16 &cpu) {
        const uint32_t result = (this->*procedure)(cpu.arg16(8), cpu.arg16(6), cpu.arg16(4), cpu.arg32(0));
        cpu.set16(Cpu16::AX, uint16_t(result));
        cpu.set16(Cpu16::DX, uint16_t(result >> 16));
        return uint16_t(10);
    });
    _classes[name] = std::move(c);
}

// Creating and destroying.

uint16_t Win16User::createWindow(const Creation &how) {
    const auto type = findClass(how.className);
    const bool child = how.style & kChild;
    const Window *parent = find(child ? how.parent : kDesktop);
    if (!type || !parent)
        return 0;
    uint16_t handle = kFirstWindow;
    while (_windows.contains(handle))
        handle += 4;
    if (handle > kLastWindow)
        return 0;

    Window &w = *_windows.emplace(handle, std::make_unique<Window>()).first->second;
    w.handle = handle;
    w.type = type;
    w.parent = parent->handle;
    w.owner = child ? 0 : topLevel(how.parent);
    w.style = how.style & ~(kVisible | kMinimized | kMaximized);
    if (!child)
        w.style |= kClipSiblings;
    if (!child && !(how.style & kPopup))
        w.style |= kCaption; // WS_OVERLAPPED always has one
    w.extended = how.extended;
    w.instance = how.instance;
    w.menu = how.menu;
    w.procedure = type->procedure;
    w.extra.resize(type->windowExtra);
    if (!child && !how.menu && !type->menu.empty()) {
        Block name(_process, uint32_t(type->menu.size() + 1));
        copyString(_cpu, name.at(), uint32_t(type->menu.size() + 1), type->menu);
        w.menu = loadMenu(type->instance, name.at());
    }
    if (!type->windowExtra && type->name == "SCROLLBAR")
        w.scrollBars[0].most = 0;

    const Surface &screen = _gdi.screen();
    int x = how.x;
    int y = how.y;
    Point size(how.width, how.height);
    if (x == kUseDefault)
        x = y = 0;
    if (size.x == kUseDefault)
        size = Point(screen.w * 3 / 4, screen.h * 3 / 4);
    if (w.style & kThickFrame || hasCaption(w)) {
        Point most;
        Point position;
        Point least;
        Point greatest;
        minMaxInfo(w, most, position, least, greatest);
        if (!find(handle))
            return 0;
        if (w.style & kThickFrame && !child)
            size = Point(std::max(size.x, least.x), std::max(size.y, least.y));
    }
    x += parent->client.left;
    y += parent->client.top;
    w.frame = Rect(x, y, x + std::max(size.x, 0), y + std::max(size.y, 0));
    w.client = w.frame;
    w.normal = w.frame;
    // In front of the others, but a new child goes behind them.
    std::vector<uint16_t> &siblings = find(w.parent)->children;
    if (child)
        siblings.push_back(handle);
    else
        siblings.insert(siblings.begin(), handle);
    _gdi.layoutChanged();

    // CREATESTRUCT, whose strings are copied if the program didn't give them.
    constexpr uint32_t kBytes = 34;
    const std::string strings = how.text + '\0' + how.className + '\0';
    uint32_t created = 1;
    {
        Block block(_process, kBytes + uint32_t(strings.size()));
        if (uint8_t *at = _cpu.at(block.at(kBytes), uint32_t(strings.size())))
            std::ranges::copy(strings, at);
        const FarPointer s = block.at();
        _cpu.write32(s, how.parameter);
        _cpu.write16(s + 4, how.instance);
        _cpu.write16(s + 6, how.menu);
        _cpu.write16(s + 8, how.parent);
        _cpu.write16(s + 10, uint16_t(size.y));
        _cpu.write16(s + 12, uint16_t(size.x));
        _cpu.write16(s + 14, uint16_t(y - parent->client.top));
        _cpu.write16(s + 16, uint16_t(x - parent->client.left));
        _cpu.write32(s + 18, how.style);
        _cpu.write32(s + 22, how.textAt ? how.textAt : block.at(kBytes));
        _cpu.write32(s + 26, how.classAt ? how.classAt : block.at(uint16_t(kBytes + how.text.size() + 1)));
        _cpu.write32(s + 30, how.extended);
        if (isHooked(kHookCreation)) {        // which may give it another procedure, or refuse it
            constexpr int kCreatesWindow = 3; // HCBT_CREATEWND
            constexpr uint32_t kCreateSize = 6;
            Block about(_process, kCreateSize);
            _cpu.write32(about.at(), s);
            _cpu.write16(about.at(4), child ? kBack : kFront);
            created = !callHooks(kHookCreation, kCreatesWindow, handle, about.at());
        }
        created = created && find(handle) ? send(handle, kNcCreate, 0, s) : 0;
        if (created && find(handle)) {
            find(handle)->client = clientOf(*find(handle), find(handle)->frame);
            _gdi.layoutChanged();
            if (signedWord(send(handle, kCreate, 0, s)) == -1)
                created = 0;
        }
    }
    if (!created || !find(handle)) {
        destroyWindow(handle);
        return 0;
    }
    const Rect client = w.client;
    send(handle, kSize, 0, wordPair(client.width(), client.height()));
    const Window *now = find(handle);
    if (!now)
        return 0;
    const Window *above = find(now->parent);
    send(handle, kMove, 0,
         wordPair(client.left - (child ? above->client.left : 0), client.top - (child ? above->client.top : 0)));
    if (child && find(handle) && !(how.extended & kNoParentNotifyEx))
        send(how.parent, kParentNotify, kCreate, wordPair(handle, how.menu));
    if (how.style & kMaximized && find(handle))
        resizeTo(handle, kMaximized);
    else if (how.style & kMinimized && find(handle))
        resizeTo(handle, kMinimized);
    if (how.style & kVisible && find(handle))
        showWindow(handle, child ? kShowNoActivateNow : kShowNormal);
    return find(handle) ? handle : 0;
}

bool Win16User::destroyWindow(uint16_t handle) {
    Window *w = find(handle);
    if (!w || handle == kDesktop || w->destroying)
        return false;
    w->destroying = true;
    if (w->style & kChild && !(w->extended & kNoParentNotifyEx))
        send(w->parent, kParentNotify, kDestroy, wordPair(handle, w->menu));
    std::vector<uint16_t> owned;
    for (const auto &[other, window] : _windows)
        if (window->owner == handle)
            owned.push_back(other);
    for (const uint16_t other : owned)
        destroyWindow(other);
    if (find(handle))
        showWindow(handle, kShowHide);

    if (_active == handle) {
        _active = 0;
        uint16_t next = 0;
        for (const uint16_t other : desktop().children)
            if (other != handle && isVisible(other) && !(find(other)->style & kDisabled)) {
                next = other;
                break;
            }
        if (next)
            activate(next, false);
    }
    // Parents are told before their children, and gone after them.
    const std::function<void(uint16_t)> remove = [&](uint16_t which) {
        send(which, kDestroy, 0, 0);
        const Window *it = find(which);
        for (const uint16_t c : it ? it->children : std::vector<uint16_t>())
            remove(c);
        send(which, kNcDestroy, 0, 0);
        const auto found = _windows.find(which);
        if (found == _windows.end())
            return;
        const Window &gone = *found->second;
        if (Window *parent = find(gone.parent))
            std::erase(parent->children, which);
        if (gone.context)
            _gdi.deleteContext(gone.context);
        if (gone.menu && !(gone.style & kChild))
            destroyMenu(gone.menu);
        destroyMenu(gone.systemMenu);
        std::erase_if(_timers, [&](const Timer &t) { return t.window == which; });
        std::erase_if(_posted, [&](const Message &m) { return m.window == which; });
        std::erase_if(_ready, [&](const Ready &r) { return r.message.window == which; });
        for (uint16_t *holder : {&_focus, &_capture, &_active})
            if (*holder == which)
                *holder = 0;
        _windows.erase(found);
    };
    remove(handle);
    _gdi.layoutChanged();
    return true;
}

// Showing, moving and ordering.

bool Win16User::showWindow(uint16_t handle, uint16_t how) {
    Window *w = find(handle);
    if (!w || handle == kDesktop)
        return false;
    const bool before = w->style & kVisible;
    if (how == kShowHide) {
        if (before) {
            send(handle, kShowWindow, 0, 0);
            setPosition(handle, 0, {}, kNoSize | kNoMove | kNoOrder | kNoActivate | kHide);
            if (_active == handle && find(handle) && !find(handle)->destroying)
                for (const uint16_t other : std::vector<uint16_t>(desktop().children))
                    if (isVisible(other)) {
                        activate(other, false);
                        break;
                    }
            if (isWithin(_focus, handle))
                setFocus(0);
        }
        return before;
    }
    if (!before)
        send(handle, kShowWindow, 1, 0);
    if (!find(handle))
        return before;
    const bool activates = how != kShowNoActivate && how != kShowNoActivateNow && how != kShowMinNoActive &&
                           how != kShowMinimize && !(w->style & kChild);
    switch (how) {
    case kShowMinimized:
    case kShowMinimize:
    case kShowMinNoActive:
        resizeTo(handle, kMinimized);
        break;
    case kShowMaximized:
        resizeTo(handle, kMaximized);
        break;
    case kShowNormal:
    case kShowNoActivate:
    case kShowRestore:
        resizeTo(handle, 0);
        break;
    default:
        break;
    }
    if (find(handle))
        setPosition(handle, 0, {},
                    uint16_t(kNoSize | kNoMove | kShow | (activates ? 0 : kNoActivate) | (activates ? 0 : kNoOrder)));
    return before;
}

// Gives whether it was disabled. One that's disabled hears of no input.
bool Win16User::enableWindow(uint16_t handle, bool enable) {
    Window *w = find(handle);
    const bool before = w && w->style & kDisabled;
    if (!w || before != enable)
        return before;
    w->style ^= kDisabled;
    if (!enable && isWithin(_focus, handle))
        setFocus(0);
    send(handle, kEnable, enable, 0);
    return before;
}

// WM_GETMINMAXINFO: five points, of which the program may change all but the
// first: the maximized size and place, and the least and most by dragging.
void Win16User::minMaxInfo(Window &w, Point &size, Point &position, Point &least, Point &most) {
    const Window *parent = find(w.parent);
    const int border = borderOf(w);
    size = Point(parent->client.width() + 2 * border, parent->client.height() + 2 * border);
    position = Point(-border, -border);
    least = Point(kSmallestWidth, kSmallestHeight);
    most = size;
    Block block(_process, 20);
    uint32_t offset = 4;
    for (const Point p : {size, position, least, most}) {
        writePoint16(_cpu, block.at() + offset, p);
        offset += 4;
    }
    send(w.handle, kGetMinMaxInfo, 0, block.at());
    size = readPoint16(_cpu, block.at(4));
    position = readPoint16(_cpu, block.at(8));
    least = readPoint16(_cpu, block.at(12));
    most = readPoint16(_cpu, block.at(16));
}

// To kMinimized, kMaximized, or neither.
void Win16User::resizeTo(uint16_t handle, uint32_t state) {
    Window *w = find(handle);
    const uint32_t before = w->style & (kMinimized | kMaximized);
    if (before == state)
        return;
    if (before & kMinimized && !send(handle, kQueryOpen, 0, 0))
        return;
    w = find(handle);
    if (!w)
        return;
    if (!before)
        w->normal = w->frame;
    const Rect parent = find(w->parent)->client;
    Rect to = w->normal;
    if (state == kMaximized) {
        Point size;
        Point position;
        Point least;
        Point most;
        minMaxInfo(*w, size, position, least, most);
        to = Rect(position.x, position.y, position.x + size.x, position.y + size.y);
        to.translate(parent.left, parent.top);
    } else if (state == kMinimized) {
        constexpr int kBox = kIconSize + 4;
        to = Rect(parent.left + kBox / 2, parent.bottom - 2 * kBox, parent.left + kBox * 3 / 2, parent.bottom - kBox);
    }
    w = find(handle);
    if (!w)
        return;
    w->style = (w->style & ~(kMinimized | kMaximized)) | state;
    to.translate(-parent.left, -parent.top);
    setPosition(handle, 0, to, kNoOrder | kNoActivate | kFrameChanged);
}

// What of a part of a window (on the screen) is in sight, its children's
// parts included.
Area Win16User::areaOf(const Window &w, const Rect &part) const {
    Area area(part);
    area.clip(Rect(0, 0, _gdi.screen().w, _gdi.screen().h));
    const Window *at = &w;
    while (at->handle != kDesktop) {
        const Window *parent = find(at->parent);
        if (!parent || !(at->style & kVisible) || parent->style & kMinimized)
            return {};
        area.clip(parent->client);
        if (at->style & kClipSiblings)
            for (const uint16_t sibling : parent->children) {
                if (sibling == at->handle)
                    break;
                if (const Window *s = find(sibling); s && s->style & kVisible)
                    area.subtract(s->frame);
            }
        at = parent;
    }
    return area;
}

// Its children go with it.
void Win16User::moveFrame(Window &w, const Rect &frame, const Rect &client) {
    const int dx = client.left - w.client.left;
    const int dy = client.top - w.client.top;
    w.frame = frame;
    w.client = client;
    const std::function<void(const Window &)> shift = [&](const Window &parent) {
        for (const uint16_t c : parent.children) {
            Window *child = find(c);
            child->frame.translate(dx, dy);
            child->client.translate(dx, dy);
            child->normal.translate(dx, dy);
            child->update.translate(dx, dy);
            shift(*child);
        }
    };
    if (dx || dy)
        shift(w);
}

bool Win16User::setPosition(uint16_t handle, uint16_t after, Rect place, uint16_t flags) {
    Window *w = find(handle);
    if (!w || handle == kDesktop)
        return false;
    const Point origin(find(w->parent)->client.left, find(w->parent)->client.top);
    Rect to = w->frame;
    to.translate(-origin.x, -origin.y);
    if (!(flags & kNoMove))
        to = Rect(place.left, place.top, place.left + to.width(), place.top + to.height());
    if (!(flags & kNoSize))
        to = Rect(to.left, to.top, to.left + std::max(place.width(), 0), to.top + std::max(place.height(), 0));

    // WINDOWPOS: the window, the one before it, its place and size, the flags.
    Block block(_process, 14);
    const FarPointer s = block.at();
    const auto write = [&] {
        uint32_t at = 0;
        for (const int v : {int(handle), int(after), to.left, to.top, to.width(), to.height(), int(flags)}) {
            _cpu.write16(s + at, uint16_t(v));
            at += 2;
        }
    };
    write();
    send(handle, kWindowPosChanging, 0, s);
    w = find(handle);
    if (!w)
        return false;
    after = _cpu.read16(s + 2);
    flags = _cpu.read16(s + 12);
    to.left = signedWord(_cpu.read16(s + 4));
    to.top = signedWord(_cpu.read16(s + 6));
    to.right = to.left + signedWord(_cpu.read16(s + 8));
    to.bottom = to.top + signedWord(_cpu.read16(s + 10));

    const Area before = areaOf(*w, w->frame);
    const bool shown = flags & kShow && !(w->style & kVisible);
    const bool hidden = flags & kHide && w->style & kVisible;
    if (shown)
        w->style |= kVisible;
    if (hidden)
        w->style &= ~kVisible;
    Window &parent = *find(w->parent);
    if (!(flags & kNoOrder)) {
        std::vector<uint16_t> &order = parent.children;
        std::erase(order, handle);
        auto place16 = order.begin();
        if (after == kBack)
            place16 = order.end();
        else if (after != kFront && signedWord(after) > 0)
            if (const auto found = std::ranges::find(order, after); found != order.end())
                place16 = found + 1;
        order.insert(place16, handle);
        // What a window owns stays in front of it.
        std::vector<uint16_t> owned;
        for (const uint16_t other : order)
            if (find(other)->owner == handle)
                owned.push_back(other);
        for (const uint16_t other : owned)
            std::erase(order, other);
        order.insert(std::ranges::find(order, handle), owned.begin(), owned.end());
    }
    Rect frame = to;
    frame.translate(origin.x, origin.y);
    const Rect oldClient = w->client;
    const Rect oldFrame = w->frame;
    Rect client = oldClient;
    if (!(frame == oldFrame) || flags & kFrameChanged)
        client = clientOf(*w, frame);
    w = find(handle);
    if (!w)
        return false;
    const bool redone = !(frame == oldFrame) || !(client == oldClient) || flags & kFrameChanged;
    moveFrame(*w, frame, client);
    _gdi.layoutChanged();

    // What came into sight, of it and of the others.
    const Area now = areaOf(*w, w->frame);
    if (!(flags & kNoRedraw)) {
        Area fresh = now;
        if (redone)
            w->update = Area();
        else
            fresh.subtract(before);
        const uint16_t above = w->parent;
        Area uncovered = before;
        uncovered.subtract(now);
        expose(above, uncovered);
        expose(handle, fresh);
        paintExposed(above);
    }
    if (w = find(handle); w && !(flags & (kNoActivate | kHide)) && w->style & kVisible) {
        if (w->style & kChild)
            send(handle, kChildActivate, 0, 0);
        else
            activate(handle, false);
    }
    w = find(handle);
    if (!w)
        return false;
    to = w->frame;
    to.translate(-origin.x, -origin.y);
    // Whether anything changed is for WM_WINDOWPOSCHANGED's default to look at.
    if (oldFrame.width() == frame.width() && oldFrame.height() == frame.height() &&
        client.width() == oldClient.width() && client.height() == oldClient.height())
        flags |= kNoSize;
    else
        flags &= uint16_t(~kNoSize);
    if (client.left == oldClient.left && client.top == oldClient.top)
        flags |= kNoMove;
    else
        flags &= uint16_t(~kNoMove);
    write();
    send(handle, kWindowPosChanged, 0, s);
    if (redone || shown || hidden)
        if (w = find(handle); w && find(w->parent)->documents)
            fitDocuments(w->parent);
    return true;
}

void Win16User::bringToTop(uint16_t handle) {
    if (const Window *w = find(handle); w && w->handle != kDesktop)
        setPosition(handle, kFront, {}, kNoMove | kNoSize);
}

// The deepest window there that isn't hidden or disabled.
uint16_t Win16User::windowFrom(Point p) const {
    uint16_t at = kDesktop;
    for (bool deeper = true; deeper;) {
        deeper = false;
        const Window *w = find(at);
        if (w->style & kMinimized || !w->client.contains(p))
            break;
        for (const uint16_t child : w->children) {
            const Window *c = find(child);
            if (c->style & kVisible && !(c->style & kDisabled) && c->frame.contains(p)) {
                at = child;
                deeper = true;
                break;
            }
        }
    }
    return at;
}

// Painting.

// Has a part of the screen drawn again in a window and all that's in it.
void Win16User::expose(uint16_t handle, const Area &area) {
    Window *w = find(handle);
    if (!w || area.isEmpty())
        return;
    Area part = areaOf(*w, w->frame);
    part.clip(area);
    if (part.isEmpty())
        return;
    Area edge = part;
    edge.subtract(w->client);
    if (!edge.isEmpty() || w->style & kMinimized)
        w->frameDirty = true;
    Area inside = part;
    inside.clip(w->client);
    for (const uint16_t child : w->children)
        expose(child, inside);
    if (w->style & kClipChildren)
        for (const uint16_t child : w->children)
            if (find(child)->style & kVisible)
                inside.subtract(find(child)->frame);
    if (!inside.isEmpty()) {
        w->update.add(inside);
        w->erase = true;
    }
}

// Draws the frames and backgrounds that expose() asked for, at once, as
// Windows does; the rest waits for WM_PAINT.
void Win16User::paintExposed(uint16_t handle) {
    Window *w = find(handle);
    if (!w || !(w->style & kVisible) || _ending)
        return;
    if (std::exchange(w->frameDirty, false) && handle != kDesktop)
        send(handle, kNcPaint, 1, 0);
    w = find(handle);
    if (!w)
        return;
    if (handle == kDesktop) {
        if (const uint16_t dc = w->update.isEmpty() ? 0 : contextFor(handle, false)) {
            Win16Gdi::DeviceContext &c = *_gdi.context(dc);
            c.visible.clip(w->update);
            _gdi.fill(c, w->client, color(kColorDesktop));
            _gdi.deleteContext(dc);
        }
        w->update = Area();
        w->erase = false;
    } else if (w->erase && !w->update.isEmpty()) {
        if (const uint16_t dc = contextFor(handle, false)) {
            Win16Gdi::DeviceContext &c = *_gdi.context(dc);
            const auto limit = std::exchange(c.limit, w->update);
            locate(c);
            const bool erased = send(handle, kEraseBackground, dc, 0);
            if (Win16Gdi::DeviceContext *still = _gdi.context(dc)) {
                still->limit = limit;
                locate(*still);
            }
            releaseContext(dc);
            if (Window *after = find(handle); after && erased)
                after->erase = false;
        }
    }
    w = find(handle);
    // From the back, so that those in front end up over them.
    std::vector<uint16_t> children = w ? w->children : std::vector<uint16_t>();
    std::ranges::reverse(children);
    for (const uint16_t child : children)
        paintExposed(child);
}

// A part of the screen within a window's client area.
void Win16User::invalidate(uint16_t handle, const Area &area, bool erase, bool withChildren) {
    Window *w = find(handle);
    if (!w)
        return;
    Area part = areaOf(*w, w->client);
    part.clip(area);
    if (part.isEmpty())
        return;
    if (w->style & kClipChildren) {
        for (const uint16_t child : w->children)
            if (find(child)->style & kVisible)
                part.subtract(find(child)->frame);
    } else if (withChildren) {
        for (const uint16_t child : w->children)
            expose(child, part);
    }
    if (part.isEmpty())
        return;
    w->update.add(part);
    w->erase |= erase;
}

// The program asks for a paint: what it has just drawn shows for a moment
// before that. SimFarm draws its airplane and at once has the place painted
// again: it was seen because a PC took its time.
void Win16User::invalidateLater(uint16_t handle, const Area &area, bool erase) {
    Window *w = find(handle);
    if (w && w->update.isEmpty() && w->drawnAt)
        w->keptTo = *w->drawnAt + kDrawnStays;
    invalidate(handle, area, erase);
}

void Win16User::validate(uint16_t handle, const Area &area) {
    if (Window *w = find(handle)) {
        w->update.subtract(area);
        if (w->update.isEmpty()) {
            w->erase = false;
            w->keptTo.reset();
        }
    }
}

void Win16User::updateWindow(uint16_t handle) {
    const Window *w = find(handle);
    if (w && !w->update.isEmpty() && isVisible(handle))
        send(handle, kPaint, 0, 0);
    w = find(handle);
    if (w && !(w->style & kClipChildren))
        for (const uint16_t child : std::vector<uint16_t>(w->children))
            updateWindow(child);
}

// RedrawWindow, for a part of the screen.
void Win16User::redrawWindow(uint16_t handle, const Area &area, uint16_t flags) {
    constexpr uint16_t kInvalidate = 0x001;
    constexpr uint16_t kErase = 0x004;
    constexpr uint16_t kValidate = 0x008;
    constexpr uint16_t kNoChildren = 0x040;
    constexpr uint16_t kAllChildren = 0x080;
    constexpr uint16_t kUpdateNow = 0x100;
    constexpr uint16_t kEraseNow = 0x200;
    constexpr uint16_t kFrame = 0x400;
    const std::function<void(uint16_t)> mark = [&](uint16_t which) {
        const Window *w = find(which);
        if (!w)
            return;
        if (flags & kInvalidate) {
            invalidate(which, area, flags & kErase, !(flags & kNoChildren));
            Area edge = areaOf(*w, w->frame);
            edge.subtract(w->client);
            if (flags & kFrame && edge.intersects(area.bounds()))
                find(which)->frameDirty = true;
        } else if (flags & kValidate) {
            validate(which, area);
        }
        if (flags & kNoChildren || (w->style & kClipChildren && !(flags & kAllChildren)))
            return;
        for (const uint16_t child : w->children)
            mark(child);
    };
    mark(handle);
    if (flags & (kEraseNow | kUpdateNow))
        paintExposed(handle);
    const std::function<void(uint16_t)> update = [&](uint16_t which) {
        updateWindow(which);
        if (const Window *w = find(which); w && flags & kAllChildren)
            for (const uint16_t child : std::vector<uint16_t>(w->children))
                update(child);
    };
    if (flags & kUpdateNow)
        update(handle);
}

// The first window with something to paint: parents before what's in them.
uint16_t Win16User::firstToPaint(uint16_t under) const {
    const Window *w = find(under);
    if (!w || !(w->style & kVisible))
        return 0;
    if (under != kDesktop && !w->update.isEmpty() && (!w->keptTo || int32_t(now() - *w->keptTo) >= 0))
        return under;
    if (w->style & kMinimized)
        return 0;
    for (const uint16_t child : w->children)
        if (const uint16_t found = firstToPaint(child))
            return found;
    return 0;
}

uint16_t Win16User::contextFor(uint16_t handle, bool whole) {
    Window *w = find(handle);
    if (!w)
        return 0;
    if (w->context && !whole)
        return w->context;
    const uint16_t dc = _gdi.createContext();
    if (Win16Gdi::DeviceContext *c = _gdi.context(dc)) {
        c->window = handle;
        c->wholeWindow = whole;
        locate(*c);
        if (!whole && w->type->style & kOwnContext)
            w->context = dc;
    }
    return dc;
}

void Win16User::locate(Win16Gdi::DeviceContext &dc) {
    const Window *w = find(dc.window);
    if (!w) {
        dc.visible = Area();
        return;
    }
    const bool whole = dc.wholeWindow || w->style & kMinimized;
    const Rect part = whole ? w->frame : w->client;
    dc.origin = Point(part.left, part.top);
    dc.visible = areaOf(*w, part);
    if (!whole && w->style & kClipChildren)
        for (const uint16_t child : w->children)
            if (find(child)->style & kVisible)
                dc.visible.subtract(find(child)->frame);
    if (dc.limit)
        dc.visible.clip(*dc.limit);
}

void Win16User::releaseContext(uint16_t dc) {
    const Win16Gdi::DeviceContext *c = _gdi.context(dc);
    const Window *w = c ? find(c->window) : nullptr;
    if (c && (!w || w->context != dc))
        _gdi.deleteContext(dc);
}

// PAINTSTRUCT: the context, whether to erase, and the rectangle to paint;
// what Windows keeps for itself holds nothing.
uint16_t Win16User::beginPaint(uint16_t handle, FarPointer out) {
    constexpr uint32_t kBytes = 32;
    if (!find(handle))
        return 0;
    if (std::exchange(find(handle)->frameDirty, false))
        send(handle, kNcPaint, 1, 0);
    const uint16_t dc = contextFor(handle, false);
    Win16Gdi::DeviceContext *c = _gdi.context(dc);
    if (!c)
        return 0;
    Window *w = find(handle);
    c->limit = w->update;
    locate(*c);
    if (std::exchange(w->erase, false))
        w->erase = !send(handle, kEraseBackground, dc, 0);
    w = find(handle);
    c = _gdi.context(dc);
    if (!w || !c)
        return 0;
    Rect part = c->visible.bounds();
    part.translate(-c->origin.x, -c->origin.y);
    if (uint8_t *s = _cpu.at(out, kBytes))
        std::fill_n(s, kBytes, uint8_t(0));
    _cpu.write16(out, dc);
    _cpu.write16(out + 2, std::exchange(w->erase, false));
    writeRect16(_cpu, out + 4, part);
    w->update = Area();
    w->drawnAt.reset();
    w->keptTo.reset();
    return dc;
}

void Win16User::endPaint(FarPointer from) {
    const uint16_t dc = _cpu.read16(from);
    if (Win16Gdi::DeviceContext *c = _gdi.context(dc)) {
        c->limit.reset();
        locate(*c);
        releaseContext(dc);
    }
}

void Win16User::scrollWindow(uint16_t handle, int dx, int dy, const Rect *part, const Rect *clip) {
    Window *w = find(handle);
    if (!w)
        return;
    const Point origin(w->client.left, w->client.top);
    Area area = areaOf(*w, w->client);
    if (w->style & kClipChildren)
        for (const uint16_t child : w->children)
            if (find(child)->style & kVisible)
                area.subtract(find(child)->frame);
    for (const Rect *limit : {part, clip})
        if (limit) {
            Rect r = *limit;
            r.translate(origin.x, origin.y);
            area.clip(r);
        }
    // What can be copied: pixels in sight that go where they're in sight.
    Area to = area;
    to.translate(dx, dy);
    to.clip(area);
    Area stale = w->update; // still to be painted, so copied as such
    stale.clip(area);
    stale.translate(dx, dy);
    stale.clip(area);
    Area from = to;
    from.translate(-dx, -dy);
    _gdi.scroll(from, dx, dy);
    Area bare = area;
    bare.subtract(to);
    bare.add(stale);
    if (!part)
        for (const uint16_t child : std::vector<uint16_t>(w->children))
            if (Window *c = find(child)) {
                Rect frame = c->frame;
                Rect client = c->client;
                frame.translate(dx, dy);
                client.translate(dx, dy);
                moveFrame(*c, frame, client);
                _gdi.layoutChanged();
            }
    invalidate(handle, bare, true);
}

void Win16User::colorsChanged(uint16_t window) {
    for (const uint16_t handle : std::vector<uint16_t>(desktop().children))
        if (find(handle))
            send(handle, kPaletteChanged, window, 0);
}

} // namespace reluva::x86
