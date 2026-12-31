// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Menus: what's in them, how they look, and choosing from them.

#include "emulation/x86/win16_block.h"

#include "common/bytes.h"

#include <algorithm>
#include <cctype>
#include <utility>

namespace reluva::x86 {

using namespace win16;

namespace {

constexpr uint16_t kFirstMenu = 0x7000;
constexpr uint16_t kLastMenu = 0x7ff0;
constexpr const char *kPopupClass = "#32768";
constexpr int kBarPadding = 8;  // either side of a word in the bar
constexpr int kCheckWidth = 16; // left of a popup's words
constexpr int kRightPadding = 16;
constexpr int kTabGap = 16;
constexpr int kSeparatorHeight = 8;

} // namespace

Win16User::Menu *Win16User::findMenu(uint16_t handle) {
    const auto found = _menus.find(handle);
    return found == _menus.end() ? nullptr : &found->second;
}

uint16_t Win16User::addMenu(Menu m) {
    uint16_t handle = kFirstMenu;
    while (_menus.contains(handle))
        handle += 4;
    if (handle > kLastMenu)
        return 0;
    _menus.emplace(handle, std::move(m));
    return handle;
}

// A menu's items from a resource, each flags, a number unless it's a
// submenu, and its words, and after those the submenu's; up to the one with
// the flag for the last. False if they aren't all there.
bool Win16User::readMenu(Menu &out, std::span<const uint8_t> data, size_t &at) {
    constexpr uint16_t kLast = 0x80;
    for (bool last = false; !last;) {
        if (at + 2 > data.size())
            return false;
        const uint16_t flags = readLE16(&data[at]);
        at += 2;
        last = flags & kLast;
        MenuItem item;
        item.flags = uint16_t(flags & ~kLast);
        if (!(flags & kSubmenu)) {
            if (at + 2 > data.size())
                return false;
            item.id = readLE16(&data[at]);
            at += 2;
        }
        const auto end = std::find(data.begin() + ptrdiff_t(at), data.end(), uint8_t(0));
        if (end == data.end())
            return false;
        item.text.assign(data.begin() + ptrdiff_t(at), end);
        at = size_t(end - data.begin()) + 1;
        if (flags & kSubmenu) {
            Menu under;
            if (!readMenu(under, data, at))
                return false;
            item.id = addMenu(std::move(under));
        } else if (item.text.empty() && !item.id) {
            item.flags |= kSeparator;
        }
        out.items.push_back(std::move(item));
    }
    return true;
}

// A resource: a version, a number of bytes to pass over, and the items.
uint16_t Win16User::loadMenu(uint16_t instance, FarPointer name) {
    constexpr uint16_t kMenuResource = 4;
    constexpr size_t kHeader = 4;
    const std::vector<uint8_t> data = _process.resource(instance, kMenuResource, name);
    if (data.size() < kHeader)
        return 0;
    size_t at = kHeader + readLE16(&data[2]);
    Menu m;
    return readMenu(m, data, at) ? addMenu(std::move(m)) : uint16_t(0);
}

void Win16User::destroyMenu(uint16_t handle) {
    const auto found = _menus.find(handle);
    if (found == _menus.end())
        return;
    const Menu gone = std::move(found->second);
    _menus.erase(found);
    for (const MenuItem &item : gone.items)
        if (item.flags & kSubmenu)
            destroyMenu(item.id);
}

// By its place, or by its number in the menu or any under it.
Win16User::MenuItem *Win16User::findItem(uint16_t menu, uint16_t item, uint16_t flags, Menu **owner) {
    Menu *m = findMenu(menu);
    if (!m)
        return nullptr;
    if (owner)
        *owner = m;
    if (flags & kByPosition)
        return item < m->items.size() ? &m->items[item] : nullptr;
    for (MenuItem &i : m->items) {
        if (i.flags & kSubmenu) {
            if (MenuItem *found = findItem(i.id, item, flags, owner))
                return found;
        } else if (i.id == item && !(i.flags & kSeparator)) {
            if (owner)
                *owner = m;
            return &i;
        }
    }
    return nullptr;
}

Win16User::MenuItem Win16User::itemFrom(uint16_t flags, uint16_t id, FarPointer content) const {
    MenuItem item;
    item.flags = uint16_t(flags & ~(kByPosition | kHighlighted));
    item.id = id;
    if (flags & (kBitmap | kOwnerDrawn))
        _cpu.abort("Menu items drawn from bitmaps, or by the program, aren't supported");
    else if (!content && !(flags & kSubmenu))
        item.flags |= kSeparator;
    else if (!(flags & kSeparator))
        item.text = _cpu.string(content);
    return item;
}

void Win16User::provideMenus() {
    for (const auto &[ordinal, name] : {std::pair(uint16_t(151), "CreateMenu"), {uint16_t(415), "CreatePopupMenu"}})
        provide(ordinal, name, {}, [this](const Arguments &) { return addMenu({}); });
    provide(152, "DestroyMenu", {2}, [this](const Arguments &a) -> uint32_t {
        const bool there = findMenu(a.word(0));
        destroyMenu(a.word(0));
        return there;
    });
    provide(150, "LoadMenu", {2, 4}, [this](const Arguments &a) { return loadMenu(a.word(0), a.dword(1)); });
    provide(411, "AppendMenu", {2, 2, 2, 4}, [this](const Arguments &a) -> uint32_t {
        Menu *m = findMenu(a.word(0));
        if (!m)
            return 0;
        m->items.push_back(itemFrom(a.word(1), a.word(2), a.dword(3)));
        return 1;
    });
    provide(410, "InsertMenu", {2, 2, 2, 2, 4}, [this](const Arguments &a) -> uint32_t {
        Menu *m = findMenu(a.word(0));
        if (!m)
            return 0;
        const MenuItem *before = findItem(a.word(0), a.word(1), a.word(2), &m);
        const auto at = before ? m->items.begin() + (before - m->items.data()) : m->items.end();
        m->items.insert(at, itemFrom(a.word(2), a.word(3), a.dword(4)));
        return 1;
    });
    provide(414, "ModifyMenu", {2, 2, 2, 2, 4}, [this](const Arguments &a) -> uint32_t {
        MenuItem *item = findItem(a.word(0), a.word(1), a.word(2));
        if (!item)
            return 0;
        if (item->flags & kSubmenu && item->id != a.word(3))
            destroyMenu(item->id);
        *item = itemFrom(a.word(2), a.word(3), a.dword(4));
        return 1;
    });
    // RemoveMenu leaves the item's submenu, which is the program's again.
    const auto remove = [this](const Arguments &a, bool destroys) -> uint32_t {
        Menu *m = nullptr;
        const MenuItem *item = findItem(a.word(0), a.word(1), a.word(2), &m);
        if (!item)
            return 0;
        const uint16_t under = item->flags & kSubmenu ? item->id : uint16_t(0);
        m->items.erase(m->items.begin() + (item - m->items.data()));
        if (destroys)
            destroyMenu(under);
        return 1;
    };
    provide(412, "RemoveMenu", {2, 2, 2}, [remove](const Arguments &a) { return remove(a, false); });
    provide(413, "DeleteMenu", {2, 2, 2}, [remove](const Arguments &a) { return remove(a, true); });
    // Setters of some of an item's flags, which give those there were.
    const auto setter = [this](uint16_t ordinal, const char *name, uint16_t bits) {
        provide(ordinal, name, {2, 2, 2}, [this, bits](const Arguments &a) -> uint32_t {
            MenuItem *item = findItem(a.word(0), a.word(1), a.word(2));
            if (!item)
                return uint32_t(-1);
            const uint16_t before = item->flags & bits;
            item->flags = uint16_t((item->flags & ~bits) | (a.word(2) & bits));
            return before;
        });
    };
    setter(154, "CheckMenuItem", kChecked);
    setter(155, "EnableMenuItem", kGrayed | kItemDisabled);
    provide(263, "GetMenuItemCount", {2}, [this](const Arguments &a) -> uint32_t {
        const Menu *m = findMenu(a.word(0));
        return m ? uint32_t(m->items.size()) : 0xffff;
    });
    const auto itemOf = [this](const Arguments &a) { return findItem(a.word(0), a.word(1), kByPosition); };
    provide(159, "GetSubMenu", {2, 2}, [itemOf](const Arguments &a) -> uint32_t {
        const MenuItem *item = itemOf(a);
        return item && item->flags & kSubmenu ? item->id : 0;
    });
    provide(264, "GetMenuItemID", {2, 2}, [itemOf](const Arguments &a) -> uint32_t {
        const MenuItem *item = itemOf(a);
        return !item || item->flags & kSubmenu ? 0xffff : item->id;
    });
    provide(157, "GetMenu", {2}, [this](const Arguments &a) -> uint32_t {
        const Window *w = find(a.word(0));
        return w ? w->menu : 0;
    });
    provide(160, "DrawMenuBar", {2}, [this](const Arguments &a) -> uint32_t {
        setPosition(a.word(0), 0, {}, kNoMove | kNoSize | kNoOrder | kNoActivate | kFrameChanged);
        return 0;
    });
    provide(156, "GetSystemMenu", {2, 2}, [this](const Arguments &a) -> uint32_t {
        Window *w = find(a.word(0));
        if (!w)
            return 0;
        if (!a.word(1))
            return systemMenuOf(a.word(0));
        destroyMenu(std::exchange(w->systemMenu, uint16_t(0)));
        return 0;
    });
    provide(158, "SetMenu", {2, 2}, [this](const Arguments &a) -> uint32_t {
        Window *w = find(a.word(0));
        if (!w || w->style & kChild || (a.word(1) && !findMenu(a.word(1))))
            return 0;
        w->menu = a.word(1);
        setPosition(a.word(0), 0, {}, kNoMove | kNoSize | kNoOrder | kNoActivate | kFrameChanged);
        return 1;
    });
    provide(416, "TrackPopupMenu", {2, 2, 2, 2, 2, 2, 4}, [this](const Arguments &a) -> uint32_t {
        constexpr uint16_t kCenter = 4;
        constexpr uint16_t kRight = 8;
        Menu *m = findMenu(a.word(0));
        if (!m || !find(a.word(5)))
            return 0;
        Point at(signedWord(a.word(2)), signedWord(a.word(3)));
        const int width = layOutPopup(*m).x;
        at.x -= a.word(1) & kCenter ? width / 2 : a.word(1) & kRight ? width : 0;
        trackMenu(a.word(5), a.word(0), at, -1, false);
        return 1;
    });
    addNativeClass(kPopupClass, 0, 0x7f00, 0, &Win16User::popupProcedure);
}

uint16_t Win16User::systemMenuOf(uint16_t window) {
    Window *w = find(window);
    if (!w || !(w->style & kSystemMenu))
        return 0;
    if (!w->systemMenu)
        w->systemMenu = addMenu({.items = {{0, kCommandRestore, "&Restore", {}},
                                           {0, kCommandMove, "&Move", {}},
                                           {0, kCommandSize, "&Size", {}},
                                           {0, kCommandMinimize, "Mi&nimize", {}},
                                           {0, kCommandMaximize, "Ma&ximize", {}},
                                           {kSeparator, 0, "", {}},
                                           {0, kCommandClose, "&Close\tAlt+F4", {}},
                                           {kSeparator, 0, "", {}},
                                           {0, kCommandTaskList, "S&witch To...\tCtrl+Esc", {}}}});
    return w->systemMenu;
}

// How they look.

// Where its words go, in rows, from the bar's corner; and how tall that makes it.
int Win16User::menuBarHeight(const Window &w, int width) {
    Menu *m = findMenu(w.menu);
    if (!m)
        return 0;
    const uint16_t handle = _gdi.createContext(); // for the system font
    const Win16Gdi::DeviceContext *dc = _gdi.context(handle);
    int x = 0;
    int y = 0;
    for (MenuItem &item : m->items) {
        const int wide = _gdi.measure(*dc, withoutMnemonic(item.text)).x + 2 * kBarPadding;
        if (x && (x + wide > width || item.flags & (kBreak | kBarBreak))) {
            x = 0;
            y += kMenuHeight;
        }
        item.at = Rect(x, y, x + wide, y + kMenuHeight);
        x += wide;
    }
    _gdi.deleteContext(handle);
    return y + kMenuHeight + 1;
}

void Win16User::drawMenuItem(Win16Gdi::DeviceContext &dc, const MenuItem &item, const Rect &r, bool bar,
                             bool selected) {
    const bool grayed = item.flags & kGrayed;
    _gdi.fill(dc, r, color(selected ? kColorHighlight : kColorMenu));
    if (item.flags & kSeparator) {
        const int y = (r.top + r.bottom) / 2;
        _gdi.fill(dc, Rect(r.left, y, r.right, y + 1), color(kColorWindowFrame));
        return;
    }
    const uint32_t ink = color(grayed ? kColorGrayText : selected ? kColorHighlightText : kColorMenuText);
    const int y = r.top + (r.height() - _gdi.measure(dc, "X").y) / 2;
    if (bar) {
        drawLabel(dc, r.left + kBarPadding, y, item.text, ink);
        return;
    }
    // What comes after a tab, such as a shortcut, is in a column of its own.
    const size_t tab = item.text.find('\t');
    drawLabel(dc, r.left + kCheckWidth, y, item.text.substr(0, tab), ink);
    if (tab != std::string::npos) {
        const std::string right = item.text.substr(tab + 1);
        _gdi.text(dc, r.right - kRightPadding - _gdi.measure(dc, right).x, y, right, ink);
    }
    if (item.flags & kChecked) {
        constexpr int kTick[] = {2, 3, 4, 3, 2, 1, 0};
        for (int i = 0; i < int(std::size(kTick)); ++i)
            _gdi.fill(dc, Rect(r.left + 4 + i, r.top + 5 + kTick[i], r.left + 5 + i, r.top + 8 + kTick[i]), ink);
    }
    if (item.flags & kSubmenu) {
        constexpr int kRight = 3;
        drawArrow(dc, Rect(r.right - kRightPadding, r.top, r.right, r.bottom), kRight, ink);
    }
}

void Win16User::drawMenuBar(Win16Gdi::DeviceContext &dc, Window &w) {
    Rect bar = menuBarOf(w);
    bar.translate(-w.frame.left, -w.frame.top);
    _gdi.fill(dc, Rect(bar.left, bar.top, bar.right, bar.bottom - 1), color(kColorMenu));
    _gdi.fill(dc, Rect(bar.left, bar.bottom - 1, bar.right, bar.bottom), color(kColorWindowFrame));
    const Menu *m = findMenu(w.menu);
    if (!m)
        return;
    const bool open = !_openMenus.empty() && !_openMenus[0].window && _openMenus[0].menu == w.menu;
    for (size_t i = 0; i < m->items.size(); ++i) {
        Rect r = m->items[i].at;
        r.translate(bar.left, bar.top);
        r.clip(bar);
        if (!r.isEmpty())
            drawMenuItem(dc, m->items[i], r, true, open && _openMenus[0].selected == int(i));
    }
}

// Places a popup's items under each other; gives its size.
Point Win16User::layOutPopup(Menu &m) {
    const uint16_t handle = _gdi.createContext();
    const Win16Gdi::DeviceContext *dc = _gdi.context(handle);
    int left = 0;
    int right = 0;
    for (const MenuItem &item : m.items) {
        const size_t tab = item.text.find('\t');
        left = std::max(left, _gdi.measure(*dc, withoutMnemonic(item.text.substr(0, tab))).x);
        if (tab != std::string::npos)
            right = std::max(right, _gdi.measure(*dc, item.text.substr(tab + 1)).x + kTabGap);
    }
    _gdi.deleteContext(handle);
    const int width = kCheckWidth + left + right + kRightPadding;
    int y = 1; // inside a line around it
    for (MenuItem &item : m.items) {
        const int height = item.flags & kSeparator ? kSeparatorHeight : kMenuHeight;
        item.at = Rect(1, y, 1 + width, y + height);
        y += height;
    }
    return {width + 2, y + 1};
}

uint32_t Win16User::popupProcedure(uint16_t window, uint16_t message, uint16_t word, uint32_t data) {
    if (message == kPaint || message == kEraseBackground) {
        const auto open = std::ranges::find(_openMenus, window, &OpenMenu::window);
        const Window *w = find(window);
        if (message == kEraseBackground)
            return 1;
        const Menu *m = open == _openMenus.end() ? nullptr : findMenu(open->menu);
        const uint16_t handle = contextFor(window, false);
        Win16Gdi::DeviceContext *dc = _gdi.context(handle);
        if (m && dc) {
            _gdi.frame(*dc, Rect(0, 0, w->client.width(), w->client.height()), color(kColorWindowFrame));
            for (size_t i = 0; i < m->items.size(); ++i)
                drawMenuItem(*dc, m->items[i], m->items[i].at, false, open->selected == int(i));
        }
        _gdi.deleteContext(handle);
        validate(window, Area(w->client));
        return 0;
    }
    if (message == kMouseActivate)
        return 3; // it doesn't become the active window
    return defaultProcedure(window, message, word, data);
}

// Choosing from them.

// Its owner is told first, and may change it.
void Win16User::openPopup(uint16_t window, uint16_t menu, Point at) {
    const Window *w = find(window);
    const bool system = w && menu == w->systemMenu;
    int index = 0;
    if (const Menu *above = _openMenus.empty() ? nullptr : findMenu(_openMenus.back().menu)) {
        const auto found =
            std::ranges::find_if(above->items, [&](const MenuItem &i) { return i.flags & kSubmenu && i.id == menu; });
        index = int(found - above->items.begin());
    }
    send(window, kInitMenuPopup, menu, wordPair(index, system));
    Menu *m = findMenu(menu);
    if (!m || !find(window))
        return;
    const Point size = layOutPopup(*m);
    const Surface &screen = _gdi.screen();
    at.x = std::max(0, std::min(at.x, screen.w - size.x));
    at.y = std::max(0, std::min(at.y, screen.h - size.y));
    _openMenus.push_back({menu, 0, -1});
    const size_t level = _openMenus.size() - 1;
    const uint16_t popup = createWindow({.className = kPopupClass,
                                         .text = "",
                                         .style = kPopup,
                                         .x = at.x,
                                         .y = at.y,
                                         .width = size.x,
                                         .height = size.y,
                                         .instance = find(window)->instance});
    if (level < _openMenus.size())
        _openMenus[level].window = popup;
    showWindow(popup, 4); // without making it active
    updateWindow(popup);
}

void Win16User::closePopups(uint16_t window, size_t keep) {
    while (_openMenus.size() > keep) {
        const OpenMenu last = _openMenus.back();
        _openMenus.pop_back();
        if (last.window)
            destroyWindow(last.window);
        else if (find(window))
            send(window, kNcPaint, 1, 0);
    }
}

void Win16User::selectItem(uint16_t window, size_t level, int item) {
    if (level >= _openMenus.size() || _openMenus[level].selected == item)
        return;
    _openMenus[level].selected = item;
    const OpenMenu open = _openMenus[level];
    if (open.window)
        send(open.window, kPaint, 0, 0);
    else
        send(window, kNcPaint, 1, 0);
    const Menu *m = findMenu(open.menu);
    if (m && item >= 0 && item < int(m->items.size())) {
        const MenuItem &i = m->items[size_t(item)];
        const bool system = find(window) && open.menu == find(window)->systemMenu;
        send(window, kMenuSelect, i.id, wordPair(i.flags | kHighlighted | (system ? kIsSystemMenu : 0), open.menu));
    }
}

// Opens the submenu of what's selected in the last menu, if it has one.
void Win16User::openSelected(uint16_t window) {
    if (_openMenus.empty())
        return;
    const OpenMenu open = _openMenus.back();
    const Menu *m = findMenu(open.menu);
    if (!m || open.selected < 0 || open.selected >= int(m->items.size()))
        return;
    const MenuItem &item = m->items[size_t(open.selected)];
    if (!(item.flags & kSubmenu) || item.flags & (kGrayed | kItemDisabled))
        return;
    if (open.window) {
        const Rect frame = find(open.window)->frame;
        openPopup(window, item.id, Point(frame.left + item.at.right - 4, frame.top + item.at.top - 1));
    } else {
        const Rect bar = menuBarOf(*find(window));
        openPopup(window, item.id, Point(bar.left + item.at.left, bar.top + item.at.bottom));
    }
}

int Win16User::stepItem(const Menu &m, int from, int by) const {
    const int count = int(m.items.size());
    for (int tried = 0; tried < count; ++tried) {
        from = from < 0 ? (by > 0 ? 0 : count - 1) : (from + by + count) % count;
        if (!(m.items[size_t(from)].flags & kSeparator))
            return from;
    }
    return -1;
}

int Win16User::itemAt(size_t level, uint16_t window, Point p) {
    const OpenMenu &open = _openMenus[level];
    const Menu *m = findMenu(open.menu);
    if (!m)
        return -1;
    const Rect area = open.window ? find(open.window)->client : menuBarOf(*find(window));
    for (size_t i = 0; i < m->items.size(); ++i)
        if (area.contains(p) && m->items[i].at.contains(p.x - area.left, p.y - area.top))
            return int(i);
    return -1;
}

// The item whose underlined letter that is, or without one its first; -1 for none.
int Win16User::itemFor(const Menu &m, uint8_t key) const {
    for (size_t i = 0; i < m.items.size(); ++i) {
        int underlined = -1;
        const std::string text = withoutMnemonic(m.items[i].text, &underlined);
        const auto at = size_t(std::max(underlined, 0));
        if (at < text.size() && std::toupper(uint8_t(text[at])) == std::toupper(key))
            return int(i);
    }
    return -1;
}

void Win16User::keyMenu(uint16_t window, uint8_t key) {
    const Window *w = find(window);
    if (!w)
        return;
    if (key == kKeySpace) {
        const Rect button = captionButton(*w, kHitSystemMenu);
        if (const uint16_t menu = systemMenuOf(window))
            trackMenu(window, menu, Point(button.left, button.bottom), -1, true);
        return;
    }
    const Menu *m = findMenu(w->menu);
    if (w->style & (kChild | kMinimized) || !m)
        return;
    const int item = key ? itemFor(*m, key) : stepItem(*m, -1, 1);
    if (item >= 0)
        trackMenu(window, 0, Point(), item, key != 0);
    else if (beep)
        beep();
}

// Follows the player through a popup, or a window's bar (popup 0), until one
// is chosen; posts and gives its number, or 0.
// `barItem` is the bar's item to start at, -1 for the one at `at`;
// `fromKeyboard` opens it too.
uint16_t Win16User::trackMenu(uint16_t window, uint16_t popup, Point at, int barItem, bool fromKeyboard) {
    if (!_openMenus.empty() || !find(window))
        return 0;
    const uint16_t bar = popup ? 0 : find(window)->menu;
    if (popup ? !findMenu(popup) : !findMenu(bar))
        return 0;
    send(window, kInitMenu, popup ? popup : bar, 0);
    if (!find(window))
        return 0;
    _activeAtMenu = _active;
    if (popup) {
        openPopup(window, popup, at);
        if (fromKeyboard && !_openMenus.empty())
            selectItem(window, 0, stepItem(*findMenu(popup), -1, 1));
    } else {
        _openMenus.push_back({bar, 0, -1});
        selectItem(window, 0, barItem >= 0 ? barItem : itemAt(0, window, at));
        if (barItem < 0 || fromKeyboard)
            openSelected(window);
        if (fromKeyboard && _openMenus.size() > 1)
            selectItem(window, 1, stepItem(*findMenu(_openMenus.back().menu), -1, 1));
    }

    const auto current = [&]() -> Menu * { return findMenu(_openMenus.back().menu); };
    // From the last menu: its selected item, if it can be chosen.
    const auto chosen = [&]() -> const MenuItem * {
        const Menu *m = current();
        const int item = _openMenus.back().selected;
        if (!m || item < 0 || item >= int(m->items.size()))
            return nullptr;
        const MenuItem &i = m->items[size_t(item)];
        return i.flags & (kSeparator | kGrayed | kItemDisabled) ? nullptr : &i;
    };
    const auto barStep = [&](int by) {
        const bool open = _openMenus.size() > 1;
        closePopups(window, 1);
        selectItem(window, 0, stepItem(*findMenu(bar), _openMenus[0].selected, by));
        if (open) {
            openSelected(window);
            if (_openMenus.size() > 1)
                selectItem(window, 1, stepItem(*current(), -1, 1));
        }
    };
    uint16_t result = 0;
    bool system = false;
    const auto choose = [&](const MenuItem &item) {
        result = item.id;
        system = find(window) && popup && popup == find(window)->systemMenu;
    };

    Input i;
    bool done = false;
    if (const MenuItem *it = chosen(); it && fromKeyboard && barItem >= 0 && _openMenus.size() == 1) {
        choose(*it); // a command in the bar itself, by its letter
        done = true;
    }
    while (!done && nextInput(i) && find(window) && !_openMenus.empty()) {
        const bool pressed = i.message == kLeftDown;
        const bool released = i.message == kLeftUp || i.message == kLeftUp + 3; // the right button's too
        if (i.message == kMouseMove || pressed || released) {
            size_t level = _openMenus.size();
            int item = -1;
            while (level-- > 0)
                if (const uint16_t own = _openMenus[level].window;
                    own ? find(own)->frame.contains(i.at) : menuBarOf(*find(window)).contains(i.at)) {
                    item = itemAt(level, window, i.at);
                    break;
                }
            if (level == size_t(-1)) { // on none of them
                done = pressed;
                if (!pressed)
                    selectItem(window, _openMenus.size() - 1,
                               _openMenus.size() == 1 && bar ? _openMenus[0].selected : -1);
                continue;
            }
            const bool onBar = !_openMenus[level].window;
            const bool changed = item != _openMenus[level].selected;
            const bool open = _openMenus.size() > level + 1;
            if (onBar && pressed && open && !changed) {
                done = true; // a second click on it closes it
                continue;
            }
            if (!onBar || pressed || _keys[kKeyLeftButton] & 0x80) {
                if (changed) {
                    closePopups(window, level + 1);
                    selectItem(window, level, item);
                }
                if (changed || !open)
                    openSelected(window);
            }
            if (released && level + 1 == _openMenus.size() && item >= 0)
                if (const MenuItem *it = chosen(); it && !(it->flags & kSubmenu)) {
                    choose(*it);
                    done = true;
                }
            continue;
        }
        if (i.message != kKeyDown)
            continue;
        const Menu *m = current();
        if (!m)
            break;
        const size_t level = _openMenus.size() - 1;
        const bool onBar = !_openMenus[level].window;
        int item = _openMenus[level].selected;
        switch (i.key) {
        case kKeyAlt:
        case kKeyF10:
            done = true;
            break;
        case kKeyEscape:
            if (level == 0)
                done = true;
            else
                closePopups(window, level);
            break;
        case kKeyUpArrow:
        case kKeyDownArrow:
            if (onBar) {
                openSelected(window);
                if (_openMenus.size() > 1)
                    selectItem(window, 1, stepItem(*current(), -1, 1));
            } else {
                selectItem(window, level, stepItem(*m, item, i.key == kKeyDownArrow ? 1 : -1));
            }
            break;
        case kKeyLeft:
        case kKeyRight:
            if (i.key == kKeyRight && !onBar && item >= 0 && m->items[size_t(item)].flags & kSubmenu)
                openSelected(window);
            else if (i.key == kKeyLeft && level > (bar ? 1u : 0u))
                closePopups(window, level);
            else if (bar)
                barStep(i.key == kKeyRight ? 1 : -1);
            break;
        default: {
            const uint8_t c = characterOf(i.key, false, false);
            if (c != kKeyEnter) {
                item = c ? itemFor(*m, c) : -1;
                if (item < 0) {
                    if (c && beep)
                        beep();
                    break;
                }
                selectItem(window, level, item);
            }
            const MenuItem *it = chosen();
            if (!it)
                break;
            if (it->flags & kSubmenu) {
                openSelected(window);
                if (_openMenus.size() > level + 1)
                    selectItem(window, level + 1, stepItem(*current(), -1, 1));
            } else {
                choose(*it);
                done = true;
            }
            break;
        }
        }
    }
    closePopups(window, 0);
    if (_ending || !find(window))
        return 0;
    send(window, kMenuSelect, 0, wordPair(-1, 0));
    if (result)
        post(window, system ? kSysCommand : kCommand, result, 0);
    return result;
}

} // namespace reluva::x86
