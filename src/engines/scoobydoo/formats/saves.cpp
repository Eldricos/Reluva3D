// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/scoobydoo/formats/saves.h"

#include <array>
#include <cstddef>
#include <string>
#include <utility>

namespace reluva::scoobydoo {

namespace {

// What the program writes first (0x477d74) and last (0x477d78).
constexpr uint32_t kVersion = 6;
constexpr uint32_t kEnd = 0xdeaddead;

// The most of each list the program keeps when it reads one (0x430f60,
// 0x401300); a longer one it would read wrong.
constexpr uint32_t kMaxName = 10;
constexpr uint32_t kMaxFlags = 91;
constexpr uint32_t kMaxVariables = 26;
constexpr uint32_t kMaxItems = 4;
constexpr uint32_t kMaxScenes = 52;
constexpr uint32_t kMaxOthers = 5;
constexpr uint32_t kMaxHieroglyphs = 5;

// The names the program matches Scooby.ini's values with, by number
// (0x4a23f0, 0x4a2128, 0x4a2590). 30 has none.
constexpr std::array<const char *, 52> kScenes = {
    "SCENE_STARTUP",
    "SCENE_SPLASH_SCREENS",
    "SCENE_TITLE_SCREEN",
    "SCENE_LEVEL",
    "SCENE_QUIT",
    "SCENE_SIGN_IN",
    "SCENE_FINALE",
    "SCENE_CREDITS",
    "SCENE_MAIN_MENU",
    "SCENE_SOUND_OPTIONS",
    "SCENE_SUSPECT_AND_CLUES",
    "SCENE_DIARY",
    "SCENE_GAME_CENTER",
    "SCENE_SOUVENIR_SHOP",
    "SCENE_PYRAMID_CENTER",
    "SCENE_PYRAMID_ENTRANCE",
    "SCENE_PYRAMID_INTERIOR",
    "SCENE_PYRAMID_CHASE",
    "SCENE_SERVANTS_CHAMBER",
    "SCENE_FOOD_FIGHT",
    "SCENE_KINGS_CHAMBER",
    "SCENE_TOWN",
    "SCENE_RUG_BOOTH",
    "SCENE_RUG_BOOTH_GAME",
    "SCENE_PIZZERIA",
    "SCENE_PIZZERIA_FOUNTAIN",
    "SCENE_REDEMPTION_GAME",
    "SCENE_BOAT_TRIP",
    "SCENE_BOAT_DOCK",
    "SCENE_BOAT_PUZZLE",
    "",
    "SCENE_DIG_SITE",
    "SCENE_SPHINX_DOOR_PUZZLE",
    "SCENE_SPHINX_REAR",
    "SCENE_SPHINX_FRONT",
    "SCENE_SPHINX_INTERIOR",
    "SCENE_SPHINX_HIDDEN_CHAMBER",
    "SCENE_MINI_COMPUTER_GAME",
    "SCENE_MAP",
    "SCENE_DEMO_INTRO",
    "SCENE_DEMO_EXIT_SPLASH_1",
    "SCENE_DEMO_EXIT_SPLASH_2",
    "SCENE_DEMO_GAME_CENTER",
    "SCENE_DEMO_SOUVENIR_SHOP",
    "SCENE_DEMO_PYRAMID_CENTER",
    "SCENE_DEMO_TOWN",
    "SCENE_DEMO_PYRAMID_ENTRANCE",
    "SCENE_DEMO_SPHINX_INTERIOR",
    "SCENE_DEMO_PRODUCT_SELL",
    "SCENE_DEMO_PRODUCT_LINE",
    "SCENE_EXIT_GAME",
    "SCENE_BRAND",
};
constexpr std::array<const char *, 5> kSuspects = {"SUSPECT_HELMUT", "SUSPECT_STARRY", "SUSPECT_ISHMAEL",
                                                   "SUSPECT_JOSEPH", "SUSPECT_TURNBUCKLES"};
constexpr std::array<const char *, 3> kLevels = {"LEVEL_SPOOKY", "LEVEL_SPOOKIER", "LEVEL_SPOOKTACULAR"};

// A new game's place, the camp (0x4011a0), and its volumes (0x430d85 to 0x430d95).
constexpr int32_t kNewPlace = 12;
constexpr int32_t kNewMusicVolume = 921;
constexpr int32_t kNewVolume = 1024;

// The letters' numbers in a save, as the script's theLetterMap gives them, or 0 for none.
unsigned letterCode(char c) {
    if (c >= 'a' && c <= 'z')
        return 6 + unsigned(c - 'a');
    if (c >= '0' && c <= '9')
        return 32 + unsigned(c - '0');
    return c == ' ' ? 42 : 0;
}

class Writer {
public:
    explicit Writer(std::vector<uint8_t> &out) : _out(out) {}

    void u32(uint32_t v) {
        for (int i = 0; i < 4; ++i)
            _out.push_back(uint8_t(v >> (8 * i)));
    }

    void bytes(const std::vector<uint8_t> &v) {
        u32(uint32_t(v.size()));
        _out.insert(_out.end(), v.begin(), v.end());
    }

    template<typename T>
    void words(const std::vector<T> &v) {
        u32(uint32_t(v.size()));
        for (T w : v)
            u32(uint32_t(w));
    }

private:
    std::vector<uint8_t> &_out;
};

class Reader {
public:
    explicit Reader(const std::vector<uint8_t> &file) : _file(file) {}

    bool u32(uint32_t &v) {
        if (_file.size() - _at < 4)
            return false;
        v = uint32_t(_file[_at]) | uint32_t(_file[_at + 1]) << 8 | uint32_t(_file[_at + 2]) << 16 |
            uint32_t(_file[_at + 3]) << 24;
        _at += 4;
        return true;
    }

    bool count(uint32_t most, uint32_t &n) { return u32(n) && n <= most; }

    bool bytes(uint32_t most, std::vector<uint8_t> &out) {
        uint32_t n = 0;
        if (!count(most, n) || _file.size() - _at < n)
            return false;
        out.assign(_file.begin() + std::ptrdiff_t(_at), _file.begin() + std::ptrdiff_t(_at + n));
        _at += n;
        return true;
    }

    template<typename T>
    bool words(uint32_t most, std::vector<T> &out) {
        uint32_t n = 0;
        if (!count(most, n))
            return false;
        out.resize(n);
        for (T &v : out) {
            uint32_t w = 0;
            if (!u32(w))
                return false;
            v = T(w);
        }
        return true;
    }

    bool name(std::string &out) {
        uint32_t n = 0;
        if (!count(kMaxName, n) || _file.size() - _at < size_t(n) * 2)
            return false;
        out.clear();
        for (uint32_t i = 0; i < n; ++i, _at += 2) {
            // The letters' numbers, as the script's theLetterMap gives them.
            const unsigned code = unsigned(_file[_at]) | unsigned(_file[_at + 1]) << 8;
            if (code >= 6 && code <= 31)
                out += char('a' + (code - 6));
            else if (code >= 32 && code <= 41)
                out += char('0' + (code - 32));
            else if (code == 42)
                out += ' ';
            else
                return false;
        }
        return true;
    }

    bool atEnd() const { return _at == _file.size(); }

private:
    const std::vector<uint8_t> &_file;
    size_t _at = 0;
};

} // namespace

Error readSavedGame(const std::vector<uint8_t> &file, SavedGame &out) {
    out = {};
    Reader r(file);
    uint32_t version = 0;
    if (!r.u32(version) || version != kVersion)
        return Error::fail("not a saved game of this version");
    if (!r.name(out.name))
        return Error::fail("its name doesn't read");
    if (!r.bytes(kMaxFlags, out.flags) || !r.words(kMaxVariables, out.variables) || !r.words(kMaxItems, out.items) ||
        !r.bytes(kMaxScenes, out.scenesSeen) || !r.words(kMaxOthers, out.others))
        return Error::fail("a list is cut short or too long");
    uint32_t end = 0;
    if (!r.u32(end) || end != kEnd)
        return Error::fail("its end mark isn't there");
    if (!r.words(kMaxHieroglyphs, out.hieroglyphs) || !r.atEnd())
        return Error::fail("its hieroglyphs don't read");
    return Error::success();
}

Error writeSavedGame(const SavedGame &game, std::vector<uint8_t> &out) {
    out.clear();
    if (game.name.size() > kMaxName)
        return Error::fail("its name is longer than " + std::to_string(kMaxName) + " letters");
    for (char c : game.name)
        if (letterCode(c) == 0)
            return Error::fail("its name has a letter the game has none for");
    if (game.flags.size() > kMaxFlags || game.variables.size() > kMaxVariables || game.items.size() > kMaxItems ||
        game.scenesSeen.size() > kMaxScenes || game.others.size() > kMaxOthers ||
        game.hieroglyphs.size() > kMaxHieroglyphs)
        return Error::fail("a list is longer than the game keeps");
    Writer w(out);
    w.u32(kVersion);
    w.u32(uint32_t(game.name.size()));
    for (char c : game.name) {
        out.push_back(uint8_t(letterCode(c)));
        out.push_back(0);
    }
    w.bytes(game.flags);
    w.words(game.variables);
    w.words(game.items);
    w.bytes(game.scenesSeen);
    w.words(game.others);
    w.u32(kEnd);
    w.words(game.hieroglyphs);
    return Error::success();
}

SavedGame newSavedGame(std::string name) {
    SavedGame game;
    game.name = std::move(name);
    game.flags.assign(kMaxFlags, 0);
    game.variables.assign(kMaxVariables, 0);
    game.variables[kSnacks] = 1;
    game.variables[kScene] = kNewPlace;
    game.variables[kMusicVolume] = kNewMusicVolume;
    game.variables[kDialogVolume] = kNewVolume;
    game.variables[kEffectsVolume] = kNewVolume;
    game.scenesSeen.assign(kMaxScenes, 0);
    game.hieroglyphs.assign(kMaxHieroglyphs, -1);
    return game;
}

const char *sceneName(int scene) {
    return scene >= 0 && size_t(scene) < kScenes.size() ? kScenes[size_t(scene)] : "";
}

const char *suspectName(int suspect) {
    return suspect >= 0 && size_t(suspect) < kSuspects.size() ? kSuspects[size_t(suspect)] : "";
}

const char *levelName(int level) {
    return level >= 0 && size_t(level) < kLevels.size() ? kLevels[size_t(level)] : "";
}

} // namespace reluva::scoobydoo
