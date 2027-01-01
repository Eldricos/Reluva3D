// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/host/script_commands.h"

#include "engines/gamepp/host/game_process.h"

#include "audio/mixer.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <string>
#include <system_error>
#include <thread>

namespace reluva::gamepp {

namespace {

// Entries of the program's classes' tables of functions, and what's in each.
struct Entry {
    uint32_t address;
    uint32_t function;
};
constexpr size_t kNameLibrarySize = 7;
struct Release {
    Entry setOperator;    // GamePPSysLibraryOp: an operator's function
    Entry nameOperator;   // GamePPVisLibraryOp: its name
    Entry setCommand;     // GamePPGlobalSysArgumentSubFunc: a command's function
    Entry nameCommand;    // GamePPGlobalVisArgumentSubFunc: its name
    Entry nameGroup;      // The same: a group's name
    Entry giveFunctions;  // GamePPSysLibraryProc: its list of functions
    Entry giveNames;      // GamePPVisLibraryProc: its list of names
    uint32_t nameLibrary; // GamePPSysLibraryDefer's constructor, and its first two instructions
    std::array<uint8_t, kNameLibrarySize> nameLibraryStart;
};
constexpr std::array<Release, 2> kReleases = {{
    // 1.0
    {{0x7d49b0, 0x6c6c40},
     {0x7d5220, 0x6d3910},
     {0x7cf3e0, 0x596040},
     {0x7cf460, 0x596830},
     {0x7cf46c, 0x596380},
     {0x7c4c30, 0x6fdd60},
     {0x7c506c, 0x6fdd70},
     0x517af0,
     {0x6a, 0xff, 0x68, 0x7e, 0x6e, 0x79, 0x00}},
    // 1.1
    {{0x7d49c0, 0x6c73f0},
     {0x7d5230, 0x6d40c0},
     {0x7cf3f8, 0x596a10},
     {0x7cf478, 0x597200},
     {0x7cf484, 0x596d50},
     {0x7c4c30, 0x6fe470},
     {0x7c506c, 0x69c5d0},
     0x5179b0,
     {0x6a, 0xff, 0x68, 0x6e, 0x79, 0x79, 0x00}},
}};

bool isRelease(x86::Cpu &cpu, const Release &r) {
    for (const Entry &e :
         {r.setOperator, r.nameOperator, r.setCommand, r.nameCommand, r.nameGroup, r.giveFunctions, r.giveNames})
        if (!cpu.valid(e.address, 4) || cpu.read32(e.address) != e.function)
            return false;
    for (uint32_t i = 0; i < kNameLibrarySize; ++i)
        if (cpu.read8(r.nameLibrary + i) != r.nameLibraryStart[i])
            return false;
    return true;
}

constexpr uint32_t kIdOffset = 8; // of a library's id, in the classes that have one

// Of a running script's context, and of what it points to. A name is a
// pointer to its text.
constexpr uint32_t kContextTemplate = 0x08; // GamePPVisObjectTemplate
constexpr uint32_t kContextSection = 0x20;  // GamePPSysMessage, for one
constexpr uint32_t kContextLine = 0x2c;
constexpr uint32_t kTemplateName = 0x290;
constexpr uint32_t kSectionName = 0x0c;

constexpr int kMixerRate = 22050;
constexpr std::chrono::seconds kLongestStart(60); // far more than the 2 it takes

constexpr uint32_t kCodeBlock = 4096;
constexpr uint8_t kPush = 0x68;
constexpr uint8_t kCall = 0xe8;
constexpr uint8_t kJump = 0xe9;

void writeBranch(x86::Cpu &cpu, uint32_t at, uint8_t opcode, uint32_t to) {
    cpu.write8(at, opcode);
    cpu.write32(at + 1, to - (at + 5));
}

uint32_t self(const x86::Cpu &cpu) {
    return cpu.reg[x86::Cpu::ECX];
}

} // namespace

uint32_t ScriptCommands::code(uint32_t size) {
    if (_codeEnd - _code < size) {
        _code = _game.process().memory().alloc(kCodeBlock);
        _codeEnd = _code + kCodeBlock;
    }
    const uint32_t at = _code;
    _code += size;
    return at;
}

void ScriptCommands::before(uint32_t entry, const char *name, x86::Cpu::Native native) {
    x86::Cpu &cpu = _game.cpu();
    const uint32_t at = code(10);
    writeBranch(cpu, at, kCall, cpu.addNative(std::string("gamepp!") + name, std::move(native)));
    writeBranch(cpu, at + 5, kJump, cpu.read32(entry));
    cpu.write32(entry, at);
}

void ScriptCommands::wrap(const Wrapped &function, x86::Cpu &cpu, int argument) {
    const uint32_t place = cpu.reg[x86::Cpu::ESP] + 4 + 4 * uint32_t(argument);
    const uint32_t address = cpu.read32(place);
    if (!address)
        return;
    const uint32_t at = code(15);
    cpu.write8(at, kPush);
    cpu.write32(at + 1, uint32_t(_wrapped.size()));
    writeBranch(cpu, at + 5, kCall, _called);
    writeBranch(cpu, at + 10, kJump, address);
    cpu.write32(place, at);
    _wrapped.push_back(function);
}

ScriptCommands::Library &ScriptCommands::ofList(uint32_t list) {
    const auto library = _libraryOf.find(list);
    return library != _libraryOf.end() ? _libraries[library->second] : _lists[list];
}

void ScriptCommands::giveList(uint32_t list, uint32_t library) {
    Library &to = _libraries[library];
    const Library from = std::move(_lists[list]);
    _lists.erase(list);
    _libraryOf[list] = library;
    for (const auto &[group, name] : from.groups)
        to.groups[group] = name;
    for (const auto &[number, function] : from.commands) {
        ScriptFunction &f = to.commands[number];
        if (!function.name.empty())
            f.name = function.name;
        if (function.address)
            f.address = function.address;
    }
}

Error ScriptCommands::attach() {
    x86::Cpu &cpu = _game.cpu();
    const auto release =
        std::find_if(kReleases.begin(), kReleases.end(), [&](const Release &r) { return isRelease(cpu, r); });
    if (release == kReleases.end())
        return Error::fail("the script commands are only known in focom.exe 1.0 and 1.1");

    // The natives are entered as the functions they stand before: argument
    // 0 is the return address.
    _called = cpu.addNative("gamepp!called", [this](x86::Cpu &c) {
        const uint32_t index = c.arg(0);
        if (onCall && index < _wrapped.size()) {
            const Wrapped &w = _wrapped[index];
            // By the calls of an operator (0x61050c) and of a line (0x596328).
            const uint32_t context = c.arg(w.isOperator ? 2 : 4);
            const auto library = _libraryOf.find(w.owner);
            Call call;
            call.isOperator = w.isOperator;
            call.library = w.isOperator ? w.owner : library != _libraryOf.end() ? library->second : 0;
            call.number = w.number;
            call.object = c.string(c.read32(c.read32(context + kContextTemplate) + kTemplateName));
            call.section = c.string(c.read32(c.read32(context + kContextSection) + kSectionName));
            call.line = c.read32(context + kContextLine);
            call.arguments = c.arg(w.isOperator ? 3 : 5);
            call.words = c.arg(w.isOperator ? 4 : 6);
            onCall(c, call);
        }
        return 4u;
    });
    before(release->setOperator.address, "set operator", [this](x86::Cpu &c) {
        const uint32_t library = c.read32(self(c) + kIdOffset);
        _libraries[library].operators[c.arg(1)].address = c.arg(2);
        wrap({true, library, c.arg(1)}, c, 2);
        return 0u;
    });
    before(release->nameOperator.address, "name operator", [this](x86::Cpu &c) {
        _libraries[c.read32(self(c) + kIdOffset)].operators[c.arg(1)].name = c.string(c.arg(2));
        return 0u;
    });
    before(release->setCommand.address, "set command", [this](x86::Cpu &c) {
        const uint32_t number = c.arg(1) << 16 | (c.arg(2) & 0xffff);
        ofList(self(c)).commands[number].address = c.arg(3);
        wrap({false, self(c), number}, c, 3);
        return 0u;
    });
    before(release->nameCommand.address, "name command", [this](x86::Cpu &c) {
        ofList(self(c)).commands[c.arg(1) << 16 | (c.arg(2) & 0xffff)].name = c.string(c.arg(3));
        return 0u;
    });
    before(release->nameGroup.address, "name group", [this](x86::Cpu &c) {
        if (c.arg(2))
            ofList(self(c)).groups[c.arg(1)] = c.string(c.arg(2));
        return 0u;
    });
    for (const Entry &e : {release->giveFunctions, release->giveNames})
        before(e.address, "give list", [this](x86::Cpu &c) {
            giveList(c.arg(1), c.read32(self(c) + kIdOffset));
            return 0u;
        });

    const uint32_t start = code(uint32_t(kNameLibrarySize) + 5);
    for (uint32_t i = 0; i < kNameLibrarySize; ++i)
        cpu.write8(start + i, release->nameLibraryStart[i]);
    writeBranch(cpu, start + uint32_t(kNameLibrarySize), kJump, release->nameLibrary + uint32_t(kNameLibrarySize));
    const uint32_t named = code(10);
    writeBranch(cpu, named, kCall, cpu.addNative("gamepp!name library", [this](x86::Cpu &c) {
        _libraries[c.arg(2)].name = c.string(c.arg(3));
        return 0u;
    }));
    writeBranch(cpu, named + 5, kJump, start);
    writeBranch(cpu, release->nameLibrary, kJump, named);
    return Error::success();
}

std::string ScriptCommands::name(const Call &call) const {
    const auto number = [](uint32_t n) {
        char text[16];
        std::snprintf(text, sizeof text, "0x%x", n);
        return std::string(text);
    };
    const auto library = _libraries.find(call.library);
    if (library == _libraries.end())
        return number(call.library) + ": " + number(call.number);
    const Library &l = library->second;
    const std::map<uint32_t, ScriptFunction> &functions = call.isOperator ? l.operators : l.commands;
    const auto function = functions.find(call.number);
    const bool named = function != functions.end() && !function->second.name.empty();
    return (l.name.empty() ? number(call.library) : l.name) + ": " +
           (named ? function->second.name : number(call.number));
}

Error readScriptLibraries(const std::filesystem::path &gameFolder, std::map<uint32_t, ScriptLibrary> &out) {
    out.clear();
    // The program writes its settings as it starts.
    const std::filesystem::path written =
        std::filesystem::temp_directory_path() /
        ("reluva-gamepp-names-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(written);
    Error err;
    {
        audio::Mixer mixer(kMixerRate);
        GameProcess game(gameFolder, written, mixer);
        ScriptCommands commands(game);
        err = game.load();
        if (!err)
            err = commands.attach();
        if (!err) {
            std::atomic<bool> started = false;
            const auto start = std::chrono::steady_clock::now();
            const auto stop = [&](x86::Cpu &cpu) {
                cpu.requestStop();
                game.process().requestExit();
            };
            commands.onCall = [&](x86::Cpu &cpu, const ScriptCommands::Call &) {
                started = true;
                stop(cpu);
            };
            const auto look = [&](x86::Cpu &cpu) {
                if (started || std::chrono::steady_clock::now() - start > kLongestStart)
                    stop(cpu);
            };
            game.process().onSlice = look;
            game.process().idleTick = [&] {
                look(game.cpu());
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            };
            uint32_t exitCode = 0;
            // It's stopped long before its end, so how it ended says nothing.
            static_cast<void>(game.run(exitCode));
            err = started ? Error::success() : Error::fail("the game's program didn't get as far as its scripts");
            out = commands.libraries();
        }
    }
    std::error_code ec;
    std::filesystem::remove_all(written, ec);
    return err;
}

} // namespace reluva::gamepp
