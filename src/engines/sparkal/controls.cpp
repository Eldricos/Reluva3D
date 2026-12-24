// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/sparkal/controls.h"

#include "common/events.h"
#include "common/save_replace.h"
#include "common/text.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <system_error>

namespace reluva::sparkal {

namespace {

constexpr size_t kHeaderSize = 28;
constexpr size_t kRecordSize = 24;
constexpr uint32_t kChunkSize = 8 + kRecordSize;
// The header's tags as the game writes them, each the other way round
// (formats/miff.md): SCUT twice.
constexpr char kTag[4] = {'T', 'U', 'C', 'S'};

uint32_t read32(const std::vector<uint8_t> &bytes, size_t at) {
    return uint32_t(bytes[at]) | uint32_t(bytes[at + 1]) << 8 | uint32_t(bytes[at + 2]) << 16 |
           uint32_t(bytes[at + 3]) << 24;
}

void put32(std::vector<uint8_t> &bytes, uint32_t value) {
    for (int i = 0; i < 4; ++i)
        bytes.push_back(uint8_t(value >> (8 * i)));
}

// The launcher's key names, each with the virtual key Windows gives it;
// Shift, Ctrl and Alt are left out, as the page refuses them.
const std::vector<std::pair<std::string, int>> &tokenKeys() {
    static const std::vector<std::pair<std::string, int>> kTokens = [] {
        std::vector<std::string> names;
        for (char c = 'A'; c <= 'Z'; ++c)
            names.push_back(std::string(1, c));
        for (char c = '0'; c <= '9'; ++c)
            names.push_back(std::string(1, c));
        for (int n = 1; n <= 12; ++n)
            names.push_back("F" + std::to_string(n));
        for (int n = 0; n <= 9; ++n)
            names.push_back("Keypad" + std::to_string(n));
        for (const char *name :
             {"Space",          "Enter",        "Tab",           "Backspace",   "Delete",    "UpArrow",
              "DownArrow",      "LeftArrow",    "RightArrow",    "Home",        "End",       "PageUp",
              "PageDown",       "Insert",       "KeypadDecimal", "KeypadEnter", "KeypadAdd", "KeypadSubtract",
              "KeypadMultiply", "KeypadDivide", "Comma",         "Period",      "Minus",     "Equal",
              "Slash",          "LeftBracket",  "RightBracket"})
            names.push_back(name);
        std::vector<std::pair<std::string, int>> tokens;
        for (const std::string &name : names) {
            const std::string token = "key:" + name;
            for (uint32_t key = 1; key < 0x200; ++key)
                if (input::reservesNativeKey({token}, key)) {
                    if (const int vk = keyVirtualKey(key); vk > 0)
                        tokens.emplace_back(token, vk);
                    break;
                }
        }
        return tokens;
    }();
    return kTokens;
}

const GameCommand *commandOf(const std::string &bindingKey) {
    for (const GameCommand &command : gameCommands())
        if (bindingKey == "binding.keyboard." + std::string(command.id))
            return &command;
    return nullptr;
}

bool sameKeys(std::vector<std::string> a, std::vector<std::string> b) {
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    return a == b;
}

bool readBytes(const std::filesystem::path &file, std::vector<uint8_t> &bytes) {
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return false;
    bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return !in.bad();
}

// A keyboard record the snapshot shows: one of the page's commands, by a
// key the launcher can name.
bool shownRecord(const InputRecord &record, const GameCommand &command) {
    return record.device == 0 && record.modifiers == 0 && int(record.command) == command.command &&
           !virtualKeyTokens(int(record.input)).empty();
}

input::BindingSnapshot snapshotOf(const std::vector<InputRecord> &records) {
    input::BindingSnapshot snapshot;
    for (const GameCommand &command : gameCommands()) {
        if (!command.onPage)
            continue;
        auto &tokens = snapshot["binding.keyboard." + std::string(command.id)];
        for (const InputRecord &record : records)
            if (keptRecord(record) && shownRecord(record, command))
                for (const std::string &token : virtualKeyTokens(int(record.input)))
                    if (std::find(tokens.begin(), tokens.end(), token) == tokens.end())
                        tokens.push_back(token);
    }
    return snapshot;
}

} // namespace

const std::vector<GameCommand> &gameCommands() {
    // The page's from the game's defaults (0x485d30), in its list's order
    // (string 150 and the command's number); the fixed from 0x4a22a0. The
    // Keyboard Command Chart gives the same keys.
    static const std::vector<GameCommand> kCommands = {
        {2, "fire", "Fire Active Weapon", {0x20}, true},
        {3, "next_weapon", "Cycle Through Weapons", {'W'}, true},
        {4, "link_weapons", "Link/Unlink Multiple Weapons", {'L'}, true},
        {5, "accelerate", "Accelerate", {0x26}, true},
        {6, "brake", "Brake", {0x28}, true},
        {7, "turn_right", "Turn Right", {0x27}, true},
        {8, "turn_left", "Turn Left", {0x25}, true},
        {9, "camera", "Change Camera View", {'C'}, true},
        {10, "mirror", "Toggle Rearview Mirror", {'M'}, true},
        {11, "chat", "Chat Box", {'Y'}, true},
        {12, "hopper", "Popper/Hopper", {'H'}, true},
        {13, "shields", "Shields", {'S'}, true},
        {14, "airfoil", "Airfoil", {'A'}, true},
        {15, "reverse", "Toggle Reverse/Forward", {0x09}, true},
        {16, "target", "Target Next Driver", {'T'}, true},
        {28, "help", "Help", {0x70}, false},
        {29, "requirements", "Show Scenario Requirements", {0x72}, false},
        {30, "dashboard", "Toggle Dashboard On/Off", {0x73}, false},
        {31, "map_mode", "Toggle Absolute/Relative Map Mode", {0x74}, false},
        {25, "self_destroy", "Self Destroy", {0x79}, false},
        {26, "zoom_in", "Zoom City Map In", {0xbb}, false},
        {27, "zoom_out", "Zoom City Map Out", {0xbd}, false},
        {32, "machine_gun", "Activate Machine Gun", {'1'}, false},
        {33, "missiles", "Activate Missiles", {'2'}, false},
        {34, "smoke", "Activate Smoke Screen", {'3'}, false},
        {35, "oil_slick", "Activate Oil Slick", {'4'}, false},
        {36, "mines", "Activate Mines", {'5'}, false},
        {63, "settings", "Settings Panel", {0x1b}, false},
    };
    return kCommands;
}

std::vector<input::Action> keyboardActions() {
    std::vector<input::Action> actions;
    for (const GameCommand &command : gameCommands()) {
        std::vector<std::string> defaults;
        for (const int vk : command.keys) {
            const auto tokens = virtualKeyTokens(vk);
            defaults.insert(defaults.end(), tokens.begin(), tokens.end());
        }
        input::Action action{command.id, command.label, "keyboard", std::move(defaults)};
        // Keys Windows gives the game as one go together.
        for (int vk = 1; vk < 0x100; ++vk)
            if (const auto tokens = virtualKeyTokens(vk); tokens.size() > 1)
                action.boundTogether.push_back(tokens);
        actions.push_back(std::move(action));
    }
    return actions;
}

std::vector<input::Action> pageActions() {
    std::vector<input::Action> actions = keyboardActions();
    std::erase_if(actions, [](const input::Action &action) {
        const GameCommand *command = commandOf(input::bindingKey(action));
        return !command || !command->onPage;
    });
    return actions;
}

std::vector<std::string> virtualKeyTokens(int vk) {
    std::vector<std::string> tokens;
    for (const auto &[token, key] : tokenKeys())
        if (key == vk)
            tokens.push_back(token);
    return tokens;
}

int tokenVirtualKey(const std::string &token) {
    for (const auto &[name, vk] : tokenKeys())
        if (name == token)
            return vk;
    return -1;
}

int keyVirtualKey(uint32_t key) {
    uint32_t vk = 0;
    uint32_t scan = 0;
    return x86::windowsKey(key, vk, scan) ? int(vk) : -1;
}

uint32_t virtualKeyKey(int vk) {
    static const std::map<int, uint32_t> kKeys = [] {
        std::map<int, uint32_t> keys;
        for (uint32_t key = 1; key < 0x200; ++key)
            if (const int code = keyVirtualKey(key); code > 0)
                keys.emplace(code, key); // the first: the main keyboard's before the keypad's
        return keys;
    }();
    const auto found = kKeys.find(vk);
    return found == kKeys.end() ? 0 : found->second;
}

bool reservedKey(int vk) {
    return vk == 0x90 || vk == 0x2c || vk == 0x1b || vk == 0x11 || vk == 0x10 || vk == 0x12;
}

std::optional<std::vector<InputRecord>> readInputConfig(const std::vector<uint8_t> &bytes) {
    // As 0x485990 reads it: the header's tags, then each chunk's record.
    if (bytes.size() < kHeaderSize || std::memcmp(bytes.data(), "MIFF", 4) != 0 ||
        std::memcmp(bytes.data() + 8, kTag, 4) != 0 || std::memcmp(bytes.data() + 12, kTag, 4) != 0)
        return std::nullopt;
    std::vector<InputRecord> records;
    size_t at = kHeaderSize;
    while (at + 8 <= bytes.size()) {
        const uint32_t size = read32(bytes, at + 4);
        if (size < 8 + kRecordSize || at + size > bytes.size())
            break;
        InputRecord r;
        r.device = read32(bytes, at + 8);
        r.command = read32(bytes, at + 12);
        r.input = read32(bytes, at + 16);
        r.modifiers = read32(bytes, at + 20);
        r.pressed = read32(bytes, at + 24);
        r.mode = read32(bytes, at + 28);
        records.push_back(r);
        at += size;
    }
    return records;
}

std::vector<uint8_t> writeInputConfig(const std::vector<InputRecord> &records) {
    // As 0x485c00 writes it: version 2, the tags, 1, the length, 1; then a
    // chunk tagged 0 for each record.
    std::vector<uint8_t> bytes = {'M', 'I', 'F', 'F'};
    put32(bytes, 2);
    bytes.insert(bytes.end(), kTag, kTag + 4);
    bytes.insert(bytes.end(), kTag, kTag + 4);
    put32(bytes, 1);
    put32(bytes, uint32_t(kHeaderSize + records.size() * kChunkSize));
    put32(bytes, 1);
    for (const InputRecord &r : records) {
        put32(bytes, 0);
        put32(bytes, kChunkSize);
        for (const uint32_t v : {r.device, r.command, r.input, r.modifiers, r.pressed, r.mode})
            put32(bytes, v);
    }
    return bytes;
}

const std::vector<InputRecord> &defaultRecords() {
    // As the game wrote them, its Controls page's OK after a key was added,
    // less that key: the keyboard's (0x485d30), then each joystick's.
    static const std::vector<InputRecord> kRecords = [] {
        std::vector<InputRecord> records = {
            {0, 5, 0x26, 0, 0, 3},  {0, 6, 0x28, 0, 0, 3}, {0, 7, 0x27, 0, 0, 3}, {0, 8, 0x25, 0, 0, 3},
            {0, 15, 0x09, 0, 1, 3}, {0, 2, 0x20, 0, 0, 3}, {0, 3, 'W', 0, 1, 3},  {0, 4, 'L', 0, 1, 0},
            {0, 9, 'C', 0, 1, 3},   {0, 10, 'M', 0, 1, 3}, {0, 16, 'T', 0, 1, 3}, {0, 14, 'A', 0, 1, 3},
            {0, 12, 'H', 0, 1, 3},  {0, 13, 'S', 0, 1, 3}, {0, 11, 'Y', 0, 1, 0},
        };
        for (uint32_t joystick = 1; joystick <= 4; ++joystick)
            for (const InputRecord &r : std::vector<InputRecord>{{joystick, 2, 6, 0, 0, 0},
                                                                 {joystick, 3, 7, 0, 1, 0},
                                                                 {joystick, 38, 0, 0, 0, 0},
                                                                 {joystick, 37, 1, 0, 0, 0},
                                                                 {joystick, 22, 8, 0, 0, 0},
                                                                 {joystick, 21, 9, 0, 0, 0}})
                records.push_back(r);
        return records;
    }();
    return kRecords;
}

bool keptRecord(const InputRecord &r) {
    // 0x4864a0: the keyboard's keys but the reserved, a joystick's first
    // 14 inputs; no modifier; a command the page sets (0x486590).
    if (r.device > 4 || r.modifiers != 0)
        return false;
    if (r.device == 0 ? reservedKey(int(r.input)) : r.input >= 14)
        return false;
    const uint32_t c = r.command;
    return (c >= 2 && c <= 16) || c == 21 || c == 22 || c == 37 || c == 38;
}

std::map<std::string, std::vector<int>> commandKeys(const std::optional<std::vector<InputRecord>> &records) {
    const std::vector<InputRecord> &kept = records ? *records : defaultRecords();
    std::map<std::string, std::vector<int>> keys;
    for (const GameCommand &command : gameCommands()) {
        auto &list = keys[command.id];
        if (!command.onPage) {
            list = command.keys;
            continue;
        }
        for (const InputRecord &r : kept)
            if (keptRecord(r) && r.device == 0 && int(r.command) == command.command &&
                std::find(list.begin(), list.end(), int(r.input)) == list.end())
                list.push_back(int(r.input));
    }
    return keys;
}

std::filesystem::path inputConfigFile(const std::filesystem::path &saveFolder, const std::filesystem::path &install,
                                      bool forWriting) {
    auto find = [](const std::filesystem::path &folder) {
        std::error_code ec;
        if (folder.empty())
            return std::filesystem::path();
        for (const auto &entry : std::filesystem::directory_iterator(folder, ec))
            if (entry.is_regular_file(ec) && text::toLower(entry.path().filename().string()) == "input.cfg")
                return entry.path();
        return std::filesystem::path();
    };
    const std::filesystem::path saved = find(saveFolder);
    if (forWriting)
        return saved.empty() && !saveFolder.empty() ? saveFolder / "input.cfg" : saved;
    return saved.empty() ? find(install) : saved;
}

std::optional<std::vector<InputRecord>> readGameRecords(const std::filesystem::path &saveFolder,
                                                        const std::filesystem::path &install) {
    std::vector<uint8_t> bytes;
    const std::filesystem::path file = inputConfigFile(saveFolder, install, false);
    if (file.empty() || !readBytes(file, bytes))
        return std::nullopt;
    return readInputConfig(bytes);
}

InputConfigBindingAdapter::InputConfigBindingAdapter(const std::filesystem::path &saveFolder,
                                                     const std::filesystem::path &install)
    : _saveFolder(saveFolder), _install(install), _file(inputConfigFile(saveFolder, install, false)),
      _writeFile(inputConfigFile(saveFolder, install, true)) {
    _exists = !_file.empty() && readBytes(_file, _bytes);
    if (!_exists)
        _file.clear();
}

input::BindingSnapshot InputConfigBindingAdapter::readBindings() const {
    if (_writeFile.empty() || !storageUnchanged())
        return {};
    // A file the game can't read leaves it its defaults.
    std::optional<std::vector<InputRecord>> records;
    if (_exists)
        records = readInputConfig(_bytes);
    auto snapshot = snapshotOf(records ? *records : defaultRecords());
    for (auto &[key, tokens] : snapshot)
        if (const auto preferred = _order.find(key); preferred != _order.end() && sameKeys(preferred->second, tokens))
            tokens = preferred->second;
    return snapshot;
}

bool InputConfigBindingAdapter::storageUnchanged() const {
    if (!_exists)
        return inputConfigFile(_saveFolder, _install, false).empty();
    std::vector<uint8_t> bytes;
    return readBytes(_file, bytes) && bytes == _bytes;
}

bool InputConfigBindingAdapter::prepare(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes,
                                        std::vector<InputRecord> &records) const {
    if (_writeFile.empty() || !storageUnchanged() || readBindings() != expected)
        return false;
    std::optional<std::vector<InputRecord>> read;
    if (_exists)
        read = readInputConfig(_bytes);
    records = read ? *read : defaultRecords();
    // Each changed command gives up the keys it loses first, so keys can
    // move between commands; records the snapshot doesn't show stay.
    std::vector<std::pair<const GameCommand *, std::vector<int>>> added;
    for (const auto &[key, tokens] : changes) {
        const GameCommand *command = commandOf(key);
        if (!command || !command->onPage || !expected.count(key) || !input::validBindingList(tokens))
            return false;
        std::vector<int> keys;
        for (const std::string &token : tokens) {
            const int vk = tokenVirtualKey(token);
            if (vk < 0 || reservedKey(vk))
                return false;
            if (std::find(keys.begin(), keys.end(), vk) == keys.end())
                keys.push_back(vk);
        }
        std::erase_if(records, [&](const InputRecord &r) {
            return keptRecord(r) && shownRecord(r, *command) &&
                   std::find(keys.begin(), keys.end(), int(r.input)) == keys.end();
        });
        std::erase_if(keys, [&](int vk) {
            return std::any_of(records.begin(), records.end(), [&](const InputRecord &r) {
                return keptRecord(r) && shownRecord(r, *command) && int(r.input) == vk;
            });
        });
        added.emplace_back(command, std::move(keys));
    }
    // A key the page shows red, another command's, can't be given; new
    // keys go last, as the page adds them.
    for (const auto &[command, keys] : added)
        for (const int vk : keys) {
            if (std::any_of(records.begin(), records.end(),
                            [&](const InputRecord &r) { return keptRecord(r) && r.device == 0 && int(r.input) == vk; }))
                return false;
            records.push_back({0, uint32_t(command->command), uint32_t(vk), 0, 0, 0});
        }
    const auto readback = snapshotOf(records);
    for (const auto &[key, tokens] : expected) {
        const auto changed = changes.find(key);
        const auto now = readback.find(key);
        if (now == readback.end() || !sameKeys(now->second, changed != changes.end() ? changed->second : tokens))
            return false;
    }
    return true;
}

bool InputConfigBindingAdapter::canApplyBindings(const input::BindingSnapshot &expected,
                                                 const input::BindingSnapshot &changes) const {
    std::vector<InputRecord> records;
    return prepare(expected, changes, records);
}

bool InputConfigBindingAdapter::applyBindings(const input::BindingSnapshot &expected,
                                              const input::BindingSnapshot &changes) {
    std::vector<InputRecord> records;
    if (!prepare(expected, changes, records))
        return false;
    if (changes.empty())
        return true;
    std::vector<uint8_t> bytes = writeInputConfig(records);
    if (!replaceSaveFile(_writeFile, bytes))
        return false;
    _file = _writeFile;
    _exists = true;
    _bytes = std::move(bytes);
    return true;
}

} // namespace reluva::sparkal
