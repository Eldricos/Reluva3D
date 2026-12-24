// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stacademy/game/controls.h"

#include "engines/stacademy/formats/dat.h"

#include "common/fs.h"
#include "common/save_replace.h"
#include "common/stream.h"

#include <algorithm>
#include <charconv>
#include <sstream>
#include <string_view>

namespace reluva::stacademy {

namespace {

constexpr const char *kContext = "bridge";
constexpr const char *kCustomFile = "custom.kbf";
constexpr const char *kHeading = "# Starfleet Academy Key Bindings (do not modify)";

// How many codes there are of typed keys, and of held ones (0x435ad0).
constexpr int kTypedCodes = 0x215;
constexpr int kHeldCodes = 0x104;
constexpr int kNoCommand = -1;
constexpr int kCommands = 0x9c;
// The joystick's buttons are the last four codes of each.
constexpr int kTypedButtons = 0x211;
constexpr int kHeldButtons = 0x100;

int codesOf(int kind) {
    return kind == KeyFile::kTyped ? kTypedCodes : kHeldCodes;
}

// A key the launcher and the game both know. Codes are -1 where the game
// has none of that kind for it.
struct Key {
    std::vector<std::string> names; // without "key:"; more than one where the game can't tell them apart
    int typed = -1;
    int typedWithShift = -1;
    int held = -1;
    // Whether the game's Keyboard page takes it (0x4626a0), alone and typed with Shift.
    bool taken = true;
    bool takenWithShift = true;
};

// The codes a typed key gives were read from the running program's table
// of them (12 bytes a scan code, at 0x5f2ba8), and the keypad's, which it
// replaces, from the names of its Keyboard page (0x435e00).
const std::vector<Key> &keys() {
    static const std::vector<Key> kKeys = [] {
        std::vector<Key> table;
        const int letters[26] = {0x1e, 0x30, 0x2e, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32,
                                 0x31, 0x18, 0x19, 0x10, 0x13, 0x1f, 0x14, 0x16, 0x2f, 0x11, 0x2d, 0x15, 0x2c};
        for (int i = 0; i < 26; ++i)
            table.push_back({{std::string(1, char('A' + i))}, 'a' + i, 'A' + i, letters[i]});
        const std::string_view overDigits = ")!@#$%^&*(";
        for (int i = 0; i < 10; ++i)
            table.push_back({{std::to_string(i)}, '0' + i, overDigits[size_t(i)], i ? 1 + i : 0x0b, true, false});
        const int keypadTyped[10] = {512, 513, 514, 515, 516, 332, 517, 518, 519, 520};
        const int keypadHeld[10] = {82, 79, 80, 81, 75, 76, 77, 71, 72, 73};
        for (int i = 0; i < 10; ++i)
            table.push_back({{"Keypad" + std::to_string(i)}, keypadTyped[i], -1, keypadHeld[i]});
        for (int i = 0; i < 10; ++i)
            table.push_back({{"F" + std::to_string(i + 1)}, 315 + i, 340 + i, 0x3b + i, false, false});
        const std::vector<Key> others = {
            {{"F11"}, 389, 391, 0x57},
            {{"F12"}, 390, 392, 0x58},
            {{"Escape"}, 27, -1, -1, false, false},
            {{"Minus"}, '-', '_', 0x0c},
            {{"Equal"}, '=', '+', 0x0d},
            {{"Backspace"}, 8, -1, 0x0e},
            {{"Tab"}, 9, -1, 0x0f},
            {{"LeftBracket"}, '[', '{', 0x1a},
            {{"RightBracket"}, ']', '}', 0x1b},
            {{"Enter"}, 13, -1, 0x1c},
            {{";"}, ';', ':', 0x27},
            {{"'"}, '\'', '"', 0x28},
            {{"`"}, '`', '~', 0x29},
            {{"\\"}, '\\', '|', 0x2b},
            {{"Comma"}, ',', '<', 0x33},
            {{"Period"}, '.', '>', 0x34},
            {{"Slash"}, '/', '?', 0x35},
            {{"Space"}, 32, -1, 0x39},
            // Held, these four work, but its Keyboard page shows "???" for them.
            {{"Home"}, 327, -1, -1},
            {{"UpArrow"}, 328, -1, 200},
            {{"PageUp"}, 329, -1, -1},
            {{"LeftArrow"}, 331, -1, 203},
            {{"RightArrow"}, 333, -1, 205},
            {{"End"}, 335, -1, -1},
            {{"DownArrow"}, 336, -1, 208},
            {{"PageDown"}, 337, -1, -1},
            {{"Insert"}, 338, -1, 210},
            {{"Delete"}, 339, -1, 211},
            {{"KeypadDecimal"}, 521, -1, 83},
            {{"KeypadEnter"}, 522, -1, 156},
            {{"KeypadAdd"}, 523, -1, 78},
            {{"KeypadSubtract"}, 524, -1, 74},
            {{"KeypadMultiply"}, 525, -1, 55},
            {{"KeypadDivide"}, 526, -1, 181},
            // Either side's: the program takes both as the left's (0x42eb54).
            {{"LeftAlt", "RightAlt"}, -1, -1, 0x38},
            {{"LeftCtrl", "RightCtrl"}, -1, -1, 0x1d},
        };
        table.insert(table.end(), others.begin(), others.end());
        return table;
    }();
    return kKeys;
}

// The key a launcher token names, and whether with Shift; null for one
// that isn't a key the game knows, or is with Ctrl or Alt.
const Key *keyOf(const std::string &token, bool &shift) {
    constexpr std::string_view kKey = "key:";
    constexpr std::string_view kShift = "Shift+";
    std::string_view name = token;
    if (!name.starts_with(kKey))
        return nullptr;
    name.remove_prefix(kKey.size());
    shift = name.starts_with(kShift);
    if (shift)
        name.remove_prefix(kShift.size());
    // The launcher names a letter by its capital, and takes either.
    std::string wanted(name);
    if (wanted.size() == 1 && wanted[0] >= 'a' && wanted[0] <= 'z')
        wanted[0] = char(wanted[0] - 'a' + 'A');
    for (const Key &key : keys())
        if (std::find(key.names.begin(), key.names.end(), wanted) != key.names.end())
            return &key;
    return nullptr;
}

std::vector<std::string> tokensOf(const Key &key, bool shift) {
    std::vector<std::string> tokens;
    for (const std::string &name : key.names)
        tokens.push_back((shift ? "key:Shift+" : "key:") + name);
    return tokens;
}

const Command *commandNumbered(int number) {
    const auto found =
        std::find_if(commands().begin(), commands().end(), [&](const Command &c) { return c.number == number; });
    return found == commands().end() ? nullptr : &*found;
}

} // namespace

const std::vector<Command> &commands() {
    static const std::vector<Command> kCommandList = {
        {11, "pitch_down", "Pitch Down", {"key:Keypad8"}, true},
        {12, "pitch_up", "Pitch Up", {"key:Keypad2"}, true},
        {13, "turn_left", "Turn Left", {"key:Keypad4"}, true},
        {14, "turn_right", "Turn Right", {"key:Keypad6"}, true},
        {5, "roll_left", "Roll Left", {"key:Keypad1"}, true},
        {6, "roll_right", "Roll Right", {"key:Keypad3"}, true},
        {7, "slide_up", "Slide Up", {"key:Shift+Keypad8"}, true},
        {8, "slide_down", "Slide Down", {"key:Shift+Keypad2"}, true},
        {9, "slide_left", "Slide Left", {"key:Shift+Keypad4"}, true},
        {10, "slide_right", "Slide Right", {"key:Shift+Keypad6"}, true},
        {3, "accelerate", "Accelerate", {"key:Keypad9"}, true},
        {4, "decelerate", "Decelerate", {"key:Keypad7"}, true},
        {15, "stop", "Stop", {"key:Keypad5"}, true},
        {22, "warp", "Warp", {"key:Shift+W"}},
        {91, "speed_zero", "Speed: Zero", {"key:`"}},
        {81, "speed_10", "Speed: 10% (Menu Choice 1)", {"key:1"}},
        {82, "speed_20", "Speed: 20% (Menu Choice 2)", {"key:2"}},
        {83, "speed_25", "Speed: 25% (Menu Choice 3)", {"key:3"}},
        {84, "speed_33", "Speed: 33% (Menu Choice 4)", {"key:4"}},
        {85, "speed_50", "Speed: 50% (Menu Choice 5)", {"key:5"}},
        {86, "speed_67", "Speed: 67% (Menu Choice 6)", {"key:6"}},
        {87, "speed_75", "Speed: 75% (Menu Choice 7)", {"key:7"}},
        {88, "speed_80", "Speed: 80% (Menu Choice 8)", {"key:8"}},
        {89, "speed_90", "Speed: 90% (Menu Choice 9)", {"key:9"}},
        {90, "speed_full", "Speed: Full (Menu Choice 0)", {"key:0"}},
        {100, "reverse_10", "Reverse: 10%", {"key:Shift+1"}},
        {101, "reverse_20", "Reverse: 20%", {"key:Shift+2"}},
        {102, "reverse_25", "Reverse: 25%", {"key:Shift+3"}},
        {103, "reverse_33", "Reverse: 33%", {"key:Shift+4"}},
        {104, "reverse_50", "Reverse: 50%", {"key:Shift+5"}},
        {105, "reverse_67", "Reverse: 67%", {"key:Shift+6"}},
        {106, "reverse_75", "Reverse: 75%", {"key:Shift+7"}},
        {107, "reverse_80", "Reverse: 80%", {"key:Shift+8"}},
        {108, "reverse_90", "Reverse: 90%", {"key:Shift+9"}},
        {109, "reverse_full", "Reverse: Full", {"key:Shift+0"}},
        {20, "fire_primary", "Fire Primary Weapon", {"key:LeftAlt", "key:RightAlt"}, true},
        {19, "fire_secondary", "Fire Secondary Weapon", {"key:LeftCtrl", "key:RightCtrl"}, true},
        {133, "targeting_mode", "Targeting Mode", {"key:W"}},
        {134, "phaser_targeting", "Phaser Targeting Mode", {}},
        {135, "photon_targeting", "Photon Targeting Mode", {}},
        {132, "disabling_weapons", "Disabling Weapons", {"key:F"}},
        {119, "closest_enemy", "Target Closest Enemy", {"key:KeypadAdd"}},
        {117, "next_target", "Next Target", {"key:KeypadMultiply"}},
        {118, "previous_target", "Previous Target", {"key:KeypadDivide"}},
        {16, "next_ship", "Next Ship", {"key:Keypad0"}},
        {17, "previous_ship", "Previous Ship", {"key:KeypadDecimal"}},
        {46, "target_subsystem", "Target Subsystem", {"key:V"}},
        {18, "next_subsystem", "Target Next Subsystem", {}},
        {35, "scan_target", "Scan Target", {"key:S"}},
        {43, "hail", "Hail", {"key:H"}},
        {21, "tractor", "Tractor Target", {"key:T"}},
        {36, "transporter", "Transporter", {"key:I"}},
        {115, "probe", "Launch Probe", {"key:P"}},
        {121, "cloak", "Cloak or Decloak", {"key:C"}},
        {44, "alert", "Change Alert Status", {"key:A"}},
        {112, "green_alert", "Green Alert", {}},
        {113, "yellow_alert", "Yellow Alert", {}},
        {114, "red_alert", "Red Alert", {}},
        {42, "energy", "Energy Allocation", {"key:E"}},
        {40, "shield_energy", "Shield Energy Allocation", {}},
        {47, "emergency_power", "Emergency Power", {"key:G"}},
        {41, "damage_control", "Damage Control", {"key:D"}},
        {45, "stations", "Ship Stations", {"key:B"}},
        {39, "objectives", "Objectives", {"key:O"}},
        {120, "radar_display", "Cycle Radar Display", {"key:Tab"}},
        {116, "radar_range", "Toggle Radar Range", {"key:R"}},
        {24, "cockpit", "Toggle Cockpit", {"key:F3"}},
        {0, "zoom_in", "Zoom In", {"key:PageUp"}, false, true},
        {1, "zoom_out", "Zoom Out", {"key:PageDown"}, false, true},
        {2, "zoom_reset", "Reset Zoom", {"key:Home"}},
        {34, "help", "View Help", {"key:F1"}},
        {33, "menu", "Game Menu", {"key:Escape"}},
    };
    return kCommandList;
}

const Command *commandNamed(const std::string &id) {
    for (const Command &command : commands())
        if (id == command.id)
            return &command;
    return nullptr;
}

std::vector<input::Action> bridgeActions() {
    std::vector<input::Action> actions;
    for (const Command &command : commands()) {
        input::Action action{command.id, command.label, kContext, command.keys, false};
        for (const Key &key : keys())
            if (key.names.size() > 1)
                action.boundTogether.push_back(tokensOf(key, false));
        actions.push_back(std::move(action));
    }
    return actions;
}

int typedCode(const std::string &token) {
    bool shift = false;
    const Key *key = keyOf(token, shift);
    if (!key)
        return -1;
    return shift ? key->typedWithShift : key->typed;
}

bool KeyFile::parse(const std::vector<uint8_t> &bytes) {
    _commands.clear();
    std::map<int, std::vector<int>> read;
    for (const int kind : {kTyped, kShiftHeld, kHeld})
        read[kind].assign(size_t(codesOf(kind)), kNoCommand);
    std::istringstream lines(std::string(bytes.begin(), bytes.end()));
    bool any = false;
    for (std::string line; std::getline(lines, line);) {
        if (line.empty() || line[0] == '#' || line == "\r")
            continue;
        std::istringstream in(line);
        int kind = 0;
        int code = 0;
        int command = 0;
        if (!(in >> kind >> code >> command) || !read.count(kind) || code < 0 || code >= codesOf(kind) ||
            command < kNoCommand || command >= kCommands)
            return false;
        read[kind][size_t(code)] = command;
        any = true;
    }
    if (any)
        _commands = std::move(read);
    return any;
}

std::vector<uint8_t> KeyFile::write() const {
    std::ostringstream out;
    out << kHeading << "\r\n";
    for (const int kind : {kTyped, kHeld, kShiftHeld})
        if (const auto it = _commands.find(kind); it != _commands.end())
            for (size_t code = 0; code < it->second.size(); ++code)
                out << kind << ' ' << code << ' ' << it->second[code] << "\r\n";
    const std::string text = out.str();
    return {text.begin(), text.end()};
}

int KeyFile::command(Kind kind, int code) const {
    const auto it = _commands.find(kind);
    return it == _commands.end() || code < 0 || size_t(code) >= it->second.size() ? kNoCommand
                                                                                  : it->second[size_t(code)];
}

bool KeyFile::keysOf(int command, std::vector<std::string> &tokens) const {
    tokens.clear();
    size_t named = 0;
    const auto add = [&](Kind kind, int code, const Key &key, bool shift) {
        if (code < 0 || this->command(kind, code) != command)
            return;
        ++named;
        const auto names = tokensOf(key, shift);
        tokens.insert(tokens.end(), names.begin(), names.end());
    };
    for (const Key &key : keys()) {
        add(kTyped, key.typed, key, false);
        add(kTyped, key.typedWithShift, key, true);
        add(kHeld, key.held, key, false);
        add(kShiftHeld, key.held, key, true);
    }
    size_t all = 0;
    for (const auto &[kind, table] : _commands)
        all +=
            size_t(std::count(table.begin(), table.begin() + (kind == kTyped ? kTypedButtons : kHeldButtons), command));
    return named == all;
}

bool KeyFile::setKeys(int command, const std::vector<std::string> &tokens) {
    const Command *known = commandNumbered(command);
    if (_commands.empty() || !known || !input::validBindingList(tokens))
        return false;
    std::map<int, std::vector<int>> next = _commands;
    for (auto &[kind, table] : next)
        std::replace(table.begin(), table.begin() + (kind == kTyped ? kTypedButtons : kHeldButtons), command,
                     kNoCommand);
    const bool held = known->held;
    // Its Keyboard page has room for one key a command.
    const Key *only = nullptr;
    bool onlyShift = false;
    for (const std::string &token : tokens) {
        bool shift = false;
        const Key *key = keyOf(token, shift);
        if (!key)
            return false;
        if (only && (only != key || onlyShift != shift))
            return false;
        // The game can't tell a left Alt from a right one: it takes both or neither.
        if (tokens.size() != key->names.size())
            return false;
        only = key;
        onlyShift = shift;
        const Kind kind = !held ? kTyped : shift ? kShiftHeld : kHeld;
        const int code = held ? key->held : shift ? key->typedWithShift : key->typed;
        if (code < 0)
            return false;
        // One the Keyboard page doesn't take can only be where the game put it.
        const bool had = std::find(known->keys.begin(), known->keys.end(), token) != known->keys.end();
        if (!had && !(shift ? key->takenWithShift : key->taken))
            return false;
        // The same key, held or typed, would run both commands.
        const int typed = shift ? key->typedWithShift : key->typed;
        const Kind heldKind = shift ? kShiftHeld : kHeld;
        const auto owner = [&](int k, int c) { return c < 0 ? kNoCommand : next[k][size_t(c)]; };
        for (const int other : {owner(kTyped, typed), owner(heldKind, key->held)})
            if (other != kNoCommand && other != command)
                return false;
        next[kind][size_t(code)] = command;
    }
    _commands = std::move(next);
    return true;
}

KeyFileAdapter::KeyFileAdapter(const std::filesystem::path &gameDir, const std::filesystem::path &saveDir)
    : _saveDir(saveDir) {
    // The game reads the player's file if there is one, else its own (0x42f740).
    if (const auto custom = customFile(); !custom.empty()) {
        _read = readFile(custom, _custom) && _keys.parse(_custom);
        return;
    }
    std::vector<uint8_t> bytes;
    DatArchive data;
    const auto file = fs::findFile(gameDir, "data.dat");
    _read = file && !data.open(*file) && !data.read("default.kbf", bytes) && _keys.parse(bytes);
}

std::filesystem::path KeyFileAdapter::customFile() const {
    return _saveDir.empty() ? std::filesystem::path()
                            : fs::findFile(_saveDir, kCustomFile).value_or(std::filesystem::path());
}

input::BindingSnapshot KeyFileAdapter::readBindings() const {
    input::BindingSnapshot bindings;
    if (!_read)
        return bindings;
    for (const Command &command : commands()) {
        std::vector<std::string> tokens;
        if (!_keys.keysOf(command.number, tokens))
            continue;
        bindings[std::string("binding.") + kContext + "." + command.id] = tokens;
    }
    return bindings;
}

bool KeyFileAdapter::storageUnchanged() const {
    std::vector<uint8_t> bytes;
    if (const auto custom = customFile(); !custom.empty() && !readFile(custom, bytes))
        return false;
    return _read && bytes == _custom;
}

bool KeyFileAdapter::prepare(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes,
                             KeyFile &keys) const {
    if (_saveDir.empty() || !storageUnchanged() || readBindings() != expected)
        return false;
    keys = _keys;
    // Every key that goes leaves first, so two commands can swap theirs.
    for (const auto &[binding, tokens] : changes) {
        const Command *command = commandNamed(binding.substr(binding.rfind('.') + 1));
        const auto had = expected.find(binding);
        if (!command || had == expected.end())
            return false;
        std::vector<std::string> kept;
        for (const std::string &token : had->second)
            if (std::find(tokens.begin(), tokens.end(), token) != tokens.end())
                kept.push_back(token);
        if (!keys.setKeys(command->number, kept))
            return false;
    }
    return std::all_of(changes.begin(), changes.end(), [&](const auto &change) {
        return keys.setKeys(commandNamed(change.first.substr(change.first.rfind('.') + 1))->number, change.second);
    });
}

bool KeyFileAdapter::canApplyBindings(const input::BindingSnapshot &expected,
                                      const input::BindingSnapshot &changes) const {
    KeyFile keys;
    return prepare(expected, changes, keys);
}

bool KeyFileAdapter::applyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) {
    KeyFile keys;
    if (!prepare(expected, changes, keys))
        return false;
    if (changes.empty())
        return true;
    const std::vector<uint8_t> bytes = keys.write();
    auto file = customFile();
    if (file.empty())
        file = _saveDir / kCustomFile;
    if (!replaceSaveFile(file, bytes))
        return false;
    _keys = std::move(keys);
    _custom = bytes;
    return true;
}

} // namespace reluva::stacademy
