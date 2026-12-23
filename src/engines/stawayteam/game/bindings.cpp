// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stawayteam/game/bindings.h"

#include "common/system.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace reluva::stawayteam {

namespace {

// The joystick's bits past its 24 buttons, as JoystickDirections numbers
// them: the hat's left, right, up and down, then the stick's.
const char *const kDirectionTokens[] = {"hat:left",   "hat:right",  "hat:up",     "hat:down",
                                        "joyaxis:0-", "joyaxis:0+", "joyaxis:1-", "joyaxis:1+"};
// The mouse's bits (Binding::mouse) with tokens. The left and right
// buttons are the map's Move and Action buttons, never an action's.
const std::pair<int, const char *> kMouseTokens[] = {{4, "mouse:middle"}, {8, "wheel:down"}, {16, "wheel:up"}};
// What the keyboard screen holds a key with, as Ctrl, Shift and Alt are told.
const std::pair<int, const char *> kModifiers[] = {{0x1d, "Ctrl+"}, {0x2a, "Shift+"}, {0x38, "Alt+"}};

// The launcher's name for an action: the game's, each word of it begun
// with a capital ("Skip In-game Movie" Skip In-Game Movie).
std::string labelOf(const char *name) {
    std::string out = name;
    for (size_t i = 1; i < out.size(); ++i)
        if (out[i - 1] == '-')
            out[i] = char(std::toupper(static_cast<unsigned char>(out[i])));
    return out;
}

std::string contextOf(const char *category) {
    std::string out;
    for (const char *c = category; *c; ++c)
        out += char(std::tolower(static_cast<unsigned char>(*c)));
    return out;
}

// An action's id: its name in lower case, words joined by "_" ("Chat
// (Network Only)" chat_network_only).
std::string idOf(const char *name) {
    std::string out;
    for (const char *c = name; *c; ++c) {
        const auto ch = static_cast<unsigned char>(*c);
        if (std::isalnum(ch))
            out += char(std::tolower(ch));
        else if (!out.empty() && out.back() != '_')
            out += '_';
    }
    while (!out.empty() && out.back() == '_')
        out.pop_back();
    return out;
}

int tokenScan(const std::string &name) {
    for (int code = 1; code < 0x200; ++code)
        if (scanToken(code) == "key:" + name)
            return code;
    return 0;
}

} // namespace

std::vector<input::Action> launcherActions() {
    std::vector<input::Action> out;
    for (const Action &action : gameActions()) {
        input::Action a{idOf(action.name), labelOf(action.name), contextOf(action.category), {}};
        a.defaultBindings = bindingTokens(action.defaults).value_or(std::vector<std::string>{});
        // The game lets no two actions share an input (0x484f00), whichever tab.
        a.exclusive = true;
        a.conflictContext = "map";
        out.push_back(std::move(a));
    }
    return out;
}

std::string scanToken(int code) {
    static const std::map<int, std::string> kTokens = [] {
        std::map<int, std::string> t;
        const int letters[26] = {0x1e, 0x30, 0x2e, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32,
                                 0x31, 0x18, 0x19, 0x10, 0x13, 0x1f, 0x14, 0x16, 0x2f, 0x11, 0x2d, 0x15, 0x2c};
        for (int i = 0; i < 26; ++i)
            t[letters[i]] = std::string("key:") + char('A' + i);
        for (int digit = 0; digit < 10; ++digit)
            t[digit ? 1 + digit : 0x0b] = "key:" + std::to_string(digit);
        for (int n = 0; n < 10; ++n)
            t[0x3b + n] = "key:F" + std::to_string(n + 1);
        t[0x57] = "key:F11";
        t[0x58] = "key:F12";
        const int keypad[10] = {0x52, 0x4f, 0x50, 0x51, 0x4b, 0x4c, 0x4d, 0x47, 0x48, 0x49};
        for (int digit = 0; digit < 10; ++digit)
            t[keypad[digit]] = "key:Keypad" + std::to_string(digit);
        // Esc is the game's menu, and the rest (; ' ` \, the locks) the
        // launcher has no names for.
        const std::pair<int, const char *> named[] = {
            {0x39, "Space"},          {0x1c, "Enter"},          {0x0f, "Tab"},
            {0x0e, "Backspace"},      {0x148, "UpArrow"},       {0x150, "DownArrow"},
            {0x14b, "LeftArrow"},     {0x14d, "RightArrow"},    {0x147, "Home"},
            {0x14f, "End"},           {0x149, "PageUp"},        {0x151, "PageDown"},
            {0x152, "Insert"},        {0x153, "Delete"},        {0x2a, "LeftShift"},
            {0x36, "RightShift"},     {0x1d, "LeftCtrl"},       {0x11d, "RightCtrl"},
            {0x38, "LeftAlt"},        {0x138, "RightAlt"},      {0x33, "Comma"},
            {0x34, "Period"},         {0x0c, "Minus"},          {0x0d, "Equal"},
            {0x35, "Slash"},          {0x1a, "LeftBracket"},    {0x1b, "RightBracket"},
            {0x53, "KeypadDecimal"},  {0x11c, "KeypadEnter"},   {0x4e, "KeypadAdd"},
            {0x4a, "KeypadSubtract"}, {0x37, "KeypadMultiply"}, {0x135, "KeypadDivide"},
        };
        for (const auto &[scan, name] : named)
            t[scan] = std::string("key:") + name;
        return t;
    }();
    const auto it = kTokens.find(code);
    return it == kTokens.end() ? std::string() : it->second;
}

std::optional<std::vector<std::string>> bindingTokens(const Binding &b) {
    std::vector<std::string> out;
    if (b.key) {
        std::string token = scanToken(b.key);
        if (token.empty())
            return std::nullopt;
        if (b.modifier) {
            const auto *held = std::find_if(std::begin(kModifiers), std::end(kModifiers),
                                            [&](const auto &m) { return m.first == b.modifier; });
            if (held == std::end(kModifiers))
                return std::nullopt;
            token.insert(4, held->second);
        }
        out.push_back(token);
    } else if (b.modifier) {
        return std::nullopt;
    }
    int mouse = b.mouse;
    for (const auto &[bit, token] : kMouseTokens)
        if (mouse & bit) {
            out.emplace_back(token);
            mouse &= ~bit;
        }
    if (mouse)
        return std::nullopt;
    for (int bit = 0; bit < 32; ++bit)
        if (unsigned(b.joystick) & (1u << unsigned(bit)))
            out.push_back(bit < JoystickDirections::kFirstButton
                              ? "joybutton:" + std::to_string(bit)
                              : std::string(kDirectionTokens[bit - JoystickDirections::kFirstButton]));
    return out;
}

std::optional<Binding> tokensBinding(const std::vector<std::string> &tokens) {
    Binding b;
    for (const std::string &token : tokens) {
        if (token.starts_with("key:")) {
            if (b.key)
                return std::nullopt;
            std::string name = token.substr(4);
            for (const auto &[code, prefix] : kModifiers)
                if (name.starts_with(prefix) && !b.modifier) {
                    b.modifier = code;
                    name.erase(0, std::string(prefix).size());
                }
            b.key = tokenScan(name);
            if (!b.key || reservedKey(b.key))
                return std::nullopt;
            continue;
        }
        const auto *mouse = std::find_if(std::begin(kMouseTokens), std::end(kMouseTokens),
                                         [&](const auto &m) { return token == m.second; });
        if (mouse != std::end(kMouseTokens)) {
            b.mouse |= mouse->first;
            continue;
        }
        int bit = -1;
        if (token.starts_with("joybutton:")) {
            const int n = std::atoi(token.c_str() + 10);
            if (token == "joybutton:" + std::to_string(n) && n >= 0 && n < JoystickDirections::kFirstButton)
                bit = n;
        }
        for (int i = 0; i < int(std::size(kDirectionTokens)); ++i)
            if (token == kDirectionTokens[i])
                bit = JoystickDirections::kFirstButton + i;
        if (bit < 0)
            return std::nullopt;
        b.joystick = int(unsigned(b.joystick) | (1u << unsigned(bit)));
    }
    return b;
}

OptionsBindingAdapter::OptionsBindingAdapter(std::filesystem::path file) : _path(std::move(file)) {
    _readable = !_path.empty() && !_file.load(_path);
}

input::BindingSnapshot OptionsBindingAdapter::readBindings() const {
    if (!_readable || !_file.fileUnchanged())
        return {};
    Controls controls;
    controls.load(_file);
    const auto actions = launcherActions();
    input::BindingSnapshot out;
    for (size_t i = 0; i < actions.size(); ++i)
        if (auto tokens = bindingTokens(controls.binding(i)))
            out[input::bindingKey(actions[i])] = std::move(*tokens);
    return out;
}

bool OptionsBindingAdapter::storageUnchanged() const {
    return _readable && _file.fileUnchanged();
}

bool OptionsBindingAdapter::prepare(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes,
                                    Config &out) const {
    if (!storageUnchanged() || readBindings() != expected)
        return false;
    out = _file;
    Controls controls;
    controls.load(out);
    const auto actions = launcherActions();
    for (const auto &[key, tokens] : changes) {
        const auto it = std::find_if(actions.begin(), actions.end(),
                                     [&](const input::Action &a) { return input::bindingKey(a) == key; });
        if (it == actions.end() || !expected.count(key) || !input::validBindingList(tokens))
            return false;
        const auto binding = tokensBinding(tokens);
        if (!binding)
            return false;
        controls.set(size_t(it - actions.begin()), *binding);
    }
    // The keyboard screen lets no two actions share a key, a button or the
    // wheel; nor may the file it reads.
    for (size_t i = 0; i < actions.size(); ++i)
        for (size_t j = i + 1; j < actions.size(); ++j) {
            const Binding &a = controls.binding(i);
            const Binding &b = controls.binding(j);
            if ((a.key && a.key == b.key && a.modifier == b.modifier) || (a.mouse & b.mouse) ||
                (a.joystick & b.joystick))
                return false;
        }
    controls.save(out);
    return true;
}

bool OptionsBindingAdapter::canApplyBindings(const input::BindingSnapshot &expected,
                                             const input::BindingSnapshot &changes) const {
    Config out;
    return prepare(expected, changes, out);
}

bool OptionsBindingAdapter::applyBindings(const input::BindingSnapshot &expected,
                                          const input::BindingSnapshot &changes) {
    Config out;
    if (!prepare(expected, changes, out))
        return false;
    // The folder for the game's files may not be made yet.
    std::error_code ec;
    std::filesystem::create_directories(_path.parent_path(), ec);
    if (out.save())
        return false;
    _file = std::move(out);
    return true;
}

void LauncherBindings::configure(const std::map<std::string, std::string> &settings, Controls &controls) {
    // Only the actions set: the resolver would give the rest their
    // defaults, over the game's own keys.
    std::vector<input::Action> actions;
    _actions.clear();
    const auto declared = launcherActions();
    for (size_t i = 0; i < declared.size(); ++i) {
        const bool set = settings.count(input::bindingKey(declared[i])) != 0;
        controls.setLauncherOwned(i, set);
        if (!set)
            continue;
        input::Action a = declared[i];
        a.id = std::to_string(actions.size());
        a.context = "map";
        actions.push_back(std::move(a));
        _actions.push_back(i);
    }
    // Their settings under the ids the resolver now knows them by.
    std::map<std::string, std::string> mine;
    for (size_t n = 0; n < actions.size(); ++n)
        mine[input::bindingKey(actions[n])] = settings.at(input::bindingKey(declared[_actions[n]]));
    _resolver.configure(actions, mine);
    _resolver.setContext("map");
    _held.assign(_actions.size(), false);
    _armed = false;
}

void LauncherBindings::event(const Event &ev) {
    if (_actions.empty())
        return;
    if ((ev.type == EventType::kJoyButtonDown || ev.type == EventType::kJoyButtonUp) &&
        ev.joyButton >= JoystickDirections::kFirstButton)
        return;
    if (ev.type == EventType::kFocusLost) {
        clear();
        return;
    }
    if (ev.type == EventType::kKeyDown || ev.type == EventType::kKeyUp)
        _mods = ev.mods;
    _resolver.event(ev);
}

void LauncherBindings::sample(System &sys) {
    if (_actions.empty())
        return;
    for (int player = 0; player < 2; ++player) {
        GamepadState pad;
        _resolver.controller(player, sys.readGamepad(player, pad) ? &pad : nullptr);
    }
}

std::vector<std::pair<size_t, bool>> LauncherBindings::changes() {
    std::vector<std::pair<size_t, bool>> out = std::move(_released);
    _released.clear();
    bool neutral = true;
    for (size_t n = 0; n < _actions.size(); ++n)
        neutral &= _resolver.value(std::to_string(n)) == 0;
    if (!_armed)
        _armed = neutral;
    for (size_t n = 0; n < _actions.size(); ++n) {
        const bool down = _armed && _resolver.value(std::to_string(n)) != 0;
        if (down != _held[n]) {
            _held[n] = down;
            out.emplace_back(_actions[n], down);
        }
    }
    // A wheel's turn is one press, let go at once.
    _resolver.clearWheel();
    for (size_t n = 0; n < _actions.size(); ++n)
        if (_held[n] && _resolver.value(std::to_string(n)) == 0) {
            _held[n] = false;
            out.emplace_back(_actions[n], false);
        }
    _resolver.beginFrame();
    return out;
}

void LauncherBindings::clear() {
    _resolver.clear();
    for (size_t n = 0; n < _held.size(); ++n)
        if (_held[n]) {
            _held[n] = false;
            _released.emplace_back(_actions[n], false);
        }
    _armed = false;
}

} // namespace reluva::stawayteam
