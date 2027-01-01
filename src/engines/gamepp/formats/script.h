// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace reluva::gamepp {

/**
 * An object's script (code.bin), as docs/engines/gamepp/formats/code-bin.md
 * describes: what it declares, and the code of its messages, events and
 * threads. The code is kept as it is in the file; lineOf() takes a line
 * out of it.
 */
struct Script {
    /** What the script's lines call things by: they give a number in this list. */
    struct Name {
        std::string name;
        uint32_t object = 0;  ///< The id of the template that declares it, UINT32_MAX for none.
        uint16_t number = 0;  ///< A message's, thread's or state's; 0xffff for data.
        uint16_t library = 0; ///< What it is: 0x22 a variable, 0x3b a thread...
        uint16_t type = 0;    ///< Data's: the library of its type.
        uint16_t id = 0;
    };
    /** Something each object of the template can be, one of several ways. */
    struct Flag {
        std::string name;
        uint32_t bits = 0;                                     ///< Of the 64 an object has, how many it takes.
        std::vector<std::pair<std::string, uint32_t>> options; ///< With their numbers.
    };
    /** What every kind of data has. */
    struct Data {
        std::string name;
        uint32_t type = 0;   ///< The library of its type.
        uint32_t offset = 0; ///< Of its value among those of its kind *(inferred)*.
        uint32_t id = 0;
        std::array<uint32_t, 2> unknown{};
        std::array<bool, 2> flags{};
    };
    struct Variable {
        uint32_t value = 0; ///< Its first.
        bool flag = false;
        Data data;
    };
    /** A structure, or an array of them, which the file keeps alike. */
    struct Structure {
        uint32_t words = 0; ///< Of 4 bytes, that one takes.
        Data data;
    };
    struct Array {
        uint32_t sizeName = 0; ///< Which name is the Int's that holds how many there are.
        uint32_t value = 0;    ///< What each starts as.
        bool flag = false;
        Data data;
    };
    /** One of the game's files the script uses. */
    struct Resource {
        uint32_t kind = 0;
        std::string file;
        std::string folder;
        int32_t id = 0;
        Data data;
    };
    /** Lines of code: how many, and their words. */
    struct Code {
        uint32_t lines = 0;
        std::vector<uint32_t> words;
    };
    struct Section {
        std::string name;
        std::array<int32_t, 3> unknown{};
        std::optional<Code> code;
    };
    struct Argument {
        std::string name;
        uint32_t type = 0;   ///< The library of its type.
        uint32_t number = 0; ///< What lines call it by: not always its place among them.
    };
    struct Message {
        int32_t unknown = 0;
        std::vector<Argument> arguments;
        Section section;
    };
    struct Event {
        std::array<int32_t, 2> kind{};
        Section section;
    };
    struct State {
        int32_t unknown = 0;
        Section section;
    };
    struct Thread {
        std::string name;
        std::vector<std::optional<State>> states;
    };

    std::vector<uint8_t> attributes;
    std::vector<Flag> flags;
    std::vector<int32_t> references; ///< Ids of templates, -1 for one taken out.
    std::vector<Name> names;
    // Each by its number; empty for one that was deleted.
    std::vector<std::optional<Variable>> variables;
    std::vector<std::optional<Structure>> structures;
    std::vector<std::optional<Array>> arrays;
    std::vector<std::optional<Structure>> structureArrays;
    std::vector<std::optional<Resource>> resources;
    std::vector<std::optional<Event>> events;
    std::vector<std::optional<Message>> messages;
    std::vector<std::optional<Thread>> threads;
};

/** A line of code. */
struct ScriptLine {
    uint32_t library = 0;
    bool off = false;                ///< Switched off by whoever wrote it *(inferred)*.
    bool inStep = false;             ///< Its random numbers are to be the same on every PC of a game (0x50eb20).
    uint8_t indent = 0;              ///< How deep in other lines' blocks it is.
    std::span<const uint32_t> words; ///< What follows the library.
};

/** Reads a script; fails, saying how, on one that doesn't fit together. */
Error readScript(std::span<const uint8_t> data, Script &out);

/** Text in a line itself: a byte for its length, then its characters. */
std::string textIn(std::span<const uint32_t> words);

/** A line, which readScript has checked is there. */
ScriptLine lineOf(const Script::Code &code, uint32_t line);

} // namespace reluva::gamepp
