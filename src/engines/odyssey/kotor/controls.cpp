// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/kotor/controls.h"

#include "common/events.h"
#include "common/fs.h"
#include "common/save_replace.h"
#include "engines/odyssey/formats/two_da.h"
#include "engines/odyssey/kotor/game_ini.h"

#include <array>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <set>

namespace reluva::odyssey::kotor {

namespace {

constexpr std::string_view kSection = "Keymapping";

// The launcher's names for bindablekeys.2da's rows, by row: "" where it
// has none (Print Screen, Caps Lock, Pause).
constexpr std::array<std::string_view, 85> kKeyNames = {
    "Enter",
    "LeftArrow",
    "RightArrow",
    "UpArrow",
    "DownArrow",
    "Keypad1",
    "Keypad2",
    "Keypad3",
    "Keypad4",
    "Keypad5",
    "Keypad6",
    "Keypad7",
    "Keypad8",
    "Keypad9",
    "Keypad0",
    "KeypadDecimal",
    "KeypadSubtract",
    "KeypadAdd",
    "LeftShift",
    "RightShift",
    "LeftAlt",
    "RightAlt",
    "LeftCtrl",
    "RightCtrl",
    "Tab",
    "Escape",
    "Home",
    "End",
    "PageUp",
    "PageDown",
    "Insert",
    "Delete",
    "",
    "F1",
    "F2",
    "F3",
    "F4",
    "F5",
    "F6",
    "F7",
    "F8",
    "F9",
    "F10",
    "F11",
    "F12",
    "A",
    "B",
    "C",
    "D",
    "E",
    "F",
    "G",
    "H",
    "I",
    "J",
    "K",
    "L",
    "M",
    "N",
    "O",
    "P",
    "Q",
    "R",
    "S",
    "T",
    "U",
    "V",
    "W",
    "X",
    "Y",
    "Z",
    "1",
    "2",
    "3",
    "4",
    "5",
    "6",
    "7",
    "8",
    "9",
    "0",
    "Space",
    "KeypadEnter",
    "",
    "",
};

bool readFile(const std::filesystem::path &file, bool &exists, std::string &bytes) {
    std::error_code ec;
    exists = std::filesystem::exists(file, ec);
    bytes.clear();
    if (ec)
        return false;
    if (!exists)
        return true;
    if (!std::filesystem::is_regular_file(file, ec) || ec)
        return false;
    std::ifstream in(file, std::ios::binary);
    bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return !in.bad();
}

std::string bindingKeyOf(const ControlAction &action) {
    return std::string("binding.") + action.context + "." + action.id;
}

// The number the program takes from a value: atoi's, leading digits after
// any spaces and a sign, 0 for none (0x5e2200).
KeyCode valueKey(const std::string &value) {
    return KeyCode(std::atoi(value.c_str()));
}

// A line's key as GameIni matches it: the text before its first '='.
std::string_view keyOfLine(std::string_view line) {
    const size_t eq = line.find('=');
    return eq == std::string_view::npos ? std::string_view() : line.substr(0, eq);
}

} // namespace

const std::vector<ControlAction> &controlTable() {
    static const std::vector<ControlAction> kTable = {
        {"action204", "select_previous", "Select Previous (Left)", "play", 0, 100, 67},
        {"action205", "select_next", "Select Next (Right)", "play", 0, 110, 55},
        {"action206", "change_leader", "Change Leader", "play", 1, 200, 30},
        {"action207", "solo_mode", "Solo Mode", "play", 1, 210, 72},
        {"action208", "free_look", "Free Look", "play", 0, 70, 89},
        {"action209", "equipment", "Equipment Screen", "play", 1, 180, 71},
        {"action210", "inventory", "Inventory Screen", "play", 1, 170, 59},
        {"action211", "character", "Character Screen", "play", 1, 160, 66},
        {"action212", "skills_and_feats", "Skills and Feats", "play", 1, 140, 61},
        {"action213", "messages", "Messages Screen", "play", 1, 110, 60},
        {"action214", "quests", "Quest Screen", "play", 1, 130, 62},
        {"action215", "map", "Map Screen", "play", 1, 120, 63},
        {"action216", "options", "Options Screen", "play", 1, 150, 65},
        {"action217", "minigame_action", "Mini-Game Action", "minigame", 2, 50, 87},
        {"action218", "quick_save", "Quick Save", "play", 1, 250, 42},
        {"action219", "look_about", "Look About", "play", 0, 80, 28},
        {"action225", "tooltips", "Tooltips", "play", 1, 240, 70},
        {"action226", "left_action", "Activate Left Action", "play", 1, 40, 77},
        {"action228", "middle_action", "Activate Middle Action", "play", 1, 50, 78},
        {"action230", "right_action", "Activate Right Action", "play", 1, 60, 79},
        {"action232", "friendly_power", "Activate Friendly Power", "play", 1, 70, 80},
        {"action234", "medical_item", "Activate Medical Item", "play", 1, 80, 81},
        {"action236", "mine", "Activate Mine", "play", 1, 100, 83},
        {"action238", "other_item", "Activate Non-Medical Item", "play", 1, 90, 82},
        {"action239", "default_action", "Default Action", "play", 1, 30, 68},
        {"action240", "cancel_combat", "Cancel Combat", "play", 1, 190, 56},
        {"action241", "pause", "Pause Game", "play", 1, 20, 87},
        {"action242", "flourish", "Flourish Weapon", "play", 1, 230, 74},
        {"action243", "previous_menu", "Previous Menu", "menus", 1, 270, 67},
        {"action244", "next_menu", "Next Menu", "menus", 1, 280, 55},
        {"action245", "clear_action", "Clear Combat Action", "play", 1, 290, 75},
        {"action253", "minigame_pause", "Pause Mini-Game", "minigame", 2, 60, 31},
        {"action263", "quick_load", "Quick Load", "play", 1, 260, 43},
        {"action264", "stealth", "Toggle Stealth", "play", 1, 220, 57},
        {"action280a", "forward", "Move Forward", "play", 0, 10, 73},
        {"action280b", "backward", "Move Backwards", "play", 0, 20, 69},
        {"action281a", "left", "Move Left", "play", 0, 30, 76},
        {"action281b", "right", "Move Right", "play", 0, 40, 53},
        {"action282a", "forward", "Move Forward", "minigame", 2, 10, 73},
        {"action282b", "backward", "Move Backwards", "minigame", 2, 20, 69},
        {"action283a", "left", "Move Left", "minigame", 2, 30, 51},
        {"action283b", "right", "Move Right", "minigame", 2, 40, 54},
        {"action284a", "camera_left", "Pan Camera Left", "play", 0, 50, 51},
        {"action284b", "camera_right", "Pan Camera Right", "play", 0, 60, 54},
    };
    return kTable;
}

std::string keymappingKey(std::string_view row) {
    std::string key = "Action";
    for (const char c : row.substr(std::min<size_t>(row.size(), 6)))
        key += char(std::toupper(static_cast<unsigned char>(c)));
    return key;
}

std::string checkControlTable(const TwoDA &keymap) {
    std::string problems;
    std::set<std::string> listed;
    for (const ControlAction &action : controlTable()) {
        listed.insert(action.row);
        const int row = keymap.rowIndex(action.row);
        auto number = [&](std::string_view column) {
            return row < 0 ? -1 : std::atoi(std::string(keymap.cell(size_t(row), column)).c_str());
        };
        if (row < 0)
            problems += std::string(action.row) + " isn't in the table; ";
        else if (number("language0") != action.key || number("page") != action.page ||
                 number("sortpos") != action.sortPos)
            problems += std::string(action.row) + " differs; ";
    }
    for (size_t row = 0; row < keymap.rows(); ++row)
        if (keymap.cell(row, "remappable") == "1" && keymap.cell(row, "disabled") == "0" &&
            !listed.count(keymap.rowLabel(row)))
            problems += keymap.rowLabel(row) + " isn't listed; ";
    return problems;
}

std::string keyToken(KeyCode code) {
    const KeyCode row = code - kFirstKeyCode;
    if (row < 0 || size_t(row) >= kKeyNames.size() || kKeyNames[size_t(row)].empty())
        return {};
    return "key:" + std::string(kKeyNames[size_t(row)]);
}

KeyCode tokenKey(std::string_view token) {
    if (!token.starts_with("key:"))
        return -1;
    for (size_t row = 0; row < kKeyNames.size(); ++row)
        if (!kKeyNames[row].empty() && kKeyNames[row] == token.substr(4))
            return KeyCode(row) + kFirstKeyCode;
    return -1;
}

KeyCode eventKey(uint32_t key) {
    std::string name;
    if (key >= 'a' && key <= 'z')
        name = std::string(1, char(key - 'a' + 'A'));
    else if (key >= '0' && key <= '9')
        name = std::string(1, char(key));
    else if (key >= key::kF1 && key < key::kF1 + 12)
        name = "F" + std::to_string(key - key::kF1 + 1);
    else if (key >= key::kKp0 && key < key::kKp0 + 10)
        name = "Keypad" + std::to_string(key - key::kKp0);
    else {
        static const std::map<uint32_t, std::string_view> kNamed = {
            {key::kReturn, "Enter"},
            {key::kLeft, "LeftArrow"},
            {key::kRight, "RightArrow"},
            {key::kUp, "UpArrow"},
            {key::kDown, "DownArrow"},
            {key::kKpPeriod, "KeypadDecimal"},
            {key::kKpMinus, "KeypadSubtract"},
            {key::kKpPlus, "KeypadAdd"},
            {key::kLShift, "LeftShift"},
            {key::kRShift, "RightShift"},
            {key::kLAlt, "LeftAlt"},
            {key::kRAlt, "RightAlt"},
            {key::kLCtrl, "LeftCtrl"},
            {key::kRCtrl, "RightCtrl"},
            {key::kTab, "Tab"},
            {key::kEscape, "Escape"},
            {key::kHome, "Home"},
            {key::kEnd, "End"},
            {key::kPageUp, "PageUp"},
            {key::kPageDown, "PageDown"},
            {key::kInsert, "Insert"},
            {key::kDelete, "Delete"},
            {key::kSpace, "Space"},
            {key::kKpEnter, "KeypadEnter"},
        };
        const auto it = kNamed.find(key);
        if (it == kNamed.end())
            return -1;
        name = it->second;
    }
    return tokenKey("key:" + name);
}

std::vector<input::Action> controlActions() {
    std::vector<input::Action> actions;
    for (const ControlAction &c : controlTable()) {
        input::Action a;
        a.id = c.id;
        a.label = c.label;
        a.context = c.context;
        if (const std::string token = keyToken(c.key); !token.empty())
            a.defaultBindings.push_back(token);
        a.oneBinding = true;
        // The game finds an action by its key, so two in one place can't share one.
        a.exclusive = true;
        actions.push_back(std::move(a));
    }
    return actions;
}

std::vector<KeyCode> controlKeys(const GameIni &ini) {
    std::vector<KeyCode> keys;
    for (const ControlAction &c : controlTable()) {
        const std::optional<std::string> v = ini.value(kSection, keymappingKey(c.row));
        keys.push_back(v ? valueKey(*v) : c.key);
    }
    return keys;
}

std::string withControlKeys(std::string_view text, const std::vector<KeyCode> &keys) {
    std::string out(text);
    const std::vector<KeyCode> before = controlKeys(GameIni(text));
    for (size_t i = 0; i < keys.size() && i < before.size(); ++i)
        if (keys[i] != before[i])
            out = withIniValue(out, kSection, keymappingKey(controlTable()[i].row), std::to_string(keys[i]));
    return out;
}

std::string withIniValue(std::string_view text, std::string_view section, std::string_view key,
                         std::string_view value) {
    const size_t firstEnd = text.find('\n');
    const std::string eol =
        firstEnd != std::string_view::npos && firstEnd > 0 && text[firstEnd - 1] == '\r' ? "\r\n" : "\n";
    const std::string header = "[" + std::string(section) + "]";
    const std::string line = std::string(key) + "=" + std::string(value);
    // Each line's start and its end before the line break.
    size_t at = 0;
    bool inSection = false;
    bool seenSection = false;
    size_t sectionEnd = std::string_view::npos; // after the section's last line that isn't blank
    while (at < text.size()) {
        size_t next = text.find('\n', at);
        next = next == std::string_view::npos ? text.size() : next + 1;
        std::string_view l = text.substr(at, next - at);
        while (!l.empty() && (l.back() == '\n' || l.back() == '\r'))
            l.remove_suffix(1);
        if (!l.empty() && l[0] == '[') {
            if (inSection)
                break;
            inSection = !seenSection && l.starts_with(header);
            seenSection = seenSection || inSection;
            if (inSection)
                sectionEnd = next;
        } else if (inSection) {
            if (keyOfLine(l) == key)
                return std::string(text.substr(0, at)) + line + std::string(text.substr(at + l.size()));
            if (!l.empty())
                sectionEnd = next;
        }
        at = next;
    }
    std::string out(text);
    if (seenSection) {
        // A last line without its break gets one first.
        const bool broken = sectionEnd > 0 && text[sectionEnd - 1] != '\n';
        out.insert(sectionEnd, (broken ? eol : "") + line + eol);
        return out;
    }
    if (!out.empty() && out.back() != '\n')
        out += eol;
    out += header + eol + line + eol;
    return out;
}

ControlsBindingAdapter::ControlsBindingAdapter(const std::filesystem::path &folder) {
    if (folder.empty())
        return;
    const std::optional<std::filesystem::path> found = fs::findFile(folder, "swkotor.ini");
    _file = found ? *found : folder / "swkotor.ini";
    if (!readFile(_file, _exists, _bytes))
        _file.clear();
}

input::BindingSnapshot ControlsBindingAdapter::readBindings() const {
    if (_file.empty() || !storageUnchanged())
        return {};
    const std::vector<KeyCode> keys = controlKeys(GameIni(_bytes));
    input::BindingSnapshot snapshot;
    for (size_t i = 0; i < controlTable().size(); ++i) {
        const std::string token = keyToken(keys[i]);
        snapshot[bindingKeyOf(controlTable()[i])] =
            token.empty() ? std::vector<std::string>{} : std::vector<std::string>{token};
    }
    return snapshot;
}

bool ControlsBindingAdapter::storageUnchanged() const {
    bool exists = false;
    std::string bytes;
    return !_file.empty() && readFile(_file, exists, bytes) && exists == _exists && bytes == _bytes;
}

bool ControlsBindingAdapter::prepare(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes,
                                     std::string &out) const {
    if (readBindings() != expected)
        return false;
    const std::vector<KeyCode> keys = controlKeys(GameIni(_bytes));
    std::map<std::string, size_t> byKey;
    for (size_t i = 0; i < controlTable().size(); ++i)
        byKey.emplace(bindingKeyOf(controlTable()[i]), i);
    std::vector<KeyCode> after = keys;
    for (const auto &[key, tokens] : changes) {
        const auto found = byKey.find(key);
        // One key an action, as the menu takes it; a key the launcher can't
        // name (Caps Lock) can't be given back once taken away.
        if (found == byKey.end() || !expected.count(key) || tokens.size() != 1 || tokenKey(tokens[0]) < 0 ||
            keyToken(keys[found->second]).empty())
            return false;
        after[found->second] = tokenKey(tokens[0]);
    }
    out = _bytes;
    for (size_t i = 0; i < after.size(); ++i)
        if (after[i] != keys[i])
            out = withIniValue(out, kSection, keymappingKey(controlTable()[i].row), std::to_string(after[i]));
    return true;
}

bool ControlsBindingAdapter::canApplyBindings(const input::BindingSnapshot &expected,
                                              const input::BindingSnapshot &changes) const {
    std::string out;
    return prepare(expected, changes, out);
}

bool ControlsBindingAdapter::applyBindings(const input::BindingSnapshot &expected,
                                           const input::BindingSnapshot &changes) {
    std::string out;
    if (!prepare(expected, changes, out))
        return false;
    const std::vector<uint8_t> bytes(out.begin(), out.end());
    if (out != _bytes && !replaceSaveFile(_file, bytes))
        return false;
    _exists = _exists || out != _bytes;
    _bytes = out;
    return true;
}

} // namespace reluva::odyssey::kotor
