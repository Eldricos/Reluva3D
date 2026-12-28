// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/ui/controls.h"

#include <algorithm>

namespace reluva::newworlds {

namespace {

// An input as the game reads it: a key with its modifiers, a mouse button
// (with modifiers: Ctrl and a button zoom in play), or the wheel.
struct Native {
    uint32_t key = 0;
    uint16_t mods = 0;
    MouseButton button = MouseButton::kNone;
    int wheel = 0;
};

Native keyIn(uint32_t key, uint16_t mods = 0) {
    return {key, mods, MouseButton::kNone, 0};
}
Native buttonIn(MouseButton button, uint16_t mods = 0) {
    return {0, mods, button, 0};
}
Native wheelIn(int wheel) {
    return {0, 0, MouseButton::kNone, wheel};
}

struct Control {
    const char *context;
    std::string id;
    std::string label;
    std::vector<Native> natives; // the first is the one sent
    bool named = true;           // false: Game Controls has no token for its inputs
};

// Game Controls' name for a key (input_actions.cpp's keyCode, backwards).
std::string keyName(uint32_t key) {
    if (key >= 'a' && key <= 'z')
        return std::string(1, char(key - 'a' + 'A'));
    if (key >= '0' && key <= '9')
        return std::string(1, char(key));
    if (key >= key::kKp0 && key <= key::kKp0 + 9)
        return "Keypad" + std::to_string(key - key::kKp0);
    if (key >= key::kF1 && key < key::kF1 + 12)
        return "F" + std::to_string(key - key::kF1 + 1);
    switch (key) {
    case key::kSpace:
        return "Space";
    case key::kReturn:
        return "Enter";
    case key::kTab:
        return "Tab";
    case key::kEscape:
        return "Escape";
    case key::kUp:
        return "UpArrow";
    case key::kDown:
        return "DownArrow";
    case key::kLeft:
        return "LeftArrow";
    case key::kRight:
        return "RightArrow";
    case key::kHome:
        return "Home";
    case key::kPageUp:
        return "PageUp";
    case key::kPageDown:
        return "PageDown";
    case key::kKpPeriod:
        return "KeypadDecimal";
    case key::kKpEnter:
        return "KeypadEnter";
    case '.':
        return "Period";
    default:
        return {};
    }
}

std::string token(const Native &n) {
    if (n.wheel)
        return n.wheel > 0 ? "wheel:up" : "wheel:down";
    if (n.button != MouseButton::kNone)
        return n.button == MouseButton::kLeft ? "mouse:left" : "mouse:right";
    std::string t = "key:";
    if (n.mods & keymod::kCtrl)
        t += "Ctrl+";
    if (n.mods & keymod::kShift)
        t += "Shift+";
    if (n.mods & keymod::kAlt)
        t += "Alt+";
    return t + keyName(n.key);
}

// The game's controls, where its code reads them: the front end
// (front_end.cpp), the movies (movie_player.cpp), a run's screens round
// play (Mission::handleEvent) and play (mission_input.cpp, and the camera's
// keys, world_camera.cpp).
const std::vector<Control> &controls() {
    static const std::vector<Control> kControls = [] {
        using namespace key;
        constexpr uint16_t kCtrl = keymod::kCtrl;
        constexpr uint16_t kShift = keymod::kShift;
        constexpr uint16_t kAlt = keymod::kAlt;
        std::vector<Control> c = {
            {"menus", "back", "Back or Exit", {keyIn(kEscape)}},
            {"menus", "previous", "Previous Mission", {keyIn(kUp)}},
            {"menus", "next", "Next Mission", {keyIn(kDown)}},
            {"menus", "press", "Press Button", {keyIn(kReturn)}},
            {"menus", "click", "Left Mouse Button", {buttonIn(MouseButton::kLeft)}},
            {"menus", "scroll_up", "Scroll Up", {wheelIn(1)}},
            {"menus", "scroll_down", "Scroll Down", {wheelIn(-1)}},
            {"movies", "skip", "Skip Movie", {keyIn(kEscape), keyIn('.'), keyIn(kKpPeriod)}},
            {"movies", "pause", "Pause Movie", {keyIn(kSpace)}},
            {"movies", "resume", "Resume Movie", {keyIn(kReturn), keyIn(kKpEnter)}},
            {"briefing", "leave", "Leave Mission", {keyIn(kEscape)}},
            {"briefing", "next", "Next or Continue", {keyIn(kReturn)}},
            {"briefing", "click", "Left Mouse Button", {buttonIn(MouseButton::kLeft)}},
            {"play", "select", "Left Mouse Button", {buttonIn(MouseButton::kLeft)}},
            {"play", "cancel", "Right Mouse Button", {buttonIn(MouseButton::kRight)}},
            {"play", "zoom_in_here", "Zoom In at Pointer", {buttonIn(MouseButton::kLeft, kCtrl)}, false},
            {"play", "zoom_out_here", "Zoom Out at Pointer", {buttonIn(MouseButton::kRight, kCtrl)}, false},
            {"play", "wheel_in", "Zoom In (Wheel)", {wheelIn(1)}},
            {"play", "wheel_out", "Zoom Out (Wheel)", {wheelIn(-1)}},
            {"play", "close", "Close Panel or Quit Mission", {keyIn(kEscape)}},
            {"play", "quit_now", "Quit Mission at Once", {keyIn('x', kCtrl)}},
            {"play", "forward", "Camera Forward", {keyIn(kUp)}},
            {"play", "back", "Camera Back", {keyIn(kDown)}},
            {"play", "left", "Camera Left", {keyIn(kLeft)}},
            {"play", "right", "Camera Right", {keyIn(kRight)}},
            {"play", "turn_left", "Turn Left", {keyIn(kKp0 + 4)}},
            {"play", "turn_right", "Turn Right", {keyIn(kKp0 + 6)}},
            {"play", "zoom_in", "Zoom In", {keyIn(kKp0 + 8)}},
            {"play", "zoom_out", "Zoom Out", {keyIn(kKp0 + 2)}},
            {"play", "raise", "Raise Camera", {keyIn(kKp0 + 7)}},
            {"play", "lower", "Lower Camera", {keyIn(kKp0 + 1)}},
            {"play", "tilt_up", "Tilt Up", {keyIn(kKp0 + 9), keyIn(kPageUp)}},
            {"play", "tilt_down", "Tilt Down", {keyIn(kKp0 + 3), keyIn(kPageDown)}},
            {"play", "about_face", "About Face", {keyIn(kKp0 + 5)}},
            {"play", "camera_3d", "Full 3D Camera", {keyIn(kF1)}},
            {"play", "camera_isometric", "Isometric Camera", {keyIn(kF1 + 1)}},
            {"play", "camera_close", "Close-Up Isometric Camera", {keyIn(kF1 + 2)}},
            {"play", "next_camera", "Next Camera", {keyIn('q')}},
            {"play", "mark_camera", "Record Camera Position", {keyIn('z')}},
            {"play", "recall_camera", "Recall Camera Position", {keyIn('x')}},
            {"play", "tricorder", "Full Screen Tricorder", {keyIn(kTab)}},
            {"play", "interface", "Interface On or Off", {keyIn('i')}},
            {"play", "alert", "Jump to Last Alert", {keyIn(kSpace)}},
            {"play", "hub", "Jump to Colony Hub", {keyIn(kHome)}},
            {"play", "next_building", "Next Building", {keyIn('b', kShift), keyIn('b', kCtrl)}},
            {"play", "next_vehicle", "Next Vehicle", {keyIn('v', kShift), keyIn('v', kCtrl)}},
            {"play", "build_menu", "Building Menu", {keyIn('b')}},
            {"play", "vehicle_menu", "Vehicle Menu", {keyIn('v')}},
            {"play", "research_menu", "Research Menu", {keyIn('r')}},
            {"play", "colony", "Colony Details", {keyIn('c')}},
            {"play", "all_apcs", "Select All APCs", {keyIn('a')}},
            {"play", "all_scouts", "Select All Ground Scouts", {keyIn('g')}},
            {"play", "all_science", "Select All Science Vehicles", {keyIn('s')}},
            {"play", "all_tanks", "Select All Tanks", {keyIn('t')}},
            {"play", "all_artillery", "Select All Photon Artillery", {keyIn('p')}},
            {"play", "science_scan", "Science Scan", {keyIn('s', kAlt)}},
            {"play", "medical_scan", "Medical Scan", {keyIn('m', kAlt)}},
            {"play", "engineering_scan", "Engineering Scan", {keyIn('e', kAlt)}},
            {"play", "capture", "Capture", {keyIn('c', kAlt)}},
            {"play", "assault", "Attack Move or Assault", {keyIn('a', kAlt)}},
            {"play", "protect", "Protect", {keyIn('p', kAlt)}},
            {"play", "rally", "Back to Rally Point", {keyIn('y')}},
            {"play", "board", "Take Officers Aboard", {keyIn('o')}},
            {"play", "disembark", "Put Officers Down", {keyIn('o', kShift)}},
        };
        // The digits: battle groups 1-5 (and the menus' items while one is
        // open), the menus' items 6-10 (0 the tenth).
        for (int n = 1; n <= 10; ++n) {
            const uint32_t digit = uint32_t('0' + n % 10);
            const std::string d = std::to_string(n % 10);
            c.push_back({"play",
                         "digit_" + d,
                         n <= 5 ? "Select Group " + d + " or Menu Item " + d : "Menu Item " + std::to_string(n),
                         {keyIn(digit)}});
        }
        for (int n = 1; n <= 5; ++n) {
            const std::string d = std::to_string(n);
            c.push_back({"play", "set_group_" + d, "Set Group " + d, {keyIn(uint32_t('0' + n), kCtrl)}});
            c.push_back({"play", "jump_group_" + d, "Jump to Group " + d, {keyIn(uint32_t('0' + n), kShift)}});
        }
        return c;
    }();
    return kControls;
}

Event nativeEvent(const Native &n, bool down, int x, int y) {
    Event e;
    e.mods = n.mods;
    e.mouseX = x, e.mouseY = y;
    if (n.wheel) {
        e.type = EventType::kMouseWheel;
        e.wheelY = n.wheel;
    } else if (n.button != MouseButton::kNone) {
        e.type = down ? EventType::kMouseDown : EventType::kMouseUp;
        e.button = n.button;
        e.clicks = 1;
    } else {
        e.type = down ? EventType::kKeyDown : EventType::kKeyUp;
        e.key = n.key;
    }
    return e;
}

// As the system's double click: a second press of a mouse button this
// soon after the first.
constexpr uint64_t kDoubleClickMs = 500;

bool isModifier(uint32_t k) {
    return k == key::kLShift || k == key::kRShift || k == key::kLCtrl || k == key::kRCtrl || k == key::kLAlt ||
           k == key::kRAlt;
}

} // namespace

std::vector<input::Action> controlActions() {
    std::vector<input::Action> out;
    for (const Control &c : controls()) {
        input::Action a;
        a.context = c.context;
        a.id = c.id;
        a.label = c.label;
        if (c.named)
            for (const Native &n : c.natives)
                a.defaultBindings.push_back(token(n));
        out.push_back(std::move(a));
    }
    return out;
}

void Controls::configure(const std::map<std::string, std::string> &settings) {
    _actions = controlActions();
    _moved.clear();
    _blockedKeys.clear();
    _blockedButtons.clear();
    std::map<std::string, std::string> overrides;
    std::vector<input::Action> held;
    const std::vector<Control> &table = controls();
    for (size_t i = 0; i < _actions.size(); ++i) {
        const input::Action &a = _actions[i];
        const auto it = settings.find(input::bindingKey(a));
        if (it == settings.end())
            continue;
        std::vector<std::string> bound;
        for (const std::string &t : input::bindings(it->second))
            if (input::validBinding(t))
                bound.push_back(t);
        const std::vector<std::string> &own = a.defaultBindings;
        if (bound == own)
            continue;
        // The inputs the game reads for it that it keeps pass as they are;
        // the others it no longer has, and the new ones, are held back.
        std::vector<std::string> added;
        for (const std::string &t : bound)
            if (std::find(own.begin(), own.end(), t) == own.end())
                added.push_back(t);
        std::vector<std::string> blocked = added;
        for (const std::string &t : own)
            if (std::find(bound.begin(), bound.end(), t) == bound.end())
                blocked.push_back(t);
        for (const std::string &t : blocked)
            held.push_back({"b" + std::to_string(held.size()), "", a.context, {t}});
        overrides[input::bindingKey(a)] = input::encodeBindings(added);
        Moved m;
        m.action = &a;
        m.down = nativeEvent(table[i].natives.front(), true, 0, 0);
        _moved.push_back(m);
    }
    std::vector<input::Action> moved;
    for (const Moved &m : _moved)
        moved.push_back(*m.action);
    _input.configure(moved, overrides);
    _heldBack = held.size();
    _blocked.configure(held, {});
    _input.setContext(_context);
    _blocked.setContext(_context);
}

void Controls::release(Moved &m, std::vector<Event> &out) const {
    if (!m.held)
        return;
    m.held = false;
    if (m.down.type == EventType::kMouseWheel)
        return;
    Event up = m.down;
    up.type = m.down.type == EventType::kKeyDown ? EventType::kKeyUp : EventType::kMouseUp;
    up.mouseX = _mouseX, up.mouseY = _mouseY;
    up.clicks = 0;
    out.push_back(up);
}

void Controls::setContext(const std::string &context, std::vector<Event> &out) {
    if (context == _context)
        return;
    for (Moved &m : _moved)
        release(m, out);
    _context = context;
    _input.setContext(context);
    _blocked.setContext(context);
    _blockedKeys.clear();
    _blockedButtons.clear();
}

std::set<std::string> Controls::heldBack() const {
    std::set<std::string> on;
    for (size_t i = 0; i < _heldBack; ++i)
        if (const std::string id = "b" + std::to_string(i); _blocked.value(id) != 0)
            on.insert(id);
    return on;
}

void Controls::edges(uint64_t nowMs, std::vector<Event> &out) {
    for (Moved &m : _moved) {
        if (m.action->context != _context)
            continue;
        const bool down = _input.value(m.action->id) != 0;
        if (down == m.held)
            continue;
        if (!down) {
            release(m, out);
            continue;
        }
        m.held = true;
        Event e = m.down;
        e.mouseX = _mouseX, e.mouseY = _mouseY;
        if (e.type == EventType::kMouseDown) {
            e.clicks = m.pressedMs && nowMs - m.pressedMs < kDoubleClickMs ? 2 : 1;
            m.pressedMs = e.clicks == 2 ? 0 : nowMs;
        }
        out.push_back(e);
    }
}

void Controls::event(const Event &ev, uint64_t nowMs, std::vector<Event> &out) {
    if (ev.type == EventType::kMouseMove || ev.type == EventType::kMouseDown || ev.type == EventType::kMouseUp ||
        ev.type == EventType::kMouseWheel)
        _mouseX = ev.mouseX, _mouseY = ev.mouseY;
    // (A controller is read by poll(): its events, which the game doesn't
    // read, pass as they are.)
    if (!active() || ev.type == EventType::kJoyButtonDown || ev.type == EventType::kJoyButtonUp ||
        ev.type == EventType::kJoyAxis || ev.type == EventType::kJoyHat || ev.type == EventType::kJoyRemoved) {
        out.push_back(ev);
        return;
    }
    if (ev.type == EventType::kFocusLost) {
        // Everything let go, as the game lets go of its own keys.
        for (Moved &m : _moved)
            release(m, out);
        _input.event(ev);
        _blocked.event(ev);
        _blockedKeys.clear();
        _blockedButtons.clear();
        out.push_back(ev);
        return;
    }
    // An input held back: its press newly turns on one of _blocked's
    // actions (by the resolver's own rules for keys and their modifiers);
    // its release and repeats follow its press.
    bool pass = true;
    const bool keyDown = ev.type == EventType::kKeyDown;
    const bool press = (keyDown && !ev.repeat) || ev.type == EventType::kMouseDown || ev.type == EventType::kMouseWheel;
    const std::set<std::string> before = press ? heldBack() : std::set<std::string>{};
    _input.event(ev);
    _blocked.event(ev);
    if (press && !(keyDown && isModifier(ev.key))) {
        const std::set<std::string> after = heldBack();
        pass = std::all_of(after.begin(), after.end(), [&](const std::string &id) { return before.count(id) != 0; });
    }
    if (keyDown) {
        if (ev.repeat)
            pass = !_blockedKeys.count(ev.key);
        else if (!pass)
            _blockedKeys.insert(ev.key);
    } else if (ev.type == EventType::kKeyUp) {
        pass = _blockedKeys.erase(ev.key) == 0;
    } else if (ev.type == EventType::kMouseDown) {
        if (!pass)
            _blockedButtons.insert(int(ev.button));
    } else if (ev.type == EventType::kMouseUp) {
        pass = _blockedButtons.erase(int(ev.button)) == 0;
    }
    if (pass)
        out.push_back(ev);
    edges(nowMs, out);
    if (ev.type == EventType::kMouseWheel) {
        // A turn of the wheel is a press and a release at once.
        _input.clearWheel();
        _blocked.clearWheel();
        edges(nowMs, out);
    }
}

void Controls::poll(const GamepadState *pad, uint64_t nowMs, std::vector<Event> &out) {
    if (!active())
        return;
    _input.controller(0, pad);
    edges(nowMs, out);
    _input.beginFrame();
}

} // namespace reluva::newworlds
