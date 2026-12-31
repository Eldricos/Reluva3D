// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/gamepp/formats/script_listing.h"
#include "emulation/x86/cpu.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace reluva::gamepp {

class GameProcess;

/**
 * The script language as the hosted program registers it: its libraries'
 * commands and operators, with the names the engine's editor shows, and
 * each call of one.
 */
class ScriptCommands {
public:
    using Library = ScriptLibrary;
    /** A function about to run, and whose script calls it. */
    struct Call {
        bool isOperator = false;
        uint32_t library = 0;
        uint32_t number = 0;    // a command's group in its high half
        std::string object;     // the name of the template the script's object is made from
        std::string section;    // the message, thread or other part of the script
        uint32_t line = 0;      // of the section, from 0
        uint32_t arguments = 0; // where they are
        uint32_t words = 0;     // their size, in 4-byte words
    };

    /** @param game Outlives this. */
    explicit ScriptCommands(GameProcess &game) : _game(game) {}

    /**
     * Has the program tell of them: between GameProcess's load() and run().
     * @return An error if the program isn't the version this knows.
     */
    Error attach();

    /** By their ids. Not to be read while the program runs, but from onCall. */
    const std::map<uint32_t, Library> &libraries() const { return _libraries; }

    /** A call's name as "library: command", with numbers for what has no name. */
    std::string name(const Call &call) const;

    /** Told of each call before it runs, on the program's thread. */
    std::function<void(x86::Cpu &cpu, const Call &call)> onCall;

private:
    // A function wrapped as the program registered it. A command's list is
    // given to its library only later.
    struct Wrapped {
        bool isOperator = false;
        uint32_t owner = 0; // an operator's library, or a command's list
        uint32_t number = 0;
    };

    /** Has calls of the function in this argument of the running native told. */
    void wrap(const Wrapped &function, x86::Cpu &cpu, int argument);
    /** The library a list was given to, or what's kept for the list till then. */
    Library &ofList(uint32_t list);
    void giveList(uint32_t list, uint32_t library);
    /** Has `native` run before the function in this entry of a class's table. */
    void before(uint32_t entry, const char *name, x86::Cpu::Native native);
    uint32_t code(uint32_t size);

    GameProcess &_game;
    std::map<uint32_t, Library> _libraries;
    // Commands by list, until the list is given to a library: names may be
    // added before or after.
    std::map<uint32_t, Library> _lists;
    std::map<uint32_t, uint32_t> _libraryOf; // by list
    std::vector<Wrapped> _wrapped;
    uint32_t _called = 0;
    uint32_t _code = 0;
    uint32_t _codeEnd = 0;
};

/**
 * The libraries of the script language with their names, taken from the
 * game's own program: it's run until its scripts start, a second or two.
 */
Error readScriptLibraries(const std::filesystem::path &gameFolder, std::map<uint32_t, ScriptLibrary> &out);

} // namespace reluva::gamepp
