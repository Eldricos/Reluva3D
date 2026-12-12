// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nfs/nfs3/controls.h"
#include "common/save_replace.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include <set>

namespace reluva::nfs::nfs3 {
namespace {

// A key the launcher and the game can both name. `character` is the
// record's fourth byte: the character the key types, upper case, 0 for
// none ('Q' and ' ' seen in a config.dat the game wrote, 0 for the
// keypad's digits).
struct KeyInfo {
    uint8_t scan;
    std::string host;
    uint8_t character;
    std::vector<std::string> tokens;
};

const std::vector<KeyInfo> &keyTable() {
    static const std::vector<KeyInfo> kTable = [] {
        std::vector<KeyInfo> keys;
        const uint8_t letters[26] = {0x1e, 0x30, 0x2e, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32,
                                     0x31, 0x18, 0x19, 0x10, 0x13, 0x1f, 0x14, 0x16, 0x2f, 0x11, 0x2d, 0x15, 0x2c};
        for (int i = 0; i < 26; ++i)
            keys.push_back(
                {letters[i], std::string(1, char('a' + i)), uint8_t('A' + i), {std::string("key:") + char('A' + i)}});
        for (int digit = 0; digit < 10; ++digit)
            keys.push_back({uint8_t(digit ? 1 + digit : 0x0b),
                            std::to_string(digit),
                            uint8_t('0' + digit),
                            {"key:" + std::to_string(digit)}});
        // The keypad's digits as the game reads them, Num Lock off.
        const uint8_t keypad[10] = {0x52, 0x4f, 0x50, 0x51, 0x4b, 0x4c, 0x4d, 0x47, 0x48, 0x49};
        for (int digit = 0; digit < 10; ++digit)
            keys.push_back({keypad[digit], "kp" + std::to_string(digit), 0, {"key:Keypad" + std::to_string(digit)}});
        const uint8_t function[10] = {0x3b, 0x3c, 0x3d, 0x3e, 0x3f, 0x40, 0x41, 0x42, 0x43, 0x44};
        for (int n = 0; n < 10; ++n)
            keys.push_back({function[n], "f" + std::to_string(n + 1), 0, {"key:F" + std::to_string(n + 1)}});
        // Tab is left out: which character the game records for it isn't known.
        const std::vector<KeyInfo> named = {
            {0x39, "space", ' ', {"key:Space"}},
            {0x1c, "enter", '\r', {"key:Enter"}},
            {0x0e, "backspace", '\b', {"key:Backspace"}},
            {0xc8, "up", 0, {"key:UpArrow"}},
            {0xd0, "down", 0, {"key:DownArrow"}},
            {0xcb, "left", 0, {"key:LeftArrow"}},
            {0xcd, "right", 0, {"key:RightArrow"}},
            {0xc7, "home", 0, {"key:Home"}},
            {0xcf, "end", 0, {"key:End"}},
            {0xc9, "pageup", 0, {"key:PageUp"}},
            {0xd1, "pagedown", 0, {"key:PageDown"}},
            {0xd2, "insert", 0, {"key:Insert"}},
            {0xd3, "delete", 0, {"key:Delete"}},
            // The game's one Shift, Ctrl and Alt: either side.
            {0x2a, "shift", 0, {"key:LeftShift", "key:RightShift"}},
            {0x1d, "ctrl", 0, {"key:LeftCtrl", "key:RightCtrl"}},
            {0x38, "alt", 0, {"key:LeftAlt", "key:RightAlt"}},
            {0x33, ",", ',', {"key:Comma"}},
            {0x34, ".", '.', {"key:Period"}},
            {0x0c, "-", '-', {"key:Minus"}},
            {0x35, "/", '/', {"key:Slash"}},
        };
        keys.insert(keys.end(), named.begin(), named.end());
        return keys;
    }();
    return kTable;
}

const KeyInfo *byScan(int scan) {
    for (const auto &key : keyTable())
        if (key.scan == scan)
            return &key;
    return nullptr;
}

// The table entry a physical key is (Reluva's key code), or null.
const KeyInfo *byKey(uint32_t key) {
    for (const auto &info : keyTable())
        if (input::reservesNativeKey(info.tokens, key))
            return &info;
    return nullptr;
}

bool sameKeys(std::vector<std::string> a, std::vector<std::string> b) {
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    return a == b;
}

std::string lower(std::string s) {
    for (char &c : s)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// `relative` under `base`, each name matched ignoring case where it's
// there; the rest as given.
std::filesystem::path findIgnoringCase(const std::filesystem::path &base, const std::filesystem::path &relative) {
    auto path = base;
    bool exists = true;
    for (const auto &part : relative) {
        if (exists) {
            std::error_code ec;
            std::filesystem::path found;
            for (const auto &entry : std::filesystem::directory_iterator(path, ec))
                if (lower(entry.path().filename().string()) == lower(part.string())) {
                    found = entry.path();
                    break;
                }
            if (!found.empty()) {
                path = found;
                continue;
            }
            exists = false;
        }
        path /= part;
    }
    return path;
}

bool readFile(const std::filesystem::path &file, std::string &bytes) {
    bytes.clear();
    std::error_code ec;
    if (file.empty() || !std::filesystem::is_regular_file(file, ec))
        return !std::filesystem::exists(file, ec) && !ec;
    std::ifstream in(file, std::ios::binary);
    bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return !in.bad();
}

bool isConfig(const std::string &bytes) {
    if (bytes.size() != kConfigSize)
        return false;
    uint32_t size = 0;
    for (int i = 3; i >= 0; --i)
        size = size << 8 | uint8_t(bytes[size_t(i)]);
    return size == kConfigSize;
}

} // namespace

const std::vector<KeyControl> &keyControls() {
    // In the order of config.dat's records; each named by the input bit its
    // default key sets (net.md, The input word) and keypad 6 steering right.
    static const std::vector<KeyControl> kControls = {
        {"steer_right", "Steer right", 0x4d},
        {"steer_left", "Steer left", 0x4b},
        {"gas", "Gas", 0x48},
        {"brake", "Brake", 0x50},
        {"handbrake", "Handbrake", 0x39},
        {"shift_up", "Shift up", 0x1e},
        {"shift_down", "Shift down", 0x2c},
        {"change_view", "Change view", 0x2e},
        {"horn", "Horn or siren", 0x23},
        {"look_back", "Look back", 0x30},
        {"reset_car", "Reset car", 0x13},
        {"spike_strip", "Spike strip (pursuit)", 0x1f},
        {"headlights", "Headlights", 0x26},
    };
    return kControls;
}

std::vector<input::Action> keyboardActions() {
    std::vector<input::Action> actions;
    for (const auto &control : keyControls()) {
        input::Action action{control.id, control.label, "keyboard", scanTokens(control.scan), false};
        // A key here and on the virtual controller would do both.
        action.conflictContext = "controller";
        actions.push_back(std::move(action));
    }
    return actions;
}

std::vector<std::string> scanTokens(uint8_t scan) {
    const auto *key = byScan(scan);
    return key ? key->tokens : std::vector<std::string>{};
}

int tokensScan(const std::vector<std::string> &tokens) {
    for (const auto &key : keyTable())
        if (sameKeys(key.tokens, tokens))
            return key.scan;
    return -1;
}

std::string scanKeyName(uint8_t scan) {
    const auto *key = byScan(scan);
    return key ? key->host : std::string();
}

std::filesystem::path configFile(const std::filesystem::path &install, const std::filesystem::path &overlay,
                                 bool forWriting) {
    const std::filesystem::path relative = std::filesystem::path("FeData") / "config" / "config.dat";
    auto own = overlay.empty() ? std::filesystem::path() : findIgnoringCase(overlay, relative);
    std::error_code ec;
    if (forWriting || (!own.empty() && std::filesystem::exists(own, ec)))
        return own;
    return install.empty() ? std::filesystem::path() : findIgnoringCase(install, relative);
}

bool readKeys(const std::string &bytes, std::map<std::string, int> &keys) {
    keys.clear();
    if (!isConfig(bytes))
        return false;
    const auto &controls = keyControls();
    for (size_t i = 0; i < controls.size(); ++i) {
        const auto *record = reinterpret_cast<const uint8_t *>(bytes.data()) + kKeysAt + 4 * i;
        // 4 is a key's (the only kind seen); a controller's is kept as the game has it.
        const bool key = record[0] == 4 && record[2] == 0 && byScan(record[1]);
        keys[controls[i].id] = key ? record[1] : -1;
    }
    return true;
}

KeyBindingAdapter::KeyBindingAdapter(const std::filesystem::path &install, const std::filesystem::path &overlay)
    : _install(install), _overlay(overlay), _file(configFile(install, overlay, false)) {
    if (_overlay.empty() || !readFile(_file, _bytes))
        _file.clear();
}

input::BindingSnapshot KeyBindingAdapter::readBindings() const {
    input::BindingSnapshot snapshot;
    std::map<std::string, int> keys;
    if (_file.empty() || !storageUnchanged() || !readKeys(_bytes, keys))
        return snapshot;
    for (const auto &control : keyControls())
        if (const int scan = keys.at(control.id); scan >= 0)
            snapshot["binding.keyboard." + std::string(control.id)] = scanTokens(uint8_t(scan));
    return snapshot;
}

bool KeyBindingAdapter::storageUnchanged() const {
    std::string bytes;
    return !_file.empty() && configFile(_install, _overlay, false) == _file && readFile(_file, bytes) &&
           bytes == _bytes;
}

bool KeyBindingAdapter::prepare(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes,
                                std::string &bytes) const {
    std::map<std::string, int> keys;
    if (_file.empty() || !storageUnchanged() || !readKeys(_bytes, keys) || readBindings() != expected)
        return false;
    for (const auto &[key, tokens] : changes) {
        if (!key.starts_with("binding.keyboard.") || !expected.count(key))
            return false;
        // One key an action: the game has no empty binding to give.
        const int scan = tokensScan(tokens);
        if (scan < 0)
            return false;
        keys.at(key.substr(17)) = scan;
    }
    std::set<int> used;
    for (const auto &[id, scan] : keys)
        if (scan >= 0 && !used.insert(scan).second)
            return false;
    bytes = _bytes;
    const auto &controls = keyControls();
    for (size_t i = 0; i < controls.size(); ++i) {
        if (!changes.count("binding.keyboard." + std::string(controls[i].id)))
            continue;
        const auto *key = byScan(keys.at(controls[i].id));
        const char record[4] = {4, char(key->scan), 0, char(key->character)};
        std::copy(record, record + 4, bytes.begin() + std::ptrdiff_t(kKeysAt + 4 * i));
    }
    return true;
}

bool KeyBindingAdapter::canApplyBindings(const input::BindingSnapshot &expected,
                                         const input::BindingSnapshot &changes) const {
    std::string bytes;
    return prepare(expected, changes, bytes);
}

bool KeyBindingAdapter::applyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) {
    std::string bytes;
    if (!prepare(expected, changes, bytes))
        return false;
    if (changes.empty())
        return true;
    // Into the overlay, which the game reads first, never the install.
    const auto target = configFile(_install, _overlay, true);
    if (!replaceSaveFile(target, std::span(reinterpret_cast<const uint8_t *>(bytes.data()), bytes.size())))
        return false;
    _file = target;
    _bytes = std::move(bytes);
    return true;
}

void KeyTranslation::configure(std::map<std::string, std::vector<std::string>> overrides) {
    _overrides = std::move(overrides);
    _held.clear();
}

std::optional<std::vector<std::string>> KeyTranslation::press(uint32_t key) {
    if (_overrides.empty())
        return std::nullopt;
    const auto *info = byKey(key);
    auto nativeOf = [&](const std::string &id) {
        const auto found = _native.find(id);
        return found == _native.end() ? -1 : found->second;
    };
    std::vector<std::string> send;
    bool launcherKey = false;
    for (const auto &[id, tokens] : _overrides)
        if (input::reservesNativeKey(tokens, key)) {
            launcherKey = true;
            const int scan = nativeOf(id);
            if (scan >= 0 && std::find(send.begin(), send.end(), scanKeyName(uint8_t(scan))) == send.end())
                send.push_back(scanKeyName(uint8_t(scan)));
        }
    // The key's own meaning goes on where it's none of the game's 13: menus
    // still get their arrows and Enter.
    bool gameKey = false;
    for (const auto &control : keyControls())
        gameKey |= info && nativeOf(control.id) == info->scan;
    if (!launcherKey && !gameKey)
        return std::nullopt;
    if (!gameKey && info)
        send.push_back(info->host);
    if (!launcherKey) {
        // The game's key of an action the launcher moved does nothing.
        bool moved = false;
        for (const auto &[id, tokens] : _overrides)
            moved |= nativeOf(id) == info->scan;
        if (!moved)
            return std::nullopt;
    }
    _held[key] = send;
    return send;
}

std::optional<std::vector<std::string>> KeyTranslation::release(uint32_t key) {
    const auto found = _held.find(key);
    if (found == _held.end())
        return std::nullopt;
    auto send = std::move(found->second);
    _held.erase(found);
    return send;
}

} // namespace reluva::nfs::nfs3
