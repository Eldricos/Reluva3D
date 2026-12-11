// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stgenerations/game/controls.h"

#include "common/save_replace.h"
#include "common/text.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <sstream>

namespace reluva::stgenerations {

namespace {

// As Generations::kSettingsFile and its saveSettings write it.
const char *const kSettingsFile = "settings.ini";
const char *const kSettingsHeader = "# Star Trek: Generations' own settings, as its menu sets them.\n";

const KeyMap &defaults(const std::string &context) {
    static const KeyMap kAway = KeyMap::awayDefaults();
    static const KeyMap kStarship = KeyMap::starshipDefaults();
    return context == "away" ? kAway : kStarship;
}

std::string bindingKey(const ControlAction &action) {
    return std::string("binding.") + action.context + "." + action.id;
}

// Each action's keys the launcher can name, in virtual-key order.
input::BindingSnapshot snapshot(const KeyMap &away, const KeyMap &starship) {
    input::BindingSnapshot result;
    for (const auto &action : controlTable()) {
        const KeyMap &map = std::string(action.context) == "away" ? away : starship;
        std::vector<std::string> tokens;
        for (int vk = 0; vk < KeyMap::kKeys; ++vk)
            if (map.get(vk) == action.code) {
                const auto names = virtualKeyTokens(vk);
                tokens.insert(tokens.end(), names.begin(), names.end());
            }
        result.emplace(bindingKey(action), std::move(tokens));
    }
    return result;
}

bool sameKeys(std::vector<std::string> a, std::vector<std::string> b) {
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    return a == b;
}

std::map<std::string, std::string> parseSettings(const std::string &bytes) {
    // As Generations::loadSettings reads them.
    std::map<std::string, std::string> settings;
    std::istringstream in(bytes);
    std::string line;
    while (std::getline(in, line)) {
        line = text::trim(line);
        const size_t eq = line.find('=');
        if (eq != std::string::npos && line[0] != '#')
            settings[text::trim(line.substr(0, eq))] = text::trim(line.substr(eq + 1));
    }
    return settings;
}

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

} // namespace

const std::vector<ControlAction> &controlTable() {
    static const std::vector<ControlAction> kTable = {
        {"away", "attack", "Attack", KeyMap::kAwayAttack},
        {"away", "forward", "Forward", KeyMap::kAwayForward},
        {"away", "turn_left", "Turn left", KeyMap::kAwayLeft},
        {"away", "turn_right", "Turn right", KeyMap::kAwayRight},
        {"away", "backward", "Backward", KeyMap::kAwayBackward},
        {"away", "slide_left", "Slide left", KeyMap::kAwaySlideLeft},
        {"away", "slide_right", "Slide right", KeyMap::kAwaySlideRight},
        {"away", "jump", "Jump", KeyMap::kAwayJump},
        {"away", "crouch", "Crouch", KeyMap::kAwayCrouch},
        {"away", "run", "Run", KeyMap::kAwayRun},
        {"away", "look_up", "Look up", KeyMap::kAwayLookUp},
        {"away", "look_down", "Look down", KeyMap::kAwayLookDown},
        {"away", "look_center", "Look center", KeyMap::kAwayLookCenter},
        {"away", "mouse_look", "Mouse look", KeyMap::kAwayMouseLook},
        {"starship", "phasers", "Fire phasers", KeyMap::kShipPhasers},
        {"starship", "photons", "Fire photons", KeyMap::kShipPhotons},
        {"starship", "faster", "Increase speed", KeyMap::kShipFaster},
        {"starship", "slower", "Decrease speed", KeyMap::kShipSlower},
        {"starship", "turn_left", "Turn left", KeyMap::kShipLeft},
        {"starship", "turn_right", "Turn right", KeyMap::kShipRight},
        {"starship", "roll_left", "Roll left", KeyMap::kShipRollLeft},
        {"starship", "roll_right", "Roll right", KeyMap::kShipRollRight},
        {"starship", "climb", "Climb", KeyMap::kShipClimb},
        {"starship", "dive", "Dive", KeyMap::kShipDive},
        {"starship", "helm_close", "Helm: close", KeyMap::kShipHelm + 0},
        {"starship", "helm_evade", "Helm: evade", KeyMap::kShipHelm + 1},
        {"starship", "helm_maintain_distance", "Helm: maintain distance", KeyMap::kShipHelm + 2},
        {"starship", "helm_full_stop", "Helm: full stop", KeyMap::kShipHelm + 3},
        {"starship", "helm_stand_by", "Helm: stand by", KeyMap::kShipHelm + 4},
        {"starship", "helm_warp_out", "Helm: warp out", KeyMap::kShipHelm + 5},
        {"starship", "helm_maintain_status", "Helm: maintain status", KeyMap::kShipHelm + 6},
    };
    return kTable;
}

std::vector<input::Action> controlActions() {
    const auto keys = snapshot(defaults("away"), defaults("starship"));
    std::vector<input::Action> actions;
    for (const auto &action : controlTable())
        actions.push_back({action.id, action.label, action.context, keys.at(bindingKey(action)), false});
    return actions;
}

std::vector<std::string> virtualKeyTokens(int vk) {
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9'))
        return {"key:" + std::string(1, char(vk))};
    if (vk >= 0x70 && vk < 0x70 + 12)
        return {"key:F" + std::to_string(vk - 0x70 + 1)};
    switch (vk) {
    case 0x01:
        return {"mouse:left"};
    case 0x02:
        return {"mouse:right"};
    case 0x04:
        return {"mouse:middle"};
    case 0x08:
        return {"key:Backspace"};
    case 0x09:
        return {"key:Tab"};
    case 0x0D:
        return {"key:Enter"};
    case 0x10:
        return {"key:LeftShift", "key:RightShift"};
    case 0x11:
        return {"key:LeftCtrl", "key:RightCtrl"};
    case 0x12:
        return {"key:LeftAlt", "key:RightAlt"};
    case 0x20:
        return {"key:Space"};
    case 0x21:
        return {"key:PageUp"};
    case 0x22:
        return {"key:PageDown"};
    case 0x23:
        return {"key:End"};
    case 0x24:
        return {"key:Home"};
    case 0x25:
        return {"key:LeftArrow"};
    case 0x26:
        return {"key:UpArrow"};
    case 0x27:
        return {"key:RightArrow"};
    case 0x28:
        return {"key:DownArrow"};
    case 0x2D:
        return {"key:Insert"};
    case 0x2E:
        return {"key:Delete"};
    case 0xBB:
        return {"key:Equal"};
    case 0xBC:
        return {"key:Comma"};
    case 0xBD:
        return {"key:Minus"};
    case 0xBE:
        return {"key:Period"};
    case 0xBF:
        return {"key:Slash"};
    case 0xDB:
        return {"key:LeftBracket"};
    case 0xDD:
        return {"key:RightBracket"};
    default:
        return {};
    }
}

int tokenVirtualKey(const std::string &token) {
    for (int vk = 0; vk < KeyMap::kKeys; ++vk) {
        const auto names = virtualKeyTokens(vk);
        if (std::find(names.begin(), names.end(), token) != names.end())
            return vk;
    }
    return -1;
}

KeyMap playKeyMap(const KeyMap &native, const std::string &context,
                  const std::map<std::string, std::string> &settings) {
    KeyMap map = native;
    std::vector<std::pair<uint8_t, std::vector<std::string>>> overrides;
    for (const auto &action : controlTable()) {
        const auto found = settings.find(bindingKey(action));
        if (action.context == context && found != settings.end())
            overrides.emplace_back(action.code, input::bindings(found->second));
    }
    // The action moves: its own keys first, keypad ones too, then the override's.
    for (const auto &[code, tokens] : overrides)
        for (int vk = 0; vk < KeyMap::kKeys; ++vk)
            if (map.get(vk) == code)
                map.set(vk, KeyMap::kNone);
    for (const auto &[code, tokens] : overrides)
        for (const auto &token : tokens)
            if (const int vk = tokenVirtualKey(token); vk >= 0)
                map.set(vk, code);
    return map;
}

KeyMapBindingAdapter::KeyMapBindingAdapter(const std::filesystem::path &folder)
    : _file(folder.empty() ? std::filesystem::path() : folder / kSettingsFile) {
    if (!_file.empty() && !readFile(_file, _exists, _bytes))
        _file.clear();
}

bool KeyMapBindingAdapter::read(std::map<std::string, std::string> &settings, Maps &maps) const {
    if (_file.empty() || !storageUnchanged())
        return false;
    settings = parseSettings(_bytes);
    // Missing maps are the defaults, as the game starts them; an unreadable
    // one would be replaced by them, so it isn't synchronized.
    maps.away = KeyMap::awayDefaults();
    maps.starship = KeyMap::starshipDefaults();
    if (const auto away = settings.find("away_keys"); away != settings.end() && !maps.away.fromString(away->second))
        return false;
    if (const auto ship = settings.find("starship_keys");
        ship != settings.end() && !maps.starship.fromString(ship->second))
        return false;
    return true;
}

input::BindingSnapshot KeyMapBindingAdapter::readBindings() const {
    std::map<std::string, std::string> settings;
    Maps maps;
    if (!read(settings, maps))
        return {};
    auto result = snapshot(maps.away, maps.starship);
    for (auto &[key, tokens] : result)
        if (const auto preferred = _order.find(key); preferred != _order.end() && sameKeys(preferred->second, tokens))
            tokens = preferred->second;
    return result;
}

bool KeyMapBindingAdapter::storageUnchanged() const {
    bool exists = false;
    std::string bytes;
    return !_file.empty() && readFile(_file, exists, bytes) && exists == _exists && bytes == _bytes;
}

bool KeyMapBindingAdapter::prepare(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes,
                                   std::map<std::string, std::string> &settings) const {
    Maps maps;
    if (!read(settings, maps) || readBindings() != expected)
        return false;
    auto mapOf = [&](const ControlAction &action) -> KeyMap & {
        return std::string(action.context) == "away" ? maps.away : maps.starship;
    };
    std::map<std::string, const ControlAction *> byKey;
    for (const auto &action : controlTable())
        byKey.emplace(bindingKey(action), &action);
    // Each changed action gives up its keys first, so they can move between actions.
    for (const auto &[key, tokens] : changes) {
        const auto found = byKey.find(key);
        if (found == byKey.end() || !expected.count(key) || !input::validBindingList(tokens))
            return false;
        KeyMap &map = mapOf(*found->second);
        for (int vk = 0; vk < KeyMap::kKeys; ++vk)
            if (map.get(vk) == found->second->code && !virtualKeyTokens(vk).empty())
                map.set(vk, KeyMap::kNone);
    }
    for (const auto &[key, tokens] : changes) {
        const ControlAction &action = *byKey.at(key);
        KeyMap &map = mapOf(action);
        for (const auto &token : tokens) {
            const int vk = tokenVirtualKey(token);
            if (vk < 0)
                return false;
            // The Controls screen gives Mouse Look only the left or right button.
            if (action.code == KeyMap::kAwayMouseLook && vk != 0x01 && vk != 0x02)
                return false;
            // Left and right come together, as the game's one key.
            for (const auto &other : virtualKeyTokens(vk))
                if (std::find(tokens.begin(), tokens.end(), other) == tokens.end())
                    return false;
            if (map.get(vk) == action.code)
                continue;
            if (map.get(vk) != KeyMap::kNone)
                return false;
            map.set(vk, action.code);
        }
    }
    const auto readback = snapshot(maps.away, maps.starship);
    for (const auto &[key, tokens] : expected) {
        const auto changed = changes.find(key);
        if (!sameKeys(readback.at(key), changed != changes.end() ? changed->second : tokens))
            return false;
    }
    settings["away_keys"] = maps.away.toString();
    settings["starship_keys"] = maps.starship.toString();
    return true;
}

bool KeyMapBindingAdapter::canApplyBindings(const input::BindingSnapshot &expected,
                                            const input::BindingSnapshot &changes) const {
    std::map<std::string, std::string> settings;
    return prepare(expected, changes, settings);
}

bool KeyMapBindingAdapter::applyBindings(const input::BindingSnapshot &expected,
                                         const input::BindingSnapshot &changes) {
    std::map<std::string, std::string> settings;
    if (!prepare(expected, changes, settings))
        return false;
    std::string out = kSettingsHeader;
    for (const auto &[key, value] : settings)
        out += key + "=" + value + "\n";
    const std::vector<uint8_t> bytes(out.begin(), out.end());
    if (!replaceSaveFile(_file, bytes))
        return false;
    _exists = true;
    _bytes = out;
    return true;
}

} // namespace reluva::stgenerations
