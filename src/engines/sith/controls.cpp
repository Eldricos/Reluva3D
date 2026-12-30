// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/sith/controls.h"
#include "common/save_replace.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>

namespace reluva::sith {
namespace {

// The keys the launcher and the game can both name. Escape is the game's
// menu; the rest (; ' ` \, Caps Lock, the keypad's signs) the launcher
// has no names for, and stay the game's.
const std::map<int, std::string> &scanTokens() {
    static const std::map<int, std::string> kTokens = [] {
        std::map<int, std::string> tokens;
        const int letters[26] = {0x1e, 0x30, 0x2e, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32,
                                 0x31, 0x18, 0x19, 0x10, 0x13, 0x1f, 0x14, 0x16, 0x2f, 0x11, 0x2d, 0x15, 0x2c};
        for (int i = 0; i < 26; ++i)
            tokens[letters[i]] = std::string("key:") + char('A' + i);
        for (int digit = 0; digit < 10; ++digit)
            tokens[digit ? 1 + digit : 0x0b] = "key:" + std::to_string(digit);
        for (int n = 0; n < 10; ++n)
            tokens[0x3b + n] = "key:F" + std::to_string(n + 1);
        tokens[0x57] = "key:F11";
        tokens[0x58] = "key:F12";
        const int keypad[10] = {0x52, 0x4f, 0x50, 0x51, 0x4b, 0x4c, 0x4d, 0x47, 0x48, 0x49};
        for (int digit = 0; digit < 10; ++digit)
            tokens[keypad[digit]] = "key:Keypad" + std::to_string(digit);
        const std::pair<int, const char *> named[] = {
            {0x39, "Space"},    {0x1c, "Enter"},       {0x0f, "Tab"},          {0x0e, "Backspace"},
            {0xc8, "UpArrow"},  {0xd0, "DownArrow"},   {0xcb, "LeftArrow"},    {0xcd, "RightArrow"},
            {0xc7, "Home"},     {0xcf, "End"},         {0xc9, "PageUp"},       {0xd1, "PageDown"},
            {0xd2, "Insert"},   {0xd3, "Delete"},      {0x2a, "LeftShift"},    {0x36, "RightShift"},
            {0x1d, "LeftCtrl"}, {0x9d, "RightCtrl"},   {0x38, "LeftAlt"},      {0xb8, "RightAlt"},
            {0x33, "Comma"},    {0x34, "Period"},      {0x0c, "Minus"},        {0x0d, "Equal"},
            {0x35, "Slash"},    {0x1a, "LeftBracket"}, {0x1b, "RightBracket"},
        };
        for (const auto &[scan, name] : named)
            tokens[scan] = std::string("key:") + name;
        return tokens;
    }();
    return kTokens;
}

// A player file's `bind` line, and the rest as they are.
struct Line {
    std::string text;
    bool bind = false;
    int function = 0;
    int input = 0;
    int flags = 0;
};

// A key's line: an input below 256 (a key's scan code) with 0x2, or 0x6
// for the other way of an axis.
bool keyLine(const Line &line) {
    return line.bind && line.input < 256 && (line.flags == 0x2 || line.flags == 0x6);
}

// The lines of the controls, from the first `bind` to `end.`; false if
// there's no such part.
bool parse(const std::string &text, std::vector<Line> &lines, std::string &newline) {
    lines.clear();
    newline = text.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    std::istringstream in(text);
    std::string raw;
    bool ended = false;
    while (std::getline(in, raw)) {
        if (!raw.empty() && raw.back() == '\r')
            raw.pop_back();
        Line line{raw};
        std::istringstream words(raw);
        std::string word;
        std::string flags;
        if (words >> word && word == "bind" && words >> line.function >> line.input >> flags) {
            char *end = nullptr;
            line.flags = int(std::strtol(flags.c_str(), &end, 0));
            line.bind = end && *end == 0 && line.function >= 0 && line.input >= 0;
            if (!line.bind)
                return false;
        }
        ended |= raw == "end.";
        lines.push_back(std::move(line));
    }
    return ended;
}

const KeyFunction *functionOf(const std::vector<KeyFunction> &functions, const std::string &key) {
    for (const auto &function : functions)
        if (key == "binding.keyboard." + std::string(function.id))
            return &function;
    return nullptr;
}

bool owns(const KeyFunction &function, const Line &line) {
    return keyLine(line) && line.function == function.function && (line.flags == 0x6) == function.reversed;
}

input::BindingSnapshot snapshotOf(const std::vector<KeyFunction> &functions, const std::vector<Line> &lines) {
    input::BindingSnapshot snapshot;
    for (const auto &function : functions) {
        auto &tokens = snapshot["binding.keyboard." + std::string(function.id)];
        for (const auto &line : lines)
            if (owns(function, line) && !scanToken(line.input).empty())
                tokens.push_back(scanToken(line.input));
    }
    return snapshot;
}

bool sameKeys(std::vector<std::string> a, std::vector<std::string> b) {
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    return a == b;
}

bool readFile(const std::filesystem::path &file, std::string &text) {
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return false;
    text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return !in.bad();
}

std::string lower(std::string s) {
    for (char &c : s)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// A folder's entry by its name, ignoring case, as the emulator's drive finds it.
std::filesystem::path entry(const std::filesystem::path &folder, const std::string &name) {
    std::error_code ec;
    for (const auto &e : std::filesystem::directory_iterator(folder, ec))
        if (lower(e.path().filename().string()) == lower(name))
            return e.path();
    return {};
}

// Every entry of a folder by its name, ignoring case, in order: on a
// case-sensitive host "Player" and "player" are both there, and a drive
// that ignores case shows the two folders' files as one's.
std::vector<std::filesystem::path> entries(const std::filesystem::path &folder, const std::string &name) {
    std::vector<std::filesystem::path> found;
    std::error_code ec;
    for (const auto &e : std::filesystem::directory_iterator(folder, ec))
        if (lower(e.path().filename().string()) == lower(name))
            found.push_back(e.path());
    std::stable_sort(found.begin(), found.end());
    return found;
}

} // namespace

const std::vector<KeyFunction> &keyFunctions(const std::string &gameId) {
    // By the Controls page's names (jkstrings.uni, FORWARD to ACTIVATE16),
    // which follow the functions' numbers but for Roll, Fire 3 and Fire 4,
    // which no function has; each matched by its default keys.
    static const std::vector<KeyFunction> kJediKnight = {
        {0, false, "forward", "Move Forward", {0x11, 0x48, 0xc8}},
        {0, true, "back", "Move Back", {0x1f, 0x50, 0xd0}},
        {1, false, "turn_left", "Turn Left", {0xcb, 0x4b}},
        {1, true, "turn_right", "Turn Right", {0xcd, 0x4d}},
        {2, false, "slide_right", "Slide Right", {0x20, 0x51}},
        {2, true, "slide_left", "Slide Left", {0x1e, 0x4f}},
        {3, false, "slide_toggle", "Slide Toggle", {0xb8, 0x38}},
        {4, false, "jump", "Jump", {0x4e, 0x2d}},
        {5, false, "duck", "Duck", {0x2e}},
        {6, false, "fast", "Fast", {0x2a, 0x36}},
        {7, false, "slow", "Slow", {0x3a}},
        // Page Down pitches up and Page Up down, as the maintainer found
        // in the game.
        {8, false, "pitch_up", "Pitch Up", {0xd1}},
        {8, true, "pitch_down", "Pitch Down", {0xc9}},
        {9, false, "center", "Center View", {0xc7, 0x4c}},
        {10, false, "fire1", "Fire 1", {0x9d, 0x1d}},
        {11, false, "fire2", "Fire 2", {0x2c, 0x52}},
        {12, false, "activate", "Activate", {0x39}},
        {13, false, "fists", "Fists", {0x02}},
        {14, false, "bryar_pistol", "Bryar Pistol", {0x03}},
        {15, false, "stormtrooper_rifle", "Stormtrooper Rifle", {0x04}},
        {16, false, "thermal_detonator", "Thermal Detonator", {0x05}},
        {17, false, "bowcaster", "Bowcaster", {0x06}},
        {18, false, "repeater", "Repeater", {0x07}},
        {19, false, "rail_detonator", "Rail Detonator", {0x08}},
        {20, false, "sequencer", "Sequencer", {0x09}},
        {21, false, "concussion_rifle", "Concussion Rifle", {0x0a}},
        {22, false, "lightsaber", "Lightsaber", {0x0b}},
        {23, false, "quick_save", "Quick Save", {0x43}},
        {25, false, "next_item", "Next Inventory Item", {0x13, 0x1b}},
        {26, false, "previous_item", "Previous Inventory Item", {0x1a}},
        {27, false, "use_item", "Use Inventory Item", {0x1c}},
        {28, false, "next_weapon", "Next Weapon", {0x35, 0x22}},
        {29, false, "previous_weapon", "Previous Weapon", {0x34}},
        {30, false, "next_power", "Next Force Power", {0x28, 0x12}},
        {31, false, "previous_power", "Previous Force Power", {0x27, 0x10}},
        {32, false, "use_power", "Use Force Power", {0x21}},
        {33, false, "map", "Map", {0x0f}},
        {34, false, "view_larger", "Increase View Size", {0x0d}},
        {35, false, "view_smaller", "Decrease View Size", {0x0c}},
        {36, false, "free_look", "Free Look", {0x2f}},
        {37, false, "camera_mode", "Camera Mode", {0x3b}},
        {38, false, "talk", "Talk", {0x14}},
        {39, false, "gamma", "Gamma", {0x57}},
        {40, false, "screenshot", "Screenshot", {0x58}},
        {41, false, "score_tally", "Score Tally", {0x29}},
        {42, false, "force_jump", "Force Jump", {0x3f}},
        {43, false, "force_speed", "Force Speed", {0x40}},
        {44, false, "force_seeing", "Force Seeing", {0x41}},
        {45, false, "force_pull", "Force Pull", {0x42}},
        {46, false, "force_healing", "Force Healing", {}},
        {47, false, "force_persuasion", "Force Persuasion", {}},
        {48, false, "force_blinding", "Force Blinding", {}},
        {49, false, "force_absorb", "Force Absorb", {}},
        {50, false, "force_protection", "Force Protection", {}},
        {51, false, "force_throw", "Force Throw", {}},
        {52, false, "force_grip", "Force Grip", {}},
        {53, false, "force_lightning", "Force Lightning", {}},
        {54, false, "force_destruction", "Force Destruction", {}},
        {55, false, "force_deadly_sight", "Force Deadly Sight", {}},
        {56, false, "bacta_tank", "Bacta Tank", {0x3e}},
        {57, false, "ir_goggles", "IR Goggles", {0x3d}},
        {58, false, "field_light", "Field Light", {0x3c}},
    };
    // Mysteries of the Sith's page (its jkstrings.uni) is Jedi Knight's to
    // Score tally, but for its weapons' names and sliding, the other way
    // round; then its own Force powers and items, to ACTIVATE19.
    static const std::vector<KeyFunction> kMysteries = [] {
        std::vector<KeyFunction> functions;
        for (const auto &function : kJediKnight)
            if (function.function <= 41 && function.function != 2 && (function.function < 13 || function.function > 22))
                functions.push_back(function);
        const std::vector<KeyFunction> own = {
            {2, false, "slide_left", "Slide Left", {0x1e, 0x4f}},
            {2, true, "slide_right", "Slide Right", {0x20, 0x51}},
            {13, false, "fists_lightsaber", "Fists/Lightsaber", {0x02}},
            {14, false, "pistol", "Bryar/BlasTech Pistol", {0x03}},
            {15, false, "stormtrooper_rifle", "Stormtrooper rifle/Scope", {0x04}},
            {16, false, "detonator", "Thermal/Flash Detonator", {0x05}},
            {17, false, "bowcaster", "Bowcaster", {0x06}},
            {18, false, "repeater", "Repeater", {0x07}},
            {19, false, "rail_detonator", "Rail/Seeking Detonator", {0x08}},
            {20, false, "sequencer", "Auto/Manual Sequencer", {0x09}},
            {21, false, "concussion_rifle", "Concussion Rifle", {0x0a}},
            {22, false, "carbonite_gun", "Carbonite Gun", {0x0b}},
            {42, false, "force_jump", "Force Jump", {0x3f}},
            {43, false, "force_speed", "Force Speed", {0x40}},
            {44, false, "force_seeing", "Force Seeing", {0x41}},
            {45, false, "force_pull", "Force Pull", {0x42}},
            {46, false, "force_healing", "Force Healing", {}},
            {47, false, "force_persuasion", "Force Persuasion", {}},
            {48, false, "force_blinding", "Force Blinding", {}},
            {49, false, "force_absorb", "Force Absorb", {}},
            {50, false, "force_protection", "Force Protection", {}},
            {51, false, "force_grip", "Force Grip", {}},
            {52, false, "force_destruction", "Force Destruction", {}},
            {53, false, "force_deadly_sight", "Force Deadly Sight", {}},
            {54, false, "force_far_sight", "Force Far Sight", {}},
            {55, false, "force_projection", "Force Projection", {}},
            {56, false, "force_saber_throw", "Force Saber Throw", {}},
            {57, false, "force_push", "Force Push", {}},
            {58, false, "force_chain_lightning", "Force Chain Lightning", {}},
            {59, false, "bacta_tank", "Bacta Tank", {0x3e}},
            {60, false, "ir_goggles", "IR Goggles", {0x3d}},
            {61, false, "field_light", "Field Light", {0x3c}},
        };
        functions.insert(functions.end(), own.begin(), own.end());
        std::stable_sort(functions.begin(), functions.end(),
                         [](const KeyFunction &a, const KeyFunction &b) { return a.function < b.function; });
        return functions;
    }();
    static const std::vector<KeyFunction> kNone;
    return gameId == "jk" ? kJediKnight : gameId == "mots" ? kMysteries : kNone;
}

std::vector<input::Action> keyboardActions(const std::string &gameId) {
    std::vector<input::Action> actions;
    for (const auto &function : keyFunctions(gameId)) {
        std::vector<std::string> defaults;
        for (const int scan : function.defaults)
            if (!scanToken(scan).empty())
                defaults.push_back(scanToken(scan));
        input::Action action{function.id, function.label, "keyboard", defaults, false};
        // A key here and on an emulated joystick would do both.
        action.conflictContext = "virtual-joysticks";
        actions.push_back(std::move(action));
    }
    return actions;
}

std::string scanToken(int scan) {
    const auto found = scanTokens().find(scan);
    return found == scanTokens().end() ? std::string() : found->second;
}

int tokenScan(const std::string &token) {
    for (const auto &[scan, name] : scanTokens())
        if (name == token)
            return scan;
    return -1;
}

int keyScan(uint32_t key) {
    uint32_t vk = 0;
    uint32_t scan = 0;
    if (!x86::windowsKey(key, vk, scan))
        return -1;
    // DirectInput marks an extended key's code with 0x80.
    return int((scan & 0x7f) | (scan & 0x100 ? 0x80 : 0));
}

uint32_t scanKey(int scan) {
    static const std::map<int, uint32_t> kKeys = [] {
        std::map<int, uint32_t> keys;
        for (uint32_t key = 1; key < 0x200; ++key)
            if (const int code = keyScan(key); code >= 0)
                keys.emplace(code, key);
        return keys;
    }();
    const auto found = kKeys.find(scan);
    return found == kKeys.end() ? 0 : found->second;
}

std::filesystem::path playerFile(const std::filesystem::path &saveFolder, const std::filesystem::path &install,
                                 bool forWriting) {
    // A player's file in one of drive C's two folders.
    auto fileIn = [](const std::filesystem::path &root, const std::string &name) -> std::filesystem::path {
        if (root.empty())
            return {};
        for (const auto &players : entries(root, "player"))
            for (const auto &folder : entries(players, name))
                if (auto file = entry(folder, name + ".plr"); !file.empty())
                    return file;
        return {};
    };
    // As the emulator's drive C has it: the game's own writes first, else
    // the install's; written, beside the game's own writes.
    auto fileOf = [&](const std::string &name) -> std::filesystem::path {
        const auto written = fileIn(saveFolder, name);
        const auto installed = fileIn(install, name);
        if (!written.empty() || !forWriting)
            return written.empty() ? installed : written;
        return installed.empty() ? std::filesystem::path() : saveFolder / installed.lexically_relative(install);
    };
    // The game's last player (registry.txt: name, type, bytes in hex).
    std::ifstream registry(saveFolder / "registry.txt");
    std::string line;
    while (std::getline(registry, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        std::istringstream fields(line);
        std::string name;
        std::string type;
        std::string hex;
        if (!std::getline(fields, name, '\t') || !std::getline(fields, type, '\t') || !std::getline(fields, hex) ||
            type != "1" || name != "playerShortName")
            continue;
        std::string value;
        for (size_t i = 0; i + 1 < hex.size(); i += 2)
            if (const char c = char(std::strtoul(hex.substr(i, 2).c_str(), nullptr, 16)); c)
                value += c;
        if (const auto file = fileOf(value); !value.empty() && !file.empty())
            return file;
    }
    std::set<std::string> names;
    for (const auto &root : {saveFolder, install}) {
        const auto players = root.empty() ? std::filesystem::path() : entry(root, "player");
        std::error_code ec;
        if (!players.empty())
            for (const auto &e : std::filesystem::directory_iterator(players, ec))
                if (const auto name = e.path().filename().string(); !fileIn(root, name).empty())
                    names.insert(lower(name));
    }
    return names.size() == 1 ? fileOf(*names.begin()) : std::filesystem::path();
}

std::map<std::string, std::vector<int>> readPlayerKeys(const std::string &text, const std::string &gameId) {
    std::map<std::string, std::vector<int>> keys;
    std::vector<Line> lines;
    std::string newline;
    if (!parse(text, lines, newline))
        return keys;
    for (const auto &function : keyFunctions(gameId))
        for (const auto &line : lines)
            if (owns(function, line))
                keys[function.id].push_back(line.input);
    return keys;
}

PlayerBindingAdapter::PlayerBindingAdapter(const std::filesystem::path &saveFolder,
                                           const std::filesystem::path &install, const std::string &gameId)
    : _functions(keyFunctions(gameId)),
      _file(saveFolder.empty() ? std::filesystem::path() : playerFile(saveFolder, install, false)),
      _writeFile(_file.empty() ? std::filesystem::path() : playerFile(saveFolder, install, true)) {
    if (!_file.empty() && (_writeFile.empty() || !readFile(_file, _text)))
        _file.clear();
}

input::BindingSnapshot PlayerBindingAdapter::readBindings() const {
    std::vector<Line> lines;
    std::string newline;
    if (_file.empty() || !storageUnchanged() || !parse(_text, lines, newline))
        return {};
    auto snapshot = snapshotOf(_functions, lines);
    for (auto &[key, tokens] : snapshot)
        if (const auto preferred = _order.find(key); preferred != _order.end() && sameKeys(preferred->second, tokens))
            tokens = preferred->second;
    return snapshot;
}

bool PlayerBindingAdapter::storageUnchanged() const {
    std::string text;
    return !_file.empty() && readFile(_file, text) && text == _text;
}

bool PlayerBindingAdapter::prepare(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes,
                                   std::string &text) const {
    std::vector<Line> lines;
    std::string newline;
    if (_file.empty() || !storageUnchanged() || !parse(_text, lines, newline) || readBindings() != expected)
        return false;
    std::map<int, size_t> before;
    for (const auto &line : lines)
        before[line.function] += line.bind;
    // Each changed action gives up the keys it loses first, so keys can
    // move between actions; keys the launcher can't name stay.
    std::vector<std::pair<const KeyFunction *, std::vector<int>>> added;
    for (const auto &[key, tokens] : changes) {
        const auto *function = functionOf(_functions, key);
        if (!function || !expected.count(key) || !input::validBindingList(tokens))
            return false;
        std::vector<int> scans;
        for (const auto &token : tokens) {
            const int scan = tokenScan(token);
            if (scan < 0)
                return false;
            scans.push_back(scan);
        }
        // Keys it keeps keep their lines, so the file changes no more than
        // the game's own menu would change it.
        std::erase_if(lines, [&](const Line &line) {
            return owns(*function, line) && !scanToken(line.input).empty() &&
                   std::find(scans.begin(), scans.end(), line.input) == scans.end();
        });
        std::erase_if(scans, [&](int scan) {
            return std::any_of(lines.begin(), lines.end(),
                               [&](const Line &line) { return owns(*function, line) && line.input == scan; });
        });
        added.emplace_back(function, std::move(scans));
    }
    // In the Controls page's order, as the game's own defaults are.
    std::stable_sort(added.begin(), added.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    for (const auto &[function, scans] : added)
        for (const int scan : scans) {
            // A key the game has for anything else is taken; an axis's
            // line (no 0x2) names an axis, not a key.
            if (std::any_of(lines.begin(), lines.end(), [&](const Line &line) {
                    return line.bind && line.input < 256 && (line.flags & 0x2) && line.input == scan;
                }))
                return false;
            Line line;
            line.bind = true;
            line.function = function->function;
            line.input = scan;
            line.flags = function->reversed ? 0x6 : 0x2;
            line.text = "bind " + std::to_string(line.function) + " " + std::to_string(scan) +
                        (function->reversed ? " 0x6" : " 0x2");
            // After the function's last line, or before the first of a
            // later one, as the game orders them.
            auto at = std::find_if(lines.begin(), lines.end(), [&](const Line &other) {
                return (other.bind && other.function > line.function) || other.text == "end.";
            });
            for (auto it = lines.begin(); it != lines.end(); ++it)
                if (it->bind && it->function == line.function)
                    at = std::next(it);
            lines.insert(at, std::move(line));
        }
    // The Controls page takes eight bindings for an action; which lines
    // count isn't known, so all of the function's do.
    std::map<int, size_t> after;
    for (const auto &line : lines)
        after[line.function] += line.bind;
    for (const auto &[function, count] : after)
        if (count > std::max<size_t>(8, before[function]))
            return false;
    const auto readback = snapshotOf(_functions, lines);
    for (const auto &[key, tokens] : expected) {
        const auto changed = changes.find(key);
        if (!sameKeys(readback.at(key), changed != changes.end() ? changed->second : tokens))
            return false;
    }
    text.clear();
    for (const auto &line : lines)
        text += line.text + newline;
    if (!_text.empty() && _text.back() != '\n')
        text.erase(text.size() - newline.size());
    return true;
}

bool PlayerBindingAdapter::canApplyBindings(const input::BindingSnapshot &expected,
                                            const input::BindingSnapshot &changes) const {
    std::string text;
    return prepare(expected, changes, text);
}

bool PlayerBindingAdapter::applyBindings(const input::BindingSnapshot &expected,
                                         const input::BindingSnapshot &changes) {
    std::string text;
    if (!prepare(expected, changes, text))
        return false;
    if (changes.empty())
        return true;
    if (!replaceSaveFile(_writeFile, std::span(reinterpret_cast<const uint8_t *>(text.data()), text.size())))
        return false;
    _file = _writeFile;
    _text = std::move(text);
    return true;
}

} // namespace reluva::sith
