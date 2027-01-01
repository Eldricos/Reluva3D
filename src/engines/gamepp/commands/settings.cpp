// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/commands/settings.h"

#include "engines/gamepp/formats/keyboard.h"
#include "engines/gamepp/formats/script_libraries.h"
#include "engines/gamepp/game_files.h"

#include "common/bytes.h"
#include "common/log.h"
#include "common/maths.h"
#include "common/stream.h"
#include "common/text.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cctype>
#include <utility>

namespace reluva::gamepp {

namespace {

// The libraries, and their commands by group and number.
constexpr uint32_t kText = 0x300;
constexpr uint32_t kSmush = 0x335;
constexpr uint32_t kSaveGame = 0x382;
constexpr uint32_t kPlayer = 0x383;
constexpr uint32_t kKeyboard = 0x398;
constexpr uint32_t kMouse = 0x39d;
constexpr uint32_t kOptions = 0x3a9;
constexpr uint32_t kFocomSystem = 0x3c8;

// The settings by their numbers (0x4027a0, 0x402d10), and what each is
// until the player changes it.
enum : uint32_t {
    kSoftwareCursor = 10,
    kMipmaps = 20,
    kDetail = 200,
    kFog = 210,
};

constexpr size_t kPart = 3; // the words of one
constexpr const char *kPlayerExtension = ".sfe";
constexpr int kMostPlayers = 1000; // by the three digits of their files' names

} // namespace

void SavedValues::open(const std::filesystem::path &file) {
    _to.clear();
    _data.clear();
    _at = 0;
    if (std::filesystem::exists(file) && !readFile(file, _data))
        log::warning("%s can't be read", file.string().c_str());
    readString();
}

void SavedValues::create(const std::filesystem::path &file, const std::string &name) {
    _to = file;
    _data.clear();
    writeString(name);
}

Error SavedValues::close() {
    const std::filesystem::path to = std::exchange(_to, {});
    if (to.empty())
        return Error::success();
    std::error_code made;
    std::filesystem::create_directories(to.parent_path(), made);
    return writeFile(to, _data) ? Error::success() : Error::fail(to.string() + " can't be written");
}

bool SavedValues::readBool() {
    return _at < _data.size() && _data[_at++];
}

uint32_t SavedValues::readNumber() {
    if (_data.size() - _at < 4) {
        _at = _data.size();
        return 0;
    }
    _at += 4;
    return readLE32(&_data[_at - 4]);
}

std::string SavedValues::readString() {
    const uint32_t given = readNumber();
    const size_t length = std::min<size_t>(given, _data.size() - _at);
    const auto from = _data.begin() + ptrdiff_t(_at);
    _at += length;
    return {from, from + ptrdiff_t(length)};
}

void SavedValues::writeBool(bool value) {
    _data.push_back(value);
}

void SavedValues::writeNumber(uint32_t value) {
    for (int i = 0; i < 4; ++i)
        _data.push_back(uint8_t(value >> (i * 8)));
}

void SavedValues::writeString(const std::string &value) {
    writeNumber(uint32_t(value.size()));
    _data.insert(_data.end(), value.begin(), value.end());
}

SettingsCommands::SettingsCommands(ScriptMachine &machine, const GameFiles &files, std::filesystem::path saveFolder)
    : _machine(machine), _files(files), _saveFolder(std::move(saveFolder)),
      _settings({{kSoftwareCursor, 1},
                 {kMipmaps, 1},
                 {kDetail, std::bit_cast<uint32_t>(50.0f)},
                 {kFog, std::bit_cast<uint32_t>(50.0f)}}),
      _keyboard(files.keyboard()) {
    addText();
    addSaved(kOptions, _options);
    addSaved(kPlayer, _player);
    addPlayers();
    addSystem();
}

void SettingsCommands::takeChoices(const SettingsCommands &other) {
    _players = other._players;
    _settings = other._settings;
    _keyboard = other._keyboard;
    _volumes = other._volumes;
    _frameMultiplier = other._frameMultiplier;
    _mouseSpeed = other._mouseSpeed;
    _keySpeed = other._keySpeed;
    _cursor = other._cursor;
    _mouseIsOn = other._mouseIsOn;
    _keyboardIsOn = other._keyboardIsOn;
    _optionsAreRead = other._optionsAreRead;
}

float SettingsCommands::setting(uint32_t number) const {
    const auto it = _settings.find(number);
    return it != _settings.end() ? std::bit_cast<float>(it->second) : 0;
}

const GameText *SettingsCommands::text(uint32_t resource) {
    const auto [it, added] = _texts.try_emplace(resource);
    const ScriptResource *r = _machine.templates().resource(resource);
    if (!r)
        return nullptr;
    if (added) {
        std::vector<uint8_t> data;
        const std::string name = r->path();
        Error err = _files.main().read(name, data);
        if (!err)
            err = readText(data, it->second);
        if (err)
            log::warning("%s: %s", name.c_str(), err.message.c_str());
    }
    return &it->second;
}

void SettingsCommands::addText() {
    // An entry's text copied to a string: by the entry's place in the file,
    // that of a variable's, or its id.
    const auto copy = [this](ScriptCall &c, size_t to, auto is) {
        std::string out;
        if (const GameText *t = text(c.bits(0)))
            for (size_t i = 0; i < t->entries.size(); ++i)
                if (is(t->entries[i], i)) {
                    out = t->entries[i].text;
                    break;
                }
        c.machine.setString(c.at(to), std::move(out));
    };
    _machine.setCommand(kText, 0x5, [copy](ScriptCall &c) {
        const uint32_t which = c.words.size() > kPart ? c.words[kPart] : 0;
        copy(c, kPart + 1, [&](const GameText::Entry &e, size_t) { return e.id == which; });
    });
    _machine.setCommand(kText, 0xa, [copy](ScriptCall &c) {
        const uint32_t which = c.bits(kPart);
        copy(c, 2 * kPart, [&](const GameText::Entry &, size_t i) { return i == which; });
    });
    _machine.setCommand(kText, 0x14, [copy](ScriptCall &c) {
        const uint32_t which = c.bits(kPart);
        copy(c, 2 * kPart, [&](const GameText::Entry &e, size_t) { return e.id == which; });
    });
}

void SettingsCommands::addSaved(uint32_t library, SavedValues &values) {
    SavedValues *v = &values;
    const auto number = [v](ScriptCall &c) { *c.at(0) = v->readNumber(); };
    const auto writeNumber = [v](ScriptCall &c) { v->writeNumber(c.bits(0)); };
    _machine.setCommand(library, 0x50007, [v](ScriptCall &c) { *c.at(0) = v->readBool(); });
    _machine.setCommand(library, 0x5000a, number);
    _machine.setCommand(library, 0x5000f, number);
    _machine.setCommand(library, 0x50014, [v](ScriptCall &c) { c.machine.setString(c.at(0), v->readString()); });
    _machine.setCommand(library, 0xa0007, [v](ScriptCall &c) { v->writeBool(c.bits(0)); });
    _machine.setCommand(library, 0xa000a, writeNumber);
    _machine.setCommand(library, 0xa000f, writeNumber);
    _machine.setCommand(library, 0xa0014, [v](ScriptCall &c) { v->writeString(c.string(0)); });
    const auto end = [this, v](ScriptCall &) {
        _optionsAreRead = _optionsAreRead || v == &_options;
        if (const Error err = v->close())
            log::warning("%s", err.message.c_str());
    };
    _machine.setCommand(library, 0x50005, end);
    _machine.setCommand(library, 0xa0005, end);
}

void SettingsCommands::findPlayers() {
    _players.clear();
    std::error_code none;
    for (const auto &e : std::filesystem::directory_iterator(_saveFolder / "Players", none)) {
        if (reluva::text::toLower(e.path().extension().string()) != kPlayerExtension)
            continue;
        std::vector<uint8_t> data;
        if (!readFile(e.path(), data) || data.size() < 4)
            continue;
        const size_t length = std::min<size_t>(readLE32(data.data()), data.size() - 4);
        _players.push_back({{data.begin() + 4, data.begin() + 4 + ptrdiff_t(length)}, e.path()});
    }
    std::stable_sort(_players.begin(), _players.end(),
                     [](const Player &a, const Player &b) { return a.file.filename() < b.file.filename(); });
}

void SettingsCommands::addPlayers() {
    findPlayers();
    const std::filesystem::path options = _saveFolder / "Options" / "FoCom.opt";
    _machine.setCommand(kOptions, 0x50000, [this, options](ScriptCall &) { _options.open(options); });
    _machine.setCommand(kOptions, 0xa0000, [this, options](ScriptCall &) { _options.create(options, "FoCom.opt"); });
    _machine.setCommand(kPlayer, 0x5, [this](ScriptCall &c) { *c.at(0) = uint32_t(_players.size()); });
    _machine.setCommand(kPlayer, 0xa, [this](ScriptCall &c) {
        const uint32_t which = c.bits(kPart);
        c.machine.setString(c.at(0), which < _players.size() ? _players[which].name : std::string());
    });
    _machine.setCommand(kPlayer, 0xf, [this](ScriptCall &c) {
        const std::string name = c.string(kPart);
        const auto it = std::find_if(_players.begin(), _players.end(), [&](const Player &p) { return p.name == name; });
        *c.at(0) = it != _players.end() ? uint32_t(it - _players.begin()) : UINT32_MAX;
    });
    _machine.setCommand(kPlayer, 0x14, [this](ScriptCall &c) {
        const uint32_t which = c.bits(0);
        if (which >= _players.size())
            return;
        std::error_code failed;
        std::filesystem::remove(_players[which].file, failed);
        findPlayers();
    });
    _machine.setCommand(kPlayer, 0x50000, [this](ScriptCall &c) {
        const uint32_t which = c.bits(0);
        _player.open(which < _players.size() ? _players[which].file : std::filesystem::path());
    });
    // Into the player's own file, or the first of the numbers that's free.
    _machine.setCommand(kPlayer, 0xa0000, [this](ScriptCall &c) {
        const std::string name = c.string(0);
        std::filesystem::path file;
        for (const Player &p : _players)
            if (p.name == name)
                file = p.file;
        for (int i = 0; file.empty() && i < kMostPlayers; ++i)
            if (const auto free = _saveFolder / "Players" / reluva::text::format("FoCom%03d%s", i, kPlayerExtension);
                !std::filesystem::exists(free))
                file = free;
        _player.create(file, name);
    });
    _machine.setCommand(kPlayer, 0xa0005, [this](ScriptCall &) {
        if (const Error err = _player.close())
            log::warning("%s", err.message.c_str());
        findPlayers();
    });
    // There are no saved games until there are missions.
    const auto nothing = [](ScriptCall &) {};
    _machine.setCommand(kSaveGame, 0xa, nothing);
    _machine.setCommand(kSaveGame, 0x14, [](ScriptCall &c) { *c.at(0) = 0; });
    _machine.setCommand(kSaveGame, 0x1e, [](ScriptCall &c) { c.machine.setString(c.at(0), ""); });
}
// Those that scripts call and the program does nothing for: their function
// is an empty one (0x58c5e0), or there's none.
void SettingsCommands::addEmpty() {
    constexpr uint32_t kModelFile = 0x30c;
    constexpr uint32_t kScreen = 0x384;
    constexpr uint32_t k3dRender = 0x389;
    constexpr uint32_t k2dRender = 0x38a;
    constexpr auto kEmpty = std::to_array<std::pair<uint32_t, uint32_t>>({{kModelFile, 0xc},
                                                                          {kScreen, 0x0},
                                                                          {kScreen, 0xa},
                                                                          {k3dRender, 0xb},
                                                                          {k3dRender, 0xa000b},
                                                                          {k3dRender, 0xf0000},
                                                                          {k3dRender, 0xf000a},
                                                                          {k3dRender, 0x14000b},
                                                                          {k2dRender, 0x0},
                                                                          {k2dRender, 0x1f}});
    for (const auto &[library, number] : kEmpty)
        _machine.setCommand(library, number, [](ScriptCall &) {});
}


void SettingsCommands::addSystem() {
    _machine.setCommand(kSystem, 0xf, [this](ScriptCall &c) { _cursor = c.words.empty() ? -1 : int32_t(c.words[0]); });
    _machine.setCommand(kKeyboard, 0x32, [this](ScriptCall &c) { _keyboardIsOn = c.bits(0) != 0; });
    _machine.setCommand(kMouse, 0xa, [this](ScriptCall &c) { _mouseIsOn = c.bits(0) != 0; });
    const auto kept = [this](uint32_t set, uint32_t get, float &value, float least, float most) {
        float *v = &value;
        _machine.setCommand(kSystem, set,
                            [v, least, most](ScriptCall &c) { *v = std::clamp(c.number(0), least, most); });
        _machine.setCommand(kSystem, get, [v](ScriptCall &c) { *c.at(0) = std::bit_cast<uint32_t>(*v); });
    };
    kept(0x1e, 0x23, _frameMultiplier, 0.1f, 16);
    kept(0x34, 0x36, _mouseSpeed, 0, 1);
    kept(0x38, 0x3a, _keySpeed, 0, 1);
    _machine.setCommand(kSystem, 0x28, [this](ScriptCall &c) {
        if (c.words[0] < _volumes.size())
            _volumes[c.words[0]] = std::clamp(c.number(1), 0.0f, 1.0f);
    });
    _machine.setCommand(kSystem, 0x2d, [this](ScriptCall &c) {
        if (c.words[0] < _volumes.size())
            *c.at(1) = std::bit_cast<uint32_t>(_volumes[c.words[0]]);
    });
    // By a property of the project's (0x531d70) that the US edition leaves
    // out: it then says no to each country its scripts ask about.
    _machine.setCommand(kSystem, 0x46, [](ScriptCall &c) { *c.at(1) = 0; });
    // The first action a key does, or -1 (0x6be420).
    _machine.setCommand(kKeyboard, 0xa, [this](ScriptCall &c) {
        const auto found = std::find(_keyboard.begin(), _keyboard.end(), c.integer(0));
        *c.at(kPart) = found != _keyboard.end() ? uint32_t(found - _keyboard.begin()) : uint32_t(kNoKey);
    });
    // An option the game was started with, by its name: the makers' own.
    _machine.setCommand(kNetwork, 0x5a0064, [](ScriptCall &c) { c.machine.setString(c.at(0), ""); });
    _machine.setCommand(kNetwork, 0x6e0028, [](ScriptCall &c) {
        *c.at(kPart) = std::bit_cast<uint32_t>(maths::asin(std::clamp(c.number(0), -1.0f, 1.0f)));
    });
    addEmpty();


    // Whether it's the game itself, not run from its makers' editor.
    _machine.setCommand(kFocomSystem, 0x50, [](ScriptCall &c) { *c.at(0) = 1; });
    // Which disc is in the drive, by its label (0x402440). The import holds
    // both, and the second is the one that's asked for.
    _machine.setCommand(kFocomSystem, 0x3c, [](ScriptCall &) {});
    _machine.setCommand(kFocomSystem, 0x46, [](ScriptCall &c) { *c.at(0) = 2; });
    for (const uint32_t get : {0x64u, 0x69u, 0x6eu})
        _machine.setCommand(kFocomSystem, get,
                            [this](ScriptCall &c) { *c.at(1) = _settings[c.words.empty() ? 0 : c.words[0]]; });
    for (const uint32_t set : {0x78u, 0x7du, 0x82u})
        _machine.setCommand(kFocomSystem, set,
                            [this](ScriptCall &c) { _settings[c.words.empty() ? 0 : c.words[0]] = c.bits(1); });

    const auto nothing = [](ScriptCall &) {};
    _machine.setCommand(kSmush, 0xa, nothing);
    _machine.setCommand(kSmush, 0x14, nothing);
    _machine.setCommand(kSmush, 0x1e, [](ScriptCall &c) { *c.at(0) = 0; });
    _machine.setCommand(kSmush, 0x28, nothing);
}

} // namespace reluva::gamepp
