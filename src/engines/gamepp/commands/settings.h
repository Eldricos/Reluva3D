// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/formats/text.h"
#include "engines/gamepp/script/machine.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace reluva::gamepp {

class GameFiles;

/**
 * A file scripts keep values in, one after another as they ask: the
 * options, or a player (docs/engines/gamepp/formats/sfe.md).
 */
class SavedValues {
public:
    /** Reads a file; what isn't in it reads as 0 and empty. */
    void open(const std::filesystem::path &file);
    /** Starts a new one, headed by a name; close() writes it. */
    void create(const std::filesystem::path &file, const std::string &name);
    Error close();

    bool readBool();
    uint32_t readNumber();
    std::string readString();
    void writeBool(bool value);
    void writeNumber(uint32_t value);
    void writeString(const std::string &value);

private:
    std::filesystem::path _to; // empty while reading
    std::vector<uint8_t> _data;
    size_t _at = 0;
};

/**
 * What the scripts' commands that show and sound nothing do: the game's
 * texts, the options, the players and the program's settings.
 */
class SettingsCommands {
public:
    /**
     * Gives them to the machine, which this has to outlast; so do `files`.
     * @param saveFolder Where the options and the players are kept.
     */
    SettingsCommands(ScriptMachine &machine, const GameFiles &files, std::filesystem::path saveFolder);

    /** The cursor a script asked for; -1 for none. */
    int32_t cursor() const { return _cursor; }
    /** A setting by its number; 0 for one that hasn't been set. */
    float setting(uint32_t number) const;

private:
    void addText();
    void addSaved(uint32_t library, SavedValues &values);
    void addPlayers();
    void addSystem();
    const GameText *text(uint32_t resource);
    void findPlayers();

    ScriptMachine &_machine;
    const GameFiles &_files;
    std::filesystem::path _saveFolder;
    std::map<uint32_t, GameText> _texts; // by resource
    SavedValues _options;
    SavedValues _player;
    struct Player {
        std::string name;
        std::filesystem::path file;
    };
    std::vector<Player> _players;
    std::map<uint32_t, uint32_t> _settings; // by number, as bits
    std::map<uint32_t, float> _volumes;     // by what of
    float _frameMultiplier = 1;
    float _mouseSpeed = 0.5f;
    float _keySpeed = 0.5f;
    int32_t _cursor = -1;
};

} // namespace reluva::gamepp
