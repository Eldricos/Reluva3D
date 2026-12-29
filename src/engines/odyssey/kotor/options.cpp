// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/kotor/options.h"

#include "engines/odyssey/kotor/controls.h"
#include "engines/odyssey/kotor/game_ini.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <optional>

namespace reluva::odyssey::kotor {

namespace {

constexpr std::string_view kGame = "Game Options";
constexpr std::string_view kPause = "Autopause Options";
constexpr std::string_view kGraphics = "Graphics Options";
constexpr std::string_view kSound = "Sound Options";

using enum OptionStore;

// As the writer goes (0x671a00 to 0x6733ab); the defaults from 0x673c20,
// Mouse Teleporting's from 0x673d1c. 0x673c20 leaves Enable Tooltips'
// bit as it was, so it's taken as 1, as the shipped file has it
// (guessed). A slider's 100 is its MAXVALUE in
// the menu's layout. Anti Aliasing's and Anisotropy's largest aren't
// traced, so they're the program's byte or number.
constexpr std::array<OptionKey, 40> kKeys = {{
    {"combat_movement", kGame, "Combat Movement", kBit, 1, 1},
    {"reverse_minigame_y", kGame, "Reverse Minigame YAxis", kBit, 0, 1},
    {"reverse_mouse_buttons", kGame, "Reverse Mouse Buttons", kWhole, 0, 1},
    {"screenshots", kGame, "EnableScreenShot", kByte, 0, 1},
    {"autosave", kGame, "AutoSave", kBit, 1, 1},
    {"mouse_look", kGame, "Mouse Look", kBit, 0, 1},
    {"auto_level_up", kGame, "Auto Level Up NPCs", kBit, 0, 1},
    {"difficulty", kGame, "Difficulty Level", kByte, 1, 2},
    {"mouse_sensitivity", kGame, "Mouse Sensitivity", kByte, 44, 100},
    {"mouse_teleporting", kGame, "Enable Mouse Teleporting To Buttons", kWhole, 1, 1},
    {"status_summary", kGame, "Status Summary", kBit, 1, 1},
    {"floating_numbers", kGame, "Floating Numbers", kBit, 1, 1},
    {"mini_map", kGame, "Mini Map", kBit, 1, 1},
    {"subtitles", kGame, "Subtitles", kBit, 1, 1},
    {"tutorial_popups", kGame, "Tutorial Popups", kBit, 1, 1},
    {"hide_unequippable", kGame, "Hide Unequippable", kBit, 0, 1},
    {"small_fonts", kGame, "Use Small Fonts", kBit, 0, 1},
    {"hide_gui", kGame, "Hide InGame GUI", kBit, 0, 1},
    {"pause_new_target", kPause, "New Target Selected", kBit, 1, 1},
    {"pause_action_menu", kPause, "Action Menu", kBit, 0, 1},
    {"pause_party_killed", kPause, "Party Killed", kBit, 1, 1},
    {"pause_enemy_sighted", kPause, "Enemy Sighted", kBit, 1, 1},
    {"pause_mine_sighted", kPause, "Mine Sighted", kBit, 1, 1},
    {"pause_end_of_round", kPause, "End Of Combat Round", kBit, 0, 1},
    {"brightness", kGraphics, "Brightness", kByte, 57, 100},
    {"shadows", kGraphics, "Shadows", kWhole, 1, 1},
    {"soft_shadows", kGraphics, "Soft Shadows", kWhole, 1, 1},
    {"grass", kGraphics, "Grass", kWhole, 1, 1},
    {"texture_quality", kGraphics, "Texture Quality", kByte, 0, 2},
    {"anti_aliasing", kGraphics, "Anti Aliasing", kByte, 0, 255},
    {"frame_buffer", kGraphics, "Frame Buffer", kWhole, 1, 1},
    {"anisotropy", kGraphics, "Anisotropy", kWhole, 1, 255},
    {"vsync", kGraphics, "V-Sync", kWhole, 0, 1},
    {"movie_volume", kSound, "Movie Volume", kByte, 100, 100},
    {"effects_volume", kSound, "Sound Effects Volume", kByte, 85, 100},
    {"voice_volume", kSound, "Voiceover Volume", kByte, 85, 100},
    {"music_volume", kSound, "Music Volume", kByte, 85, 100},
    {"tooltips", kGame, "Enable Tooltips", kBit, 1, 1},
    // Not the writer's: the Advanced Sound screen writes them (0x6db8f0) and
    // the sound reads them at 0x5ee741 on, from 3 and 0 (0x5ee617, 0x5ee5eb).
    {"eax", kSound, "EAX", kWhole, 3, 3},
    {"force_software", kSound, "Force Software", kWhole, 0, 1},
}};

int stored(const OptionKey &k, int value) {
    switch (k.store) {
    case kBit:
        return value & 1;
    case kByte:
        return value & 0xff;
    case kWhole:
        break;
    }
    return value;
}

size_t indexOf(std::string_view id) {
    for (size_t i = 0; i < kKeys.size(); ++i)
        if (kKeys[i].id == id)
            return i;
    return kKeys.size();
}

} // namespace

std::span<const OptionKey> optionKeys() {
    return kKeys;
}

const OptionKey *optionKey(std::string_view id) {
    const size_t i = indexOf(id);
    return i < kKeys.size() ? &kKeys[i] : nullptr;
}

GameOptions::GameOptions() {
    for (const OptionKey &k : kKeys)
        _values.push_back(k.defaultValue);
}

GameOptions::GameOptions(const GameIni &ini) : GameOptions() {
    for (size_t i = 0; i < kKeys.size(); ++i)
        if (const std::optional<std::string> v = ini.value(kKeys[i].section, kKeys[i].key))
            _values[i] = stored(kKeys[i], std::atoi(v->c_str()));
}

int GameOptions::get(std::string_view id) const {
    const size_t i = indexOf(id);
    return i < kKeys.size() ? _values[i] : 0;
}

void GameOptions::set(std::string_view id, int value) {
    const size_t i = indexOf(id);
    if (i < kKeys.size())
        _values[i] = std::clamp(value, 0, kKeys[i].maxValue);
}

std::string GameOptions::writeTo(std::string_view text) const {
    std::string out(text);
    for (size_t i = 0; i < kKeys.size(); ++i) {
        const GameIni ini(out);
        const std::optional<std::string> v = ini.value(kKeys[i].section, kKeys[i].key);
        if (!v || stored(kKeys[i], std::atoi(v->c_str())) != _values[i])
            out = withIniValue(out, kKeys[i].section, kKeys[i].key, std::to_string(_values[i]));
    }
    return out;
}

} // namespace reluva::odyssey::kotor
