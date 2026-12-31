// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Messages, and which window the player's input goes to.

#include "emulation/x86/win16_block.h"

#include <algorithm>
#include <cstdlib>
#include <string_view>
#include <utility>

namespace reluva::x86 {

using namespace win16;

namespace {

constexpr uint32_t kDoubleClickTime = 500; // milliseconds
constexpr int kDoubleClickReach = 2;       // pixels each way
constexpr uint8_t kDown = 0x80;
constexpr uint8_t kToggled = 1;
constexpr uint16_t kDoubleClicks = 8; // CS_DBLCLKS
constexpr uint16_t kBroadcast = 0xffff;
constexpr size_t kMostPosted = 256;

// The key's bits of lParam above its scan code.
constexpr uint32_t kAltHeld = 1u << 29;
constexpr uint32_t kWasDown = 1u << 30;
constexpr uint32_t kReleased = 1u << 31;

bool isMouse(uint16_t message) {
    return message >= kMouseMove && message <= kMouseLast;
}

// A button's going down; a double click's message is the next but one.
bool isButtonDown(uint16_t message) {
    return message == kLeftDown || message == kRightDown || message == kMiddleDown;
}

// Timers go by the PC's own clock, which ticks every 54.925 ms.
constexpr uint64_t kClockTick = 54925; // microseconds

uint32_t clockTicks(uint32_t milliseconds) {
    return uint32_t(milliseconds * uint64_t(1000) / kClockTick);
}

/** The first millisecond of the clock's tick. */
uint32_t clockTickAt(uint32_t tick) {
    return uint32_t((tick * kClockTick + 999) / 1000);
}

} // namespace

// Calling the program.

uint32_t Win16User::callProcedure(FarPointer procedure, uint16_t instance, const std::vector<uint16_t> &arguments) {
    if (_ending || !procedure)
        return 0;
    const uint16_t ax = _cpu.get16(Cpu16::AX);
    _cpu.set16(Cpu16::AX, instance); // what an exported function's start puts in DS
    uint32_t result = 0;
    const Error e = _cpu.call(procedure, arguments, result);
    _cpu.set16(Cpu16::AX, ax);
    if (e) {
        _ending = true;
        _cpu.abort(e.message);
        return 0;
    }
    return result;
}

uint32_t Win16User::send(uint16_t window, uint16_t message, uint16_t word, uint32_t data) {
    if (window == kBroadcast) {
        for (const uint16_t handle : std::vector<uint16_t>(desktop().children))
            send(handle, message, word, data);
        return 1;
    }
    if (isHooked(kHookCallProcedure)) { // the message, its last part first
        constexpr uint32_t kSize = 10;
        Block block(_process, kSize);
        _cpu.write32(block.at(), data);
        _cpu.write16(block.at(4), word);
        _cpu.write16(block.at(6), message);
        _cpu.write16(block.at(8), window);
        callHooks(kHookCallProcedure, 0, 1, block.at());
    }
    const Window *w = find(window);
    if (!w || !w->procedure)
        return 0;
    return callProcedure(w->procedure, w->instance, {window, message, word, uint16_t(data >> 16), uint16_t(data)});
}

void Win16User::post(uint16_t window, uint16_t message, uint16_t word, uint32_t data) {
    if (window == kBroadcast) {
        for (const uint16_t handle : std::vector<uint16_t>(desktop().children))
            post(handle, message, word, data);
        return;
    }
    if (_posted.size() < kMostPosted)
        _posted.push_back({window, message, word, data, now(), _pointer});
}

uint32_t Win16User::dispatch(const Message &m) {
    if (m.message == kTimer && m.data)
        return callProcedure(m.data, _process.program()->instance,
                             {m.window, m.message, m.word, uint16_t(m.time >> 16), uint16_t(m.time)});
    return send(m.window, m.message, m.word, m.data);
}

// MSG: the window, message and wParam; lParam and the time; the pointer.
void Win16User::writeMessage(FarPointer to, const Message &m) {
    _cpu.write16(to, m.window);
    _cpu.write16(to + 2, m.message);
    _cpu.write16(to + 4, m.word);
    _cpu.write32(to + 6, m.data);
    _cpu.write32(to + 10, m.time);
    writePoint16(_cpu, to + 14, m.at);
}

Win16User::Message Win16User::readMessage(FarPointer from) const {
    return {_cpu.read16(from),     _cpu.read16(from + 2),  _cpu.read16(from + 4),
            _cpu.read32(from + 6), _cpu.read32(from + 10), readPoint16(_cpu, from + 14)};
}

// The queue.

int Win16User::untilNext() {
    int least = -1;
    const auto count = [&](uint32_t due) {
        const int left = std::max(0, int32_t(due - now()));
        least = least < 0 ? left : std::min(least, left);
    };
    for (const Timer &t : _timers)
        count(t.due);
    for (const auto &[handle, w] : _windows)
        if (w->keptTo && int32_t(*w->keptTo - now()) > 0)
            count(*w->keptTo);
    return least;
}

void Win16User::idle(bool wait) {
    if (_ending)
        return;
    if (!pump) {
        if (wait) {
            _ending = true;
            _cpu.abort("The program waits for a message, and nothing gives it any");
        }
        return;
    }
    const size_t posted = _posted.size();
    const int next = watch ? watch() : -1;
    int milliseconds = wait ? untilNext() : 0;
    if (next >= 0)
        milliseconds = milliseconds < 0 ? next : std::min(milliseconds, next);
    pump(wait && _posted.size() == posted, milliseconds);
    _ending = _cpu.isStopping();
}

void Win16User::waitUntil(const std::function<bool()> &so) {
    constexpr int kEvery = 10;
    while (pump && !_ending && !so()) {
        if (watch)
            watch();
        pump(true, kEvery);
        _ending = _cpu.isStopping();
    }
}

uint32_t Win16User::tickCount() {
    idle(false);
    return now();
}

// In Windows' order: posted messages, input, the end, painting, timers.
bool Win16User::nextMessage(Message &m, uint16_t window, uint16_t first, uint16_t last, bool remove, bool leaveInput) {
    const auto wanted = [&](uint16_t to, uint16_t message) {
        return (!window || isWithin(to, window)) && ((!first && !last) || (message >= first && message <= last));
    };
    const auto take = [&](std::deque<Message> &queue) {
        const auto found = std::ranges::find_if(queue, [&](const Message &q) { return wanted(q.window, q.message); });
        if (found == queue.end())
            return false;
        m = *found;
        if (remove)
            queue.erase(found);
        return true;
    };
    if (take(_posted))
        return true;
    // Input the program doesn't want yet waits, with the keys as they were at it.
    const auto takeReady = [&] {
        const auto found =
            std::ranges::find_if(_ready, [&](const Ready &r) { return wanted(r.message.window, r.message.message); });
        if (found == _ready.end())
            return false;
        m = found->message;
        _keys = found->keys;
        if (remove)
            _ready.erase(found);
        return true;
    };
    // One at a time: what it does to the first may decide who gets the next.
    while (!takeReady()) {
        if (_input.empty() || leaveInput || _ending) {
            if (_quit && !_ending) {
                m = {0, kQuit, *_quit, 0, now(), _pointer};
                if (remove)
                    _quit.reset();
                return true;
            }
            const uint16_t painted = firstToPaint(kDesktop);
            if (painted && wanted(painted, kPaint)) {
                m = {painted, kPaint, 0, 0, now(), _pointer};
                return true;
            }
            for (Timer &t : _timers)
                if (int32_t(now() - t.due) >= 0 && wanted(t.window, kTimer)) {
                    m = {t.window, kTimer, t.id, t.procedure, now(), _pointer};
                    // By the clock, however late the program is: what it missed is one message.
                    if (remove)
                        t.due = clockTickAt(clockTicks(t.due) +
                                            ((clockTicks(now()) - clockTicks(t.due)) / t.period + 1) * t.period);
                    return true;
                }
            return false;
        }
        const Input i = _input.front();
        _input.pop_front();
        Message made;
        if (translateInput(i, made))
            _ready.push_back({made, _keysMade});
        else if (_ready.empty())
            _keys = _keysMade;
    }
    return true;
}

// A program that goes on beside its open menu, on its timers, looks for
// messages as it does: what the player does is for the menu all the same. With
// a window opened since, such as a dialog, it's for that.
bool Win16User::isInputTheMenus() const {
    return !_openMenus.empty() && _active == _activeAtMenu;
}

bool Win16User::waitMessage(Message &m, uint16_t window, uint16_t first, uint16_t last) {
    idle(false);
    while (!_ending) {
        if (nextMessage(m, window, first, last, true))
            return true;
        idle(true);
    }
    return false;
}

// For Windows' own loops, as while a menu is open: input as it is, with the
// other messages given out while there's none. `whileHeld` is for loops that
// last until the left button is let go: the program may look for input itself,
// and have had the release.
bool Win16User::nextInput(Input &i, bool whileHeld) {
    idle(false);
    while (!_ending) {
        if (whileHeld && !(_keys[kKeyLeftButton] & kDown)) {
            i = {kLeftUp, kKeyLeftButton, 0, _pointer, now()};
            return true;
        }
        if (!_input.empty()) {
            i = _input.front();
            _input.pop_front();
            takeKeyState(i);
            _pointer = i.at;
            return true;
        }
        Message m;
        if (!_quit && nextMessage(m, 0, 0, 0, true))
            dispatch(m);
        else
            idle(true);
    }
    return false;
}

// Timers.

uint16_t Win16User::setTimer(uint16_t window, uint16_t id, uint32_t period, FarPointer procedure) {
    if (!window) { // with no window, Windows picks the number
        id = 1;
        while (std::ranges::any_of(_timers, [&](const Timer &t) { return !t.window && t.id == id; }))
            ++id;
    }
    killTimer(window, id);
    // Rounded down to the clock's ticks: SimFarm asks for one each millisecond, and counts on 18 a second.
    const uint32_t ticks = std::max<uint32_t>(clockTicks(period), 1);
    _timers.push_back({window, id, ticks, clockTickAt(clockTicks(now()) + ticks), procedure});
    return window ? 1 : id;
}

bool Win16User::killTimer(uint16_t window, uint16_t id) {
    return std::erase_if(_timers, [&](const Timer &t) { return t.window == window && t.id == id; });
}

// Input from the engine.

void Win16User::mouseMove(Point to) {
    // Moves with nothing between them are one.
    if (!_input.empty() && _input.back().message == kMouseMove)
        _input.back().at = to;
    else
        _input.push_back({kMouseMove, 0, 0, to, now()});
}

void Win16User::mouseButton(int button, bool down) {
    if (button < 0 || button > 2)
        return;
    if (_swapped && button < 2)
        button = 1 - button;
    constexpr std::array<uint8_t, 3> kKeys = {kKeyLeftButton, kKeyRightButton, kKeyMiddleButton};
    _keysNow[kKeys[size_t(button)]] = down ? kDown : 0;
    const Point at = _input.empty() ? _pointer : _input.back().at;
    _input.push_back({uint16_t(kLeftDown + button * 3 + (down ? 0 : 1)), kKeys[size_t(button)], 0, at, now()});
}

void Win16User::key(uint8_t virtualKey, uint8_t scanCode, bool down, bool inShortcut) {
    uint8_t &state = _keysNow[virtualKey];
    if (down && !(state & kDown))
        state ^= kToggled;
    state = uint8_t(down ? state | kDown : state & ~kDown);
    const Point at = _input.empty() ? _pointer : _input.back().at;
    _input.push_back({uint16_t(down ? kKeyDown : kKeyUp), virtualKey, scanCode, at, now(), inShortcut});
}

bool Win16User::takesKeys() const {
    const Window *focused = find(_focus);
    return !_openMenus.empty() || (focused && focused->type->name == "EDIT") ||
           std::ranges::any_of(_windows, [](const auto &w) { return w.second->dialog && w.second->style & kVisible; });
}

void Win16User::close() {
    for (const uint16_t handle : desktop().children)
        if (const Window *w = find(handle); w->style & kVisible && !w->owner) {
            post(handle, kSysCommand, kCommandClose, 0);
            return;
        }
}

// For Windows' own loops, which take input as it is.
void Win16User::takeKeyState(const Input &i) {
    makeKeyState(i);
    _keys = _keysMade;
}

void Win16User::makeKeyState(const Input &i) {
    if (!i.key)
        return;
    uint8_t &state = _keysMade[i.key];
    const bool down = isMouse(i.message) ? isButtonDown(i.message) : i.message == kKeyDown;
    if (down && !(state & kDown))
        state ^= kToggled;
    state = uint8_t(down ? state | kDown : state & ~kDown);
}

// The buttons, Shift and Ctrl, as the mouse's messages have them.
uint16_t Win16User::mouseKeys() const {
    uint16_t keys = 0;
    constexpr std::pair<uint8_t, uint16_t> kBits[] = {
        {kKeyLeftButton, 1}, {kKeyRightButton, 2}, {kKeyShift, 4}, {kKeyControl, 8}, {kKeyMiddleButton, 0x10}};
    for (const auto &[key, bit] : kBits)
        if (_keysMade[key] & kDown)
            keys |= bit;
    return keys;
}

// False if no window is to hear of it.
bool Win16User::translateInput(const Input &i, Message &m) {
    const bool wasDown = _keysMade[i.key] & kDown;
    makeKeyState(i);
    _pointer = i.at;
    if (isMouse(i.message))
        return translateMouse(i, m);

    m = {_focus, i.message, i.key, 1u | uint32_t(i.scan) << 16, i.time, i.at};
    const bool down = i.message == kKeyDown;
    const bool alt = _keysMade[kKeyAlt] & kDown;
    if (down && wasDown)
        m.data |= kWasDown;
    if (!down)
        m.data |= kWasDown | kReleased;
    if (alt)
        m.data |= kAltHeld;
    // With Alt, or nothing that has the focus, they're the system's.
    const bool altItself = i.key == kKeyAlt;
    if ((alt && !(_keysMade[kKeyControl] & kDown)) || altItself || i.key == kKeyF10 || !_focus) {
        if (altItself && !down && (!_altAlone || i.inShortcut))
            m.message = kKeyUp; // it was held for something else
        else
            m.message = down ? kSysKeyDown : kSysKeyUp;
    }
    _altAlone = altItself && down ? true : altItself && _altAlone;
    if (!m.window)
        m.window = _active;
    return m.window;
}

bool Win16User::translateMouse(const Input &i, Message &m) {
    m = {_capture, i.message, mouseKeys(), 0, i.time, i.at};
    const bool down = isButtonDown(i.message);
    if (down)
        _altAlone = false;
    int hit = kHitClient;
    if (!_capture) {
        m.window = windowFrom(i.at);
        const uint32_t at = wordPair(i.at.x, i.at.y);
        // Who has it may say it's for the window below.
        while (m.window != kDesktop) {
            hit = signedWord(send(m.window, kNcHitTest, 0, at));
            const Window *w = find(m.window);
            if (hit != kHitTransparent || !w)
                break;
            m.window = w->parent;
        }
        if (m.window == kDesktop || !find(m.window)) {
            // Nobody's, or a disabled window's, such as a dialog's owner.
            setCursor(0x7f00);
            if (down && beep && std::ranges::any_of(desktop().children, [&](uint16_t h) {
                    return find(h)->style & kVisible && find(h)->frame.contains(i.at);
                }))
                beep();
            return false;
        }
        if (down) // those it's in hear of the click, from their own corners
            for (const Window *w = find(m.window); w && w->style & kChild && !(w->extended & kNoParentNotifyEx);
                 w = find(w->parent))
                if (const Window *above = find(w->parent))
                    send(above->handle, kParentNotify, i.message,
                         wordPair(i.at.x - above->client.left, i.at.y - above->client.top));
        if (!find(m.window))
            return false;
        if (down && topLevel(m.window) != _active) {
            constexpr uint32_t kActivateAndEat = 2;
            constexpr uint32_t kNoActivateAnswer = 3;
            const uint16_t top = topLevel(m.window);
            const uint32_t answer = send(m.window, kMouseActivate, top, wordPair(hit, i.message)) & 0xffff;
            if (answer < kNoActivateAnswer) // 0 and 1 too
                activate(top, true);
            if (answer == kActivateAndEat || answer == kActivateAndEat + 2)
                return false;
        }
        if (!find(m.window))
            return false;
        send(m.window, kSetCursor, m.window, wordPair(hit, i.message));
    }
    const Window *w = find(m.window);
    if (!w)
        return false;
    // The second of two clicks on one place is another message.
    if (down) {
        const bool twice = _lastDown.message == i.message && _lastDownWindow == m.window &&
                           i.time - _lastDown.time <= kDoubleClickTime &&
                           std::abs(i.at.x - _lastDown.at.x) <= kDoubleClickReach &&
                           std::abs(i.at.y - _lastDown.at.y) <= kDoubleClickReach;
        if (twice && (hit != kHitClient || w->type->style & kDoubleClicks))
            m.message = uint16_t(m.message + 2);
        _lastDown = i;
        if (twice)
            _lastDown.message = 0; // a third starts again
        _lastDownWindow = m.window;
    }
    if (hit == kHitClient) {
        m.data = wordPair(i.at.x - w->client.left, i.at.y - w->client.top);
    } else {
        m.message = uint16_t(m.message - kMouseMove + kNcMouseMove);
        m.word = uint16_t(hit);
        m.data = wordPair(i.at.x, i.at.y);
    }
    return true;
}

// WM_CHAR or WM_SYSCHAR for a key that stands for one, by an American keyboard.
void Win16User::translateKey(const Message &m) {
    if (m.message != kKeyDown && m.message != kSysKeyDown)
        return;
    uint8_t c = characterOf(uint8_t(m.word), _keys[kKeyShift] & kDown, _keys[kKeyCapsLock] & kToggled);
    if (!c)
        return;
    if (_keys[kKeyControl] & kDown) {
        const auto letter = uint8_t(c & 0xdf);
        if (letter >= 'A' && letter <= 'Z')
            c = uint8_t(letter - 'A' + 1);
        else if (c >= '0' && c <= '9')
            return;
    }
    const auto message = uint16_t(m.message == kKeyDown ? kCharacter : kSysCharacter);
    _posted.push_front({m.window, message, c, m.data, m.time, m.at});
}

uint8_t Win16User::characterOf(uint8_t key, bool shift, bool capsLock) {
    if (key >= 'A' && key <= 'Z')
        return uint8_t(shift != capsLock ? key : key + ('a' - 'A'));
    if (key >= '0' && key <= '9')
        return uint8_t(shift ? ")!@#$%^&*("[key - '0'] : key);
    constexpr uint8_t kNumpad0 = 0x60;
    constexpr uint8_t kNumpad9 = 0x69;
    constexpr uint8_t kMultiply = 0x6a;
    constexpr uint8_t kDivide = 0x6f;
    if (key >= kNumpad0 && key <= kNumpad9)
        return uint8_t(key - kNumpad0 + '0');
    if (key >= kMultiply && key <= kDivide)
        return uint8_t("*+\0-./"[key - kMultiply]);
    constexpr uint8_t kFirstSign = 0xba; // VK_OEM_1, and those after it
    constexpr std::string_view kSigns = ";=,-./`";
    constexpr std::string_view kShiftedSigns = ":+<_>?~";
    constexpr uint8_t kFirstBracket = 0xdb;
    constexpr std::string_view kBrackets = "[\\]'";
    constexpr std::string_view kShiftedBrackets = "{|}\"";
    if (key >= kFirstSign && key < kFirstSign + kSigns.size())
        return uint8_t((shift ? kShiftedSigns : kSigns)[key - kFirstSign]);
    if (key >= kFirstBracket && key < kFirstBracket + kBrackets.size())
        return uint8_t((shift ? kShiftedBrackets : kBrackets)[key - kFirstBracket]);
    switch (key) {
    case kKeySpace:
    case kKeyBackspace:
    case kKeyTab:
    case kKeyEnter:
    case kKeyEscape:
        return key;
    default:
        return 0;
    }
}

// Who's in front, and who hears the keys.

void Win16User::activate(uint16_t window, bool byMouse) {
    const Window *w = find(window);
    if (window == _active || !w || w->style & (kDisabled | kChild) || !(w->style & kVisible))
        return;
    const uint16_t before = std::exchange(_active, window);
    find(window)->lastPopup = 0;
    for (Window *above = find(w->owner); above; above = find(above->owner))
        above->lastPopup = window;
    if (Window *old = find(before)) {
        if (isWithin(_focus, before))
            old->lastFocus = _focus;
        send(before, kNcActivate, 0, 0);
        send(before, kActivate, 0, wordPair(window, old->style & kMinimized ? 1 : 0));
    }
    if (_active != window || !find(window))
        return;
    if (!before) {
        send(window, kActivateApp, 1, 0);
        send(window, kQueryNewPalette, 0, 0);
    }
    if (desktop().children.front() != window)
        setPosition(window, kFront, {}, kNoMove | kNoSize | kNoActivate);
    if (!find(window))
        return;
    send(window, kNcActivate, 1, 0);
    if (find(window))
        send(window, kActivate, byMouse ? 2 : 1, wordPair(before, find(window)->style & kMinimized ? 1 : 0));
    // DefWindowProc gives it the focus; SimFarm keeps the message to itself, and expects keys.
    if (_active == window && find(window) && !(find(window)->style & kMinimized) && !isWithin(_focus, window))
        setFocus(window);
}

void Win16User::setFocus(uint16_t window) {
    if (window == _focus || (window && !find(window)))
        return;
    if (window && topLevel(window) != _active)
        activate(topLevel(window), false);
    if (window == _focus)
        return;
    const uint16_t before = std::exchange(_focus, window);
    if (find(before))
        send(before, kKillFocus, window, 0);
    if (_focus == window && window)
        send(window, win16::kSetFocus, before, 0);
}

void Win16User::setCursor(uint16_t cursor) {
    if (std::exchange(_cursor, cursor) == cursor || !showCursor)
        return;
    const auto found = _pictures.find(cursor);
    if (!cursor)
        showCursor(std::nullopt);
    else
        showCursor(found == _pictures.end() ? Cursor() : found->second.cursor());
}

} // namespace reluva::x86
