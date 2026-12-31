// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// USER's functions, as programs call them.

#include "emulation/x86/win16_user.h"

#include "common/bytes.h"
#include "common/text.h"
#include "emulation/x86/win16_block.h"

#include <algorithm>
#include <charconv>
#include <utility>

namespace reluva::x86 {

using namespace win16;

namespace {

constexpr uint16_t kAcceleratorResource = 9;
constexpr uint16_t kFirstPicture = 0x6000; // icons' and cursors' handles, and accelerator tables'
constexpr uint32_t kReturnAddress = 4;     // bytes of it on the stack under a call's arguments
constexpr uint16_t kNumbered = 0x7f00;     // from here, Windows' own by number

} // namespace

Win16User::Win16User(Win16Process &process, Win16Gdi &gdi) : _process(process), _gdi(gdi), _cpu(process.cpu()) {
    // Windows 3.1's own, before anyone chose others.
    _colors = {0xc0c0c0, 0xc0c0c0, 0x800000, 0xffffff, 0xffffff, 0xffffff, 0x000000,
               0x000000, 0x000000, 0xffffff, 0xc0c0c0, 0xc0c0c0, 0xffffff, 0x800000,
               0xffffff, 0xc0c0c0, 0x808080, 0x808080, 0x000000, 0x000000, 0xffffff};
    auto type = std::make_shared<Class>();
    type->name = "#32769";
    auto w = std::make_unique<Window>();
    w->handle = kDesktop;
    w->type = std::move(type);
    w->style = kVisible | kClipChildren;
    w->frame = w->client = Rect(0, 0, gdi.screen().w, gdi.screen().h);
    w->update = Area(w->client);
    _windows.emplace(kDesktop, std::move(w));
    _gdi.locate = [this](Win16Gdi::DeviceContext &dc) { locate(dc); };
    _gdi.colorsChanged = [this](uint16_t window) { colorsChanged(window); };
    provideMessages();
    provideWindows();
    provideWindowWords();
    providePainting();
    provideRects();
    provideInput();
    provideRest();
    provideMenus();
    provideDialogs();
    addControls();
    paintExposed(kDesktop);
}

Win16User::~Win16User() {
    _gdi.locate = nullptr;
    _gdi.colorsChanged = nullptr;
}

void Win16User::provide(uint16_t ordinal, std::string_view name, std::initializer_list<uint8_t> sizes,
                        std::function<uint32_t(const Arguments &a)> function) {
    _process.provide("USER", ordinal, name, sizes, std::move(function));
}

// A string, or an atom where the selector is 0.
std::string Win16User::nameAt(FarPointer at) const {
    if (at >> 16)
        return _cpu.string(at);
    for (const auto &[name, atom] : _atoms)
        if (atom == at)
            return name;
    return '#' + std::to_string(at);
}

uint16_t Win16User::atomOf(const std::string &name) {
    const auto [it, added] = _atoms.try_emplace(text::toUpper(name), _nextAtom);
    if (added)
        ++_nextAtom;
    return it->second;
}

// Resources.

// An icon or cursor of the program's: from its group, the one of the usual
// size with the most colours the display has.
uint16_t Win16User::loadPicture(uint16_t instance, bool cursor, FarPointer name) {
    if (!instance || (!(name >> 16) && name >= kNumbered))
        return uint16_t(name); // one of Windows' own
    const std::string key = (cursor ? "C" : "I") + std::to_string(instance) + text::toUpper(nameAt(name));
    if (const auto found = _loaded.find(key); found != _loaded.end())
        return found->second;
    const std::vector<uint8_t> group =
        _process.resource(instance, cursor ? kResourceGroupCursor : kResourceGroupIcon, name);
    std::optional<image::Icon> best;
    for (const uint16_t number : image::readIconGroup(group)) {
        const std::vector<uint8_t> data = _process.resource(instance, cursor ? kResourceCursor : kResourceIcon, number);
        image::Icon i;
        if (cursor ? image::decodeCursorResource(data, i) : image::decodeIcon(data, i))
            continue;
        const auto fits = [](const image::Icon &icon) {
            return (icon.picture.w == kIconSize ? 0x100 : 0) + (icon.bits <= 8 ? icon.bits : 0);
        };
        if (!best || fits(i) > fits(*best))
            best = std::move(i);
    }
    if (!best)
        return 0;
    const auto handle = uint16_t(kFirstPicture + (_pictures.size() + _accelerators.size()) * 4);
    _pictures.emplace(handle, std::move(*best));
    _loaded.emplace(key, handle);
    return handle;
}

// Five bytes each: flags, with 0x80 for the last, the key and the command.
uint16_t Win16User::loadAccelerators(uint16_t instance, FarPointer name) {
    const std::vector<uint8_t> data = _process.resource(instance, kAcceleratorResource, name);
    std::vector<Accelerator> table;
    constexpr size_t kSize = 5;
    constexpr uint8_t kLast = 0x80;
    for (size_t at = 0; at + kSize <= data.size(); at += kSize) {
        table.push_back({data[at], readLE16(&data[at + 1]), readLE16(&data[at + 3])});
        if (data[at] & kLast)
            break;
    }
    if (table.empty())
        return 0;
    const auto handle = uint16_t(kFirstPicture + (_pictures.size() + _accelerators.size()) * 4);
    _accelerators.emplace(handle, std::move(table));
    return handle;
}

bool Win16User::translateAccelerator(uint16_t window, uint16_t table, FarPointer message) {
    constexpr uint8_t kIsVirtualKey = 1;
    constexpr uint8_t kWithShift = 4;
    constexpr uint8_t kWithControl = 8;
    constexpr uint8_t kWithAlt = 0x10;
    const auto found = _accelerators.find(table);
    const Message m = readMessage(message);
    const Window *w = find(window);
    const bool key = m.message == kKeyDown || m.message == kSysKeyDown;
    const bool character = m.message == kCharacter || m.message == kSysCharacter;
    if (found == _accelerators.end() || !w || (!key && !character))
        return false;
    for (const Accelerator &a : found->second) {
        if (a.key != m.word || bool(a.flags & kIsVirtualKey) != key)
            continue;
        const auto held = [this](uint8_t k) { return bool(_keys[k] & 0x80); };
        const bool alt = held(kKeyAlt) == bool(a.flags & kWithAlt);
        if (!alt || (key && (held(kKeyShift) != bool(a.flags & kWithShift) ||
                             held(kKeyControl) != bool(a.flags & kWithControl))))
            continue;
        // The program brings its menus up to date before a grey item is left alone.
        if (w->menu && !(w->style & kChild)) {
            send(window, kInitMenu, w->menu, 0);
            w = find(window);
            const MenuItem *item = w ? findItem(w->menu, a.command, 0) : nullptr;
            if (!w || (item && item->flags & (kGrayed | kItemDisabled)))
                return true;
        }
        send(window, kCommand, a.command, wordPair(0, 1));
        return true;
    }
    return false;
}

// wsprintf's conversions: %[-][#][0][width][.precision][l] and one of d i u x X c s.
std::string Win16User::format(FarPointer format, FarPointer arguments) const {
    constexpr size_t kMost = 1024;
    const std::string f = _cpu.string(format);
    std::string out;
    const auto word = [&] { return _cpu.read16(std::exchange(arguments, arguments + 2)); };
    const auto dword = [&] { return _cpu.read32(std::exchange(arguments, arguments + 4)); };
    for (size_t i = 0; i < f.size() && out.size() < kMost; ++i) {
        if (f[i] != '%') {
            out += f[i];
            continue;
        }
        bool left = false;
        bool prefix = false;
        bool isLong = false;
        char pad = ' ';
        for (++i; i < f.size() && (f[i] == '-' || f[i] == '#'); ++i)
            (f[i] == '-' ? left : prefix) = true;
        if (i < f.size() && f[i] == '0')
            pad = '0', ++i;
        const auto number = [&](size_t none) {
            size_t n = 0;
            const size_t start = i;
            for (; i < f.size() && f[i] >= '0' && f[i] <= '9'; ++i)
                n = std::min<size_t>(n * 10 + size_t(f[i] - '0'), kMost);
            return i == start ? none : n;
        };
        const size_t width = number(0);
        size_t precision = std::string::npos;
        if (i < f.size() && f[i] == '.')
            ++i, precision = number(0);
        if (i < f.size() && f[i] == 'l')
            isLong = true, ++i;
        if (i >= f.size())
            break;
        std::string s;
        const char kind = f[i];
        switch (kind) {
        case 'd':
        case 'i': {
            const int64_t v = isLong ? int64_t(int32_t(dword())) : int64_t(int16_t(word()));
            s = std::to_string(v);
            break;
        }
        case 'u':
            s = std::to_string(isLong ? dword() : uint32_t(word()));
            break;
        case 'x':
        case 'X': {
            const uint32_t v = isLong ? dword() : uint32_t(word());
            constexpr size_t kDigits = 8;
            s.resize(kDigits);
            s.resize(size_t(std::to_chars(s.data(), s.data() + kDigits, v, 16).ptr - s.data()));
            if (kind == 'X')
                s = text::toUpper(s);
            break;
        }
        case 'c':
            s = std::string(1, char(word()));
            break;
        case 's':
            s = _cpu.string(dword()).substr(0, precision);
            break;
        default:
            out += kind;
            continue;
        }
        const bool isNumber = kind != 'c' && kind != 's';
        if (isNumber && precision != std::string::npos) {
            const size_t sign = s.starts_with('-');
            if (s.size() - sign < precision)
                s.insert(sign, precision - (s.size() - sign), '0');
        }
        if (prefix && (kind == 'x' || kind == 'X'))
            s.insert(0, kind == 'x' ? "0x" : "0X");
        if (s.size() < width) {
            const size_t missing = width - s.size();
            if (left)
                s.append(missing, ' ');
            else
                s.insert(pad == '0' && s.starts_with('-') ? 1 : 0, missing, pad);
        }
        out += s;
    }
    return out.substr(0, kMost);
}

uint32_t Win16User::metric(int number, const Surface &screen) {
    switch (number) {
    case 0:
        return uint32_t(screen.w);
    case 1:
        return uint32_t(screen.h);
    case 2: // a vertical scroll bar's width, a horizontal one's height, and their arrows and boxes
    case 3:
    case 9:
    case 10:
    case 20:
    case 21:
        return kScrollBarSize;
    case 4:
        return kCaptionHeight;
    case 5: // a line's width
    case 6:
        return 1;
    case 7: // the frames' widths: a dialog's, and one to size by
    case 8:
    case 32:
    case 33:
        return kFrameSize;
    case 11: // icons, cursors
    case 12:
    case 13:
    case 14:
        return kIconSize;
    case 15:
        return kMenuHeight;
    case 16:
        return uint32_t(screen.w); // a maximized window's inside
    case 17:
        return uint32_t(screen.h - kCaptionHeight);
    case 19:
        return 1; // there's a mouse
    case 28:      // the least a window is, and is dragged to
    case 34:
        return kSmallestWidth;
    case 29:
    case 35:
        return kSmallestHeight;
    case 30: // a caption's buttons
    case 31:
        return kCaptionButton;
    case 36: // how far apart two clicks may be
    case 37:
        return 4;
    case 38: // room for an icon on the desktop
    case 39:
        return 75;
    default:
        return 0;
    }
}

void Win16User::setSystemColors(int count, FarPointer which, FarPointer colors) {
    constexpr uint16_t kColorsChanged = 0x15; // WM_SYSCOLORCHANGE
    for (int i = 0; i < count; ++i)
        if (const uint16_t c = _cpu.read16(which + uint32_t(i) * 2); c < _colors.size())
            _colors[c] = _cpu.read32(colors + uint32_t(i) * 4) & 0xffffff;
    send(0xffff, kColorsChanged, 0, 0);
    expose(kDesktop, Area(desktop().client));
    paintExposed(kDesktop);
}

// The functions, in groups.

void Win16User::provideMessages() {
    provide(5, "InitApp", {2}, [](const Arguments &) { return 1u; });
    const auto give = [this](const Message &m, FarPointer to) {
        writeMessage(to, m);
        _lastMessage = m;
    };
    provide(108, "GetMessage", {4, 2, 2, 2}, [this, give](const Arguments &a) -> uint32_t {
        Message m;
        if (!waitMessage(m, a.word(1), a.word(2), a.word(3)))
            return 0;
        give(m, a.dword(0));
        return m.message != kQuit;
    });
    provide(109, "PeekMessage", {4, 2, 2, 2, 2}, [this, give](const Arguments &a) -> uint32_t {
        constexpr uint16_t kRemove = 1;
        Message m;
        const bool remove = a.word(4) & kRemove;
        if (!nextMessage(m, a.word(1), a.word(2), a.word(3), remove, isInputTheMenus())) {
            idle(false);
            if (!nextMessage(m, a.word(1), a.word(2), a.word(3), remove, isInputTheMenus()))
                return 0;
        }
        give(m, a.dword(0));
        return 1;
    });
    provide(112, "WaitMessage", {}, [this](const Arguments &) -> uint32_t {
        Message m;
        idle(false);
        while (!_ending && !nextMessage(m, 0, 0, 0, false, isInputTheMenus()))
            idle(true);
        return 0;
    });
    provide(119, "GetMessagePos", {},
            [this](const Arguments &) -> uint32_t { return wordPair(_lastMessage.at.x, _lastMessage.at.y); });
    provide(120, "GetMessageTime", {}, [this](const Arguments &) -> uint32_t { return _lastMessage.time; });
    provide(111, "SendMessage", {2, 2, 2, 4},
            [this](const Arguments &a) -> uint32_t { return send(a.word(0), a.word(1), a.word(2), a.dword(3)); });
    provide(110, "PostMessage", {2, 2, 2, 4}, [this](const Arguments &a) -> uint32_t {
        post(a.word(0), a.word(1), a.word(2), a.dword(3));
        return 1;
    });
    provide(116, "PostAppMessage", {2, 2, 2, 4}, [this](const Arguments &a) -> uint32_t {
        post(0, a.word(1), a.word(2), a.dword(3));
        return 1;
    });
    provide(113, "TranslateMessage", {4}, [this](const Arguments &a) -> uint32_t {
        const Message m = readMessage(a.dword(0));
        translateKey(m);
        return m.message >= kKeyDown && m.message <= kSysKeyUp;
    });
    provide(114, "DispatchMessage", {4},
            [this](const Arguments &a) -> uint32_t { return dispatch(readMessage(a.dword(0))); });
    provide(107, "DefWindowProc", {2, 2, 2, 4}, [this](const Arguments &a) -> uint32_t {
        return defaultProcedure(a.word(0), a.word(1), a.word(2), a.dword(3));
    });
    provide(122, "CallWindowProc", {4, 2, 2, 2, 4}, [this](const Arguments &a) -> uint32_t {
        const Window *w = find(a.word(1));
        return callProcedure(a.dword(0), w ? w->instance : _process.program()->instance,
                             {a.word(1), a.word(2), a.word(3), uint16_t(a.dword(4) >> 16), uint16_t(a.dword(4))});
    });
    provide(6, "PostQuitMessage", {2}, [this](const Arguments &a) -> uint32_t {
        _quit = a.word(0);
        return 0;
    });
    // Numbers for names, the same for the same.
    provide(118, "RegisterWindowMessage", {4}, [this](const Arguments &a) -> uint32_t { return atomOf(a.string(0)); });
    provide(145, "RegisterClipboardFormat", {4},
            [this](const Arguments &a) -> uint32_t { return atomOf(a.string(0)); });
    provide(177, "LoadAccelerators", {2, 4},
            [this](const Arguments &a) -> uint32_t { return loadAccelerators(a.word(0), a.dword(1)); });
    provide(178, "TranslateAccelerator", {2, 2, 4},
            [this](const Arguments &a) -> uint32_t { return translateAccelerator(a.word(0), a.word(1), a.dword(2)); });
    provide(10, "SetTimer", {2, 2, 2, 4},
            [this](const Arguments &a) -> uint32_t { return setTimer(a.word(0), a.word(1), a.word(2), a.dword(3)); });
    provide(12, "KillTimer", {2, 2},
            [this](const Arguments &a) -> uint32_t { return killTimer(a.word(0), a.word(1)); });
    provide(13, "GetTickCount", {}, [this](const Arguments &) -> uint32_t { return tickCount(); });
}

void Win16User::provideWindows() {
    provide(57, "RegisterClass", {4}, [this](const Arguments &a) -> uint32_t { return registerClass(a.dword(0)); });
    provide(404, "GetClassInfo", {2, 4, 4},
            [this](const Arguments &a) -> uint32_t { return describeClass(nameAt(a.dword(1)), a.dword(2)); });
    // CreateWindowEx's arguments are CreateWindow's after one of its own.
    const auto create = [this](const Arguments &a, uint32_t extended, size_t first) -> uint32_t {
        const auto number = [&](size_t i) { return signedWord(a.word(first + i)); };
        return createWindow({.extended = extended,
                             .className = nameAt(a.dword(first)),
                             .text = a.string(first + 1),
                             .style = a.dword(first + 2),
                             .x = number(3),
                             .y = number(4),
                             .width = number(5),
                             .height = number(6),
                             .parent = a.word(first + 7),
                             .menu = a.word(first + 8),
                             .instance = a.word(first + 9),
                             .parameter = a.dword(first + 10),
                             .textAt = a.dword(first + 1),
                             .classAt = a.dword(first)});
    };
    provide(41, "CreateWindow", {4, 4, 4, 2, 2, 2, 2, 2, 2, 2, 4},
            [create](const Arguments &a) { return create(a, 0, 0); });
    provide(452, "CreateWindowEx", {4, 4, 4, 4, 2, 2, 2, 2, 2, 2, 2, 4},
            [create](const Arguments &a) { return create(a, a.dword(0), 1); });
    provide(53, "DestroyWindow", {2}, [this](const Arguments &a) -> uint32_t { return destroyWindow(a.word(0)); });
    provide(42, "ShowWindow", {2, 2},
            [this](const Arguments &a) -> uint32_t { return showWindow(a.word(0), a.word(1)); });
    provide(232, "SetWindowPos", {2, 2, 2, 2, 2, 2, 2}, [this](const Arguments &a) -> uint32_t {
        const int x = signedWord(a.word(2));
        const int y = signedWord(a.word(3));
        return setPosition(a.word(0), a.word(1), Rect(x, y, x + signedWord(a.word(4)), y + signedWord(a.word(5))),
                           a.word(6));
    });
    // Several at once: kept until the end, and then done one by one.
    provide(259, "BeginDeferWindowPos", {2}, [this](const Arguments &) -> uint32_t {
        const auto number = uint16_t(_placements.empty() ? 1 : _placements.rbegin()->first + 1);
        _placements[number];
        return number;
    });
    provide(260, "DeferWindowPos", {2, 2, 2, 2, 2, 2, 2, 2}, [this](const Arguments &a) -> uint32_t {
        const auto found = _placements.find(a.word(0));
        if (found == _placements.end())
            return 0;
        const Point at(signedWord(a.word(3)), signedWord(a.word(4)));
        const Rect place(at.x, at.y, at.x + signedWord(a.word(5)), at.y + signedWord(a.word(6)));
        found->second.push_back({a.word(1), a.word(2), place, a.word(7)});
        return a.word(0);
    });
    provide(261, "EndDeferWindowPos", {2}, [this](const Arguments &a) -> uint32_t {
        const auto found = _placements.extract(a.word(0));
        if (!found)
            return 0;
        for (const Placement &p : found.mapped())
            setPosition(p.window, p.after, p.place, p.flags);
        return 1;
    });
    provide(34, "EnableWindow", {2, 2},
            [this](const Arguments &a) -> uint32_t { return enableWindow(a.word(0), a.word(1) != 0); });
    provide(45, "BringWindowToTop", {2}, [this](const Arguments &a) -> uint32_t {
        bringToTop(a.word(0));
        return 1;
    });
    provide(49, "IsWindowVisible", {2}, [this](const Arguments &a) -> uint32_t { return isVisible(a.word(0)); });
    const auto styled = [this](uint16_t window, uint32_t bit) -> uint32_t {
        const Window *w = find(window);
        return w && w->style & bit ? 1 : 0;
    };
    provide(31, "IsIconic", {2}, [styled](const Arguments &a) { return styled(a.word(0), kMinimized); });
    provide(272, "IsZoomed", {2}, [styled](const Arguments &a) { return styled(a.word(0), kMaximized); });
    // A child's parent, or the owner of one that's not a child.
    provide(46, "GetParent", {2}, [this](const Arguments &a) -> uint32_t {
        const Window *w = find(a.word(0));
        return !w ? 0 : w->style & kChild ? w->parent : w->owner;
    });
    provide(48, "IsChild", {2, 2}, [this](const Arguments &a) -> uint32_t {
        return a.word(0) != a.word(1) && find(a.word(1)) && find(a.word(1))->style & kChild &&
               isWithin(a.word(1), a.word(0));
    });
    provide(58, "GetClassName", {2, 4, 2}, [this](const Arguments &a) -> uint32_t {
        const Window *w = find(a.word(0));
        return w ? copyString(_cpu, a.dword(1), a.word(2), w->type->name) : 0;
    });
    provide(224, "GetWindowTask", {2},
            [this](const Arguments &a) -> uint32_t { return find(a.word(0)) ? _process.task() : 0; });
    provide(287, "GetLastActivePopup", {2}, [this](const Arguments &a) -> uint32_t {
        const Window *w = find(a.word(0));
        return w && isVisible(w->lastPopup) ? w->lastPopup : a.word(0);
    });
    provide(102, "AdjustWindowRect", {4, 4, 2}, [this](const Arguments &a) -> uint32_t {
        Window frame;
        frame.style = a.dword(1);
        const int border = borderOf(frame);
        Rect r = readRect16(_cpu, a.dword(0));
        r = Rect(r.left - border, r.top - border, r.right + border, r.bottom + border);
        r.top -= (hasCaption(frame) ? kCaptionHeight - 1 : 0) + (a.word(2) ? kMenuHeight + 1 : 0);
        writeRect16(_cpu, a.dword(0), r);
        return 0;
    });
    provide(286, "GetDesktopWindow", {}, [](const Arguments &) -> uint32_t { return kDesktop; });

    provide(32, "GetWindowRect", {2, 4}, [this](const Arguments &a) -> uint32_t {
        if (const Window *w = find(a.word(0)))
            writeRect16(_cpu, a.dword(1), w->frame);
        return 0;
    });
    provide(33, "GetClientRect", {2, 4}, [this](const Arguments &a) -> uint32_t {
        if (const Window *w = find(a.word(0)))
            writeRect16(_cpu, a.dword(1), Rect(0, 0, w->client.width(), w->client.height()));
        return 0;
    });
    const auto convert = [this](const Arguments &a, int sign) -> uint32_t {
        if (const Window *w = find(a.word(0))) {
            const Point p = readPoint16(_cpu, a.dword(1));
            writePoint16(_cpu, a.dword(1), Point(p.x + sign * w->client.left, p.y + sign * w->client.top));
        }
        return 0;
    };
    provide(28, "ClientToScreen", {2, 4}, [convert](const Arguments &a) { return convert(a, 1); });
    provide(29, "ScreenToClient", {2, 4}, [convert](const Arguments &a) { return convert(a, -1); });
    provide(30, "WindowFromPoint", {4}, [this](const Arguments &a) -> uint32_t {
        return windowFrom(Point(signedWord(a.dword(0)), signedWord(a.dword(0) >> 16)));
    });
    provide(36, "GetWindowText", {2, 4, 2},
            [this](const Arguments &a) -> uint32_t { return send(a.word(0), kGetText, a.word(2), a.dword(1)); });
    provide(37, "SetWindowText", {2, 4}, [this](const Arguments &a) -> uint32_t {
        send(a.word(0), kSetText, 0, a.dword(1));
        return 0;
    });
    provide(50, "FindWindow", {4, 4}, [this](const Arguments &a) -> uint32_t {
        for (const uint16_t handle : desktop().children) {
            const Window *w = find(handle);
            if ((!a.dword(0) || text::equalsIgnoreCase(w->type->name, nameAt(a.dword(0)))) &&
                (!a.dword(1) || text::equalsIgnoreCase(w->text, a.string(1))))
                return handle;
        }
        return 0;
    });

    // By its place among the others: GetWindow's numbers.
    const auto relative = [this](uint16_t window, uint16_t which) -> uint32_t {
        enum { kFirst, kLast, kNext, kPrevious, kOwner, kFirstChild };
        const Window *w = find(window);
        if (!w)
            return 0;
        if (which == kOwner)
            return w->owner;
        if (which == kFirstChild)
            return w->children.empty() ? 0 : w->children.front();
        const Window *parent = find(w->parent);
        if (!parent || which > kFirstChild)
            return 0;
        const std::vector<uint16_t> &all = parent->children;
        const auto at = std::ranges::find(all, window);
        switch (which) {
        case kFirst:
            return all.front();
        case kLast:
            return all.back();
        case kNext:
            return at + 1 == all.end() ? 0 : at[1];
        default:
            return at == all.begin() ? 0 : at[-1];
        }
    };
    provide(262, "GetWindow", {2, 2}, [relative](const Arguments &a) { return relative(a.word(0), a.word(1)); });
    provide(230, "GetNextWindow", {2, 2}, [relative](const Arguments &a) { return relative(a.word(0), a.word(1)); });
    provide(229, "GetTopWindow", {2}, [relative](const Arguments &a) {
        constexpr uint16_t kFirstChild = 5;
        return relative(a.word(0) ? a.word(0) : kDesktop, kFirstChild);
    });
    provide(55, "EnumChildWindows", {2, 4, 4}, [this](const Arguments &a) -> uint32_t {
        std::vector<uint16_t> all;
        const std::function<void(uint16_t)> gather = [&](uint16_t parent) {
            if (const Window *w = find(parent))
                for (const uint16_t child : w->children) {
                    all.push_back(child);
                    gather(child);
                }
        };
        gather(a.word(0));
        const uint32_t data = a.dword(2);
        for (const uint16_t child : all)
            if (find(child) && !(callProcedure(a.dword(1), _process.program()->instance,
                                               {child, uint16_t(data >> 16), uint16_t(data)}) &
                                 0xffff))
                break;
        return 1;
    });

    provide(26, "SetProp", {2, 4, 2}, [this](const Arguments &a) -> uint32_t {
        Window *w = find(a.word(0));
        if (w)
            w->properties[text::toUpper(nameAt(a.dword(1)))] = a.word(2);
        return w != nullptr;
    });
    const auto property = [this](const Arguments &a, bool remove) -> uint32_t {
        Window *w = find(a.word(0));
        if (!w)
            return 0;
        const auto found = w->properties.find(text::toUpper(nameAt(a.dword(1))));
        if (found == w->properties.end())
            return 0;
        const uint16_t value = found->second;
        if (remove)
            w->properties.erase(found);
        return value;
    };
    provide(25, "GetProp", {2, 4}, [property](const Arguments &a) { return property(a, false); });
    provide(24, "RemoveProp", {2, 4}, [property](const Arguments &a) { return property(a, true); });
}

void Win16User::provideWindowWords() {
    // A window's own, by GWW_ and GWL_ numbers below 0, or the program's from 0.
    const auto windowLong = [this](const Arguments &a, bool isLong, std::optional<uint32_t> value) -> uint32_t {
        constexpr int kProcedure = -4;
        constexpr int kInstance = -6;
        constexpr int kParent = -8;
        constexpr int kNumber = -12;
        constexpr int kStyle = -16;
        constexpr int kExtendedStyle = -20;
        Window *w = find(a.word(0));
        if (!w)
            return 0;
        const auto field = [&](auto &f) -> uint32_t {
            const uint32_t before = f;
            if (value)
                f = std::remove_reference_t<decltype(f)>(*value);
            return before;
        };
        switch (const int index = signedWord(a.word(1))) {
        case kProcedure:
            return field(w->procedure);
        case kInstance:
            return field(w->instance);
        case kParent:
            return w->style & kChild ? w->parent : w->owner;
        case kNumber:
            return field(w->menu);
        case kStyle:
            return field(w->style);
        case kExtendedStyle:
            return field(w->extended);
        default: {
            const size_t size = isLong ? 4 : 2;
            if (index < 0 || size_t(index) + size > w->extra.size())
                return 0;
            uint8_t *at = &w->extra[size_t(index)];
            const uint32_t before = isLong ? readLE32(at) : readLE16(at);
            if (value && isLong)
                writeLE32(at, *value);
            else if (value)
                writeLE16(at, uint16_t(*value));
            return before;
        }
        }
    };
    provide(133, "GetWindowWord", {2, 2},
            [windowLong](const Arguments &a) { return windowLong(a, false, std::nullopt); });
    provide(134, "SetWindowWord", {2, 2, 2},
            [windowLong](const Arguments &a) { return windowLong(a, false, a.word(2)); });
    provide(135, "GetWindowLong", {2, 2},
            [windowLong](const Arguments &a) { return windowLong(a, true, std::nullopt); });
    provide(136, "SetWindowLong", {2, 2, 4},
            [windowLong](const Arguments &a) { return windowLong(a, true, a.dword(2)); });
    provide(277, "GetDlgCtrlID", {2}, [this](const Arguments &a) -> uint32_t {
        const Window *w = find(a.word(0));
        return w && w->style & kChild ? w->menu : 0;
    });

    // A class's own words, by GCW_ numbers below 0, or the program's from 0.
    const auto classWord = [this](const Arguments &a, std::optional<uint16_t> value) -> uint32_t {
        const Window *w = find(a.word(0));
        if (!w)
            return 0;
        Class &c = *w->type;
        uint16_t *field = nullptr;
        switch (const int index = signedWord(a.word(1))) {
        case -10:
            field = &c.background;
            break;
        case -12:
            field = &c.cursor;
            break;
        case -14:
            field = &c.icon;
            break;
        case -16:
            field = &c.instance;
            break;
        case -18:
            field = &c.windowExtra;
            break;
        case -20:
            return uint32_t(c.extra.size());
        case -26:
            field = &c.style;
            break;
        default: {
            if (index < 0 || size_t(index) + 2 > c.extra.size())
                return 0;
            const uint16_t before = readLE16(&c.extra[size_t(index)]);
            if (value)
                writeLE16(&c.extra[size_t(index)], *value);
            return before;
        }
        }
        const uint16_t before = *field;
        if (value)
            *field = *value;
        return before;
    };
    provide(129, "GetClassWord", {2, 2}, [classWord](const Arguments &a) { return classWord(a, std::nullopt); });
    provide(130, "SetClassWord", {2, 2, 2}, [classWord](const Arguments &a) { return classWord(a, a.word(2)); });
}

void Win16User::providePainting() {
    provide(66, "GetDC", {2},
            [this](const Arguments &a) -> uint32_t { return contextFor(a.word(0) ? a.word(0) : kDesktop, false); });
    provide(67, "GetWindowDC", {2},
            [this](const Arguments &a) -> uint32_t { return contextFor(a.word(0) ? a.word(0) : kDesktop, true); });
    provide(68, "ReleaseDC", {2, 2}, [this](const Arguments &a) -> uint32_t {
        const bool there = _gdi.context(a.word(1));
        releaseContext(a.word(1));
        return there;
    });
    provide(39, "BeginPaint", {2, 4},
            [this](const Arguments &a) -> uint32_t { return beginPaint(a.word(0), a.dword(1)); });
    provide(40, "EndPaint", {2, 4}, [this](const Arguments &a) -> uint32_t {
        endPaint(a.dword(1));
        return 1;
    });
    provide(124, "UpdateWindow", {2}, [this](const Arguments &a) -> uint32_t {
        updateWindow(a.word(0));
        return 0;
    });
    provide(125, "InvalidateRect", {2, 4, 2}, [this](const Arguments &a) -> uint32_t {
        const Window *w = find(a.word(0));
        if (!w)
            return 0;
        Rect r = w->client;
        if (a.dword(1)) {
            r = readRect16(_cpu, a.dword(1));
            r.translate(w->client.left, w->client.top);
        }
        invalidate(a.word(0), Area(r), a.word(2));
        return 0;
    });
    const auto onScreen = [this](const Window &w, uint16_t region) {
        Area area(w.client);
        if (const Area *own = region ? _gdi.region(region) : nullptr) {
            area = *own;
            area.translate(w.client.left, w.client.top);
        }
        return area;
    };
    provide(126, "InvalidateRgn", {2, 2, 2}, [this, onScreen](const Arguments &a) -> uint32_t {
        if (const Window *w = find(a.word(0)))
            invalidate(a.word(0), onScreen(*w, a.word(1)), a.word(2));
        return 0;
    });
    provide(127, "ValidateRect", {2, 4}, [this](const Arguments &a) -> uint32_t {
        const Window *w = find(a.word(0));
        if (!w)
            return 0;
        Rect r = w->client;
        if (a.dword(1)) {
            r = readRect16(_cpu, a.dword(1));
            r.translate(w->client.left, w->client.top);
        }
        validate(a.word(0), Area(r));
        return 0;
    });
    provide(290, "RedrawWindow", {2, 4, 2, 2}, [this, onScreen](const Arguments &a) -> uint32_t {
        const uint16_t window = a.word(0) ? a.word(0) : kDesktop;
        const Window *w = find(window);
        if (!w)
            return 0;
        Area area = onScreen(*w, a.word(2));
        if (a.dword(1) && !a.word(2)) {
            Rect r = readRect16(_cpu, a.dword(1));
            r.translate(w->client.left, w->client.top);
            area = Area(r);
        } else if (!a.word(2)) {
            area = Area(w->frame);
        }
        redrawWindow(window, area, a.word(3));
        return 1;
    });
    provide(128, "ValidateRgn", {2, 2}, [this, onScreen](const Arguments &a) -> uint32_t {
        if (const Window *w = find(a.word(0)))
            validate(a.word(0), onScreen(*w, a.word(1)));
        return 0;
    });
    provide(237, "GetUpdateRgn", {2, 2, 2}, [this](const Arguments &a) -> uint32_t {
        const Window *w = find(a.word(0));
        Area *out = _gdi.region(a.word(1));
        if (!w || !out)
            return 0;
        *out = w->update;
        out->translate(-w->client.left, -w->client.top);
        return Win16Gdi::complexity(*out);
    });
    provide(61, "ScrollWindow", {2, 2, 2, 4, 4}, [this](const Arguments &a) -> uint32_t {
        const Rect part = readRect16(_cpu, a.dword(3));
        const Rect clip = readRect16(_cpu, a.dword(4));
        scrollWindow(a.word(0), signedWord(a.word(1)), signedWord(a.word(2)), a.dword(3) ? &part : nullptr,
                     a.dword(4) ? &clip : nullptr);
        return 0;
    });
    provide(81, "FillRect", {2, 4, 2}, [this](const Arguments &a) -> uint32_t {
        Win16Gdi::DeviceContext *dc = _gdi.context(a.word(0));
        if (dc)
            _gdi.fillWithBrush(*dc, readRect16(_cpu, a.dword(1)), a.word(2));
        return dc != nullptr;
    });
    provide(83, "FrameRect", {2, 4, 2}, [this](const Arguments &a) -> uint32_t {
        Win16Gdi::DeviceContext *dc = _gdi.context(a.word(0));
        if (!dc)
            return 0;
        const Rect r = readRect16(_cpu, a.dword(1));
        for (const Rect &side :
             {Rect(r.left, r.top, r.right, r.top + 1), Rect(r.left, r.bottom - 1, r.right, r.bottom),
              Rect(r.left, r.top, r.left + 1, r.bottom), Rect(r.right - 1, r.top, r.right, r.bottom)})
            _gdi.fillWithBrush(*dc, side, a.word(2));
        return 1;
    });
    provide(82, "InvertRect", {2, 4}, [this](const Arguments &a) -> uint32_t {
        Win16Gdi::DeviceContext *dc = _gdi.context(a.word(0));
        if (dc)
            _gdi.invert(*dc, readRect16(_cpu, a.dword(1)));
        return dc != nullptr;
    });

    // Bars: 0 a window's own across, 1 down, 2 the control itself.
    const auto barOf = [](uint16_t bar) { return bar == 1 ? 1 : 0; };
    provide(62, "SetScrollPos", {2, 2, 2, 2}, [this, barOf](const Arguments &a) -> uint32_t {
        const Window *w = find(a.word(0));
        const int before = w ? w->scrollBars[size_t(barOf(a.word(1)))].position : 0;
        setScroll(a.word(0), barOf(a.word(1)), std::nullopt, signedWord(a.word(2)), a.word(3));
        return uint16_t(before);
    });
    provide(63, "GetScrollPos", {2, 2}, [this, barOf](const Arguments &a) -> uint32_t {
        const Window *w = find(a.word(0));
        return w ? uint16_t(w->scrollBars[size_t(barOf(a.word(1)))].position) : 0;
    });
    provide(64, "SetScrollRange", {2, 2, 2, 2, 2}, [this, barOf](const Arguments &a) -> uint32_t {
        setScroll(a.word(0), barOf(a.word(1)), std::array{signedWord(a.word(2)), signedWord(a.word(3))}, std::nullopt,
                  a.word(4));
        return 0;
    });
    provide(267, "ShowScrollBar", {2, 2, 2}, [this](const Arguments &a) -> uint32_t {
        constexpr uint16_t kControl = 2;
        constexpr uint16_t kBoth = 3;
        Window *w = find(a.word(0));
        if (!w)
            return 0;
        if (a.word(1) == kControl) {
            showWindow(a.word(0), a.word(2) ? 8 : 0);
            return 0;
        }
        const uint32_t bits = a.word(1) == kBoth ? kHScrollBar | kVScrollBar : a.word(1) ? kVScrollBar : kHScrollBar;
        const uint32_t before = std::exchange(w->style, a.word(2) ? w->style | bits : w->style & ~bits);
        if (w->style != before)
            setPosition(a.word(0), 0, {}, kNoMove | kNoSize | kNoOrder | kNoActivate | kFrameChanged);
        return 0;
    });
    provide(65, "GetScrollRange", {2, 2, 4, 4}, [this, barOf](const Arguments &a) -> uint32_t {
        if (const Window *w = find(a.word(0))) {
            const ScrollBar &b = w->scrollBars[size_t(barOf(a.word(1)))];
            _cpu.write16(a.dword(2), uint16_t(b.least));
            _cpu.write16(a.dword(3), uint16_t(b.most));
        }
        return 0;
    });
}

void Win16User::provideInput() {
    provide(17, "GetCursorPos", {4}, [this](const Arguments &a) -> uint32_t {
        writePoint16(_cpu, a.dword(0), _input.empty() ? _pointer : _input.back().at);
        return 0;
    });
    provide(70, "SetCursorPos", {2, 2}, [this](const Arguments &a) -> uint32_t {
        const Point to(signedWord(a.word(0)), signedWord(a.word(1)));
        mouseMove(to);
        if (moveCursor)
            moveCursor(to);
        return 0;
    });
    provide(69, "SetCursor", {2}, [this](const Arguments &a) -> uint32_t {
        const uint16_t before = _cursor;
        setCursor(a.word(0));
        return before;
    });
    provide(173, "LoadCursor", {2, 4},
            [this](const Arguments &a) -> uint32_t { return loadPicture(a.word(0), true, a.dword(1)); });
    provide(174, "LoadIcon", {2, 4},
            [this](const Arguments &a) -> uint32_t { return loadPicture(a.word(0), false, a.dword(1)); });
    provide(458, "DestroyCursor", {2}, [](const Arguments &) { return 1u; }); // kept: the same may be loaded again
    provide(18, "SetCapture", {2}, [this](const Arguments &a) -> uint32_t {
        const uint16_t before = _capture;
        setCapture(find(a.word(0)) ? a.word(0) : uint16_t(0));
        return before;
    });
    provide(19, "ReleaseCapture", {}, [this](const Arguments &) -> uint32_t {
        setCapture(0);
        return 0;
    });
    provide(236, "GetCapture", {}, [this](const Arguments &) -> uint32_t { return _capture; });
    provide(23, "GetFocus", {}, [this](const Arguments &) -> uint32_t { return _focus; });
    provide(60, "GetActiveWindow", {}, [this](const Arguments &) -> uint32_t { return _active; });
    provide(59, "SetActiveWindow", {2}, [this](const Arguments &a) -> uint32_t {
        const uint16_t before = _active;
        activate(a.word(0), false);
        return before;
    });
    provide(22, "SetFocus", {2}, [this](const Arguments &a) -> uint32_t {
        const uint16_t before = _focus;
        setFocus(a.word(0));
        return before;
    });
    provide(106, "GetKeyState", {2}, [this](const Arguments &a) -> uint32_t {
        const uint8_t state = _keys[a.word(0) & 0xff];
        return uint32_t(state & 0x80 ? 0xff80 : 0) | (state & 1);
    });
    provide(249, "GetAsyncKeyState", {2},
            [this](const Arguments &a) -> uint32_t { return _keysNow[a.word(0) & 0xff] & 0x80 ? 0x8000 : 0; });
    provide(186, "SwapMouseButton", {2},
            [this](const Arguments &a) -> uint32_t { return std::exchange(_swapped, a.word(0) != 0); });
    // From a virtual key to its scan code (0) or its character (2), or back (1).
    _process.provide("KEYBOARD", 131, "MapVirtualKey", {2, 2}, [](const Arguments &a) -> uint32_t {
        // The keys by scan code, from Esc to F12.
        static constexpr uint8_t kKeys[] = {
            0x00, 0x1b, '1',  '2',  '3',  '4',  '5',  '6',  '7',  '8',  '9',  '0',  0xbd, 0xbb, 0x08, 0x09, 'Q',  'W',
            'E',  'R',  'T',  'Y',  'U',  'I',  'O',  'P',  0xdb, 0xdd, 0x0d, 0x11, 'A',  'S',  'D',  'F',  'G',  'H',
            'J',  'K',  'L',  0xba, 0xde, 0xc0, 0x10, 0xdc, 'Z',  'X',  'C',  'V',  'B',  'N',  'M',  0xbc, 0xbe, 0xbf,
            0x10, 0x6a, 0x12, 0x20, 0x14, 0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x90, 0x91, 0x24,
            0x26, 0x21, 0x6d, 0x25, 0x0c, 0x27, 0x6b, 0x23, 0x28, 0x22, 0x2d, 0x2e, 0x00, 0x00, 0x00, 0x7a, 0x7b};
        const uint16_t code = a.word(0);
        switch (a.word(1)) {
        case 0: {
            const auto found = std::ranges::find(kKeys, code);
            return code && found != std::end(kKeys) ? uint32_t(found - std::begin(kKeys)) : 0;
        }
        case 1:
            return code < std::size(kKeys) ? kKeys[code] : 0;
        case 2:
            return characterOf(uint8_t(code), false, true);
        default:
            return 0;
        }
    });
}

void Win16User::provideRest() {
    provide(179, "GetSystemMetrics", {2},
            [this](const Arguments &a) -> uint32_t { return metric(a.word(0), _gdi.screen()); });
    provide(180, "GetSysColor", {2},
            [this](const Arguments &a) -> uint32_t { return a.word(0) < _colors.size() ? _colors[a.word(0)] : 0; });
    provide(181, "SetSysColors", {2, 4, 4}, [this](const Arguments &a) -> uint32_t {
        setSystemColors(a.word(0), a.dword(1), a.dword(2));
        return 0;
    });
    provide(104, "MessageBeep", {2}, [this](const Arguments &) -> uint32_t {
        if (beep)
            beep();
        return 1;
    });
    provide(171, "WinHelp", {2, 4, 2, 4},
            [this](const Arguments &a) -> uint32_t { return help && help(a.string(1), a.word(2), a.dword(3)); });
    provide(268, "GlobalAddAtom", {4}, [this](const Arguments &a) -> uint32_t { return atomOf(nameAt(a.dword(0))); });
    provide(269, "GlobalDeleteAtom", {2}, [](const Arguments &) { return 0u; }); // kept: it costs nothing
    // The part that's free, in hundredths, of the memory Windows keeps
    // windows and drawing objects in: here it's never short of any.
    provide(284, "GetFreeSystemResources", {2}, [](const Arguments &) { return 90u; });
    provide(421, "wvsprintf", {4, 4, 4}, [this](const Arguments &a) -> uint32_t {
        const std::string s = format(a.dword(1), a.dword(2));
        if (uint8_t *to = _cpu.at(a.dword(0), uint32_t(s.size() + 1)))
            std::copy_n(s.c_str(), s.size() + 1, to);
        return uint32_t(s.size());
    });
    // wsprintf is a C function: its arguments are on the stack, for the
    // caller to take off, the format's address after the first.
    _process.loader().addFunction("USER", 420, "_wsprintf", [this](Cpu16 &cpu) {
        const FarPointer stack = farPointer(cpu.segment(Cpu16::SS), cpu.get16(Cpu16::SP));
        const std::string s = format(cpu.arg32(4), stack + kReturnAddress + 8);
        if (uint8_t *to = cpu.at(cpu.arg32(0), uint32_t(s.size() + 1)))
            std::copy_n(s.c_str(), s.size() + 1, to);
        cpu.set16(Cpu16::AX, uint16_t(s.size()));
        return uint16_t(0);
    });
    // The character before one, not before the string's start.
    provide(473, "AnsiPrev", {4, 4},
            [](const Arguments &a) -> uint32_t { return a.dword(1) > a.dword(0) ? a.dword(1) - 1 : a.dword(0); });
}

void Win16User::provideRects() {
    provide(76, "PtInRect", {4, 4}, [this](const Arguments &a) -> uint32_t {
        return readRect16(_cpu, a.dword(0)).contains(signedWord(a.dword(1)), signedWord(a.dword(1) >> 16));
    });
    provide(79, "IntersectRect", {4, 4, 4}, [this](const Arguments &a) -> uint32_t {
        Rect r = readRect16(_cpu, a.dword(1));
        r.clip(readRect16(_cpu, a.dword(2)));
        writeRect16(_cpu, a.dword(0), r);
        return !r.isEmpty();
    });
    provide(244, "EqualRect", {4, 4}, [this](const Arguments &a) -> uint32_t {
        return readRect16(_cpu, a.dword(0)) == readRect16(_cpu, a.dword(1));
    });
    provide(72, "SetRect", {4, 2, 2, 2, 2}, [this](const Arguments &a) -> uint32_t {
        for (uint32_t i = 0; i < 4; ++i)
            _cpu.write16(a.dword(0) + i * 2, a.word(1 + i));
        return 0;
    });
    provide(73, "SetRectEmpty", {4}, [this](const Arguments &a) -> uint32_t {
        writeRect16(_cpu, a.dword(0), Rect());
        return 0;
    });
    provide(74, "CopyRect", {4, 4}, [this](const Arguments &a) -> uint32_t {
        writeRect16(_cpu, a.dword(0), readRect16(_cpu, a.dword(1)));
        return 0;
    });
    provide(77, "OffsetRect", {4, 2, 2}, [this](const Arguments &a) -> uint32_t {
        Rect r = readRect16(_cpu, a.dword(0));
        r.translate(signedWord(a.word(1)), signedWord(a.word(2)));
        writeRect16(_cpu, a.dword(0), r);
        return 0;
    });
    provide(78, "InflateRect", {4, 2, 2}, [this](const Arguments &a) -> uint32_t {
        const Rect r = readRect16(_cpu, a.dword(0));
        const int dx = signedWord(a.word(1));
        const int dy = signedWord(a.word(2));
        writeRect16(_cpu, a.dword(0), Rect(r.left - dx, r.top - dy, r.right + dx, r.bottom + dy));
        return 0;
    });
}

} // namespace reluva::x86
