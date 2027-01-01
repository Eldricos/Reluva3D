// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The hosted game without its files: what it's given to start with, and its
// script commands told of, on a made-up program that registers a library as
// focom.exe does.

#include "audio/mixer.h"
#include "common/stream.h"
#include "engines/gamepp/host/game_process.h"
#include "engines/gamepp/host/script_commands.h"

#include "tests/support/test.h"

#include <initializer_list>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::gamepp;

namespace {

constexpr uint32_t kStack = 0x1000000;

void testSettings(const std::filesystem::path &tmp) {
    audio::Mixer mixer(22050);
    GameProcess game(tmp / "game", tmp / "saves", mixer);
    std::vector<uint8_t> settings;
    CHECK(readFile(tmp / "saves/Resource/Focom.ini", settings));
    const std::string text(settings.begin(), settings.end());
    CHECK(text.find("Movies            D:\\\\Resource\\Movies\r\n") != std::string::npos);
    for (const char *folder : {"GameFiles", "Players", "Options"})
        CHECK(std::filesystem::is_directory(tmp / "saves/Resource" / folder));

    const Error loaded = game.load();
    CHECK(loaded && loaded.message.find("No MSVCRT.DLL in ") == 0);
    uint32_t exitCode = 0;
    CHECK(game.run(exitCode).message == "focom.exe isn't loaded");
}

// Of focom.exe's classes, the entries the commands are told of by, with
// functions that only return.
class Program {
public:
    explicit Program(GameProcess &game) : _game(game), _cpu(game.cpu()) {
        _cpu.setStack(kStack);
        function(0x7d49b0, 0x6c6c40, {0x8b, 0x44, 0x24, 0x08, 0xc2, 0x0c, 0x00}); // MOV EAX,[ESP+8]; RET 12
        function(0x7d5220, 0x6d3910, {0xc2, 0x08, 0x00});
        function(0x7cf3e0, 0x596040, {0x8b, 0x44, 0x24, 0x0c, 0xc2, 0x10, 0x00}); // MOV EAX,[ESP+12]; RET 16
        function(0x7cf460, 0x596830, {0xc2, 0x14, 0x00});
        function(0x7cf46c, 0x596380, {0xc2, 0x0c, 0x00});
        function(0x7c4c30, 0x6fdd60, {0xc2, 0x04, 0x00});
        function(0x7c506c, 0x6fdd70, {0xc2, 0x04, 0x00});
        // PUSH -1; PUSH imm32; ADD ESP,8; RET 20
        write(kNameLibrary, {0x6a, 0xff, 0x68, 0x7e, 0x6e, 0x79, 0x00, 0x83, 0xc4, 0x08, 0xc2, 0x14, 0x00});
    }

    static constexpr uint32_t kSetOperator = 0x7d49b0;
    static constexpr uint32_t kNameOperator = 0x7d5220;
    static constexpr uint32_t kSetCommand = 0x7cf3e0;
    static constexpr uint32_t kNameCommand = 0x7cf460;
    static constexpr uint32_t kNameGroup = 0x7cf46c;
    static constexpr uint32_t kGiveFunctions = 0x7c4c30;
    static constexpr uint32_t kGiveNames = 0x7c506c;
    static constexpr uint32_t kNameLibrary = 0x517af0;

    uint32_t object(std::initializer_list<uint32_t> words) {
        const uint32_t at = _game.process().memory().alloc(uint32_t(words.size()) * 4);
        uint32_t i = 0;
        for (const uint32_t w : words)
            _cpu.write32(at + 4 * i++, w);
        return at;
    }
    uint32_t text(const std::string &s) {
        const uint32_t at = _game.process().memory().alloc(uint32_t(s.size()) + 1);
        _cpu.writeString(at, s, uint32_t(s.size()) + 1);
        return at;
    }
    uint32_t call(uint32_t address, uint32_t self, const std::vector<uint32_t> &arguments) {
        uint32_t result = 0;
        _cpu.reg[x86::Cpu::ECX] = self;
        const Error e = _cpu.call(address, arguments, result);
        CHECK(!e);
        return result;
    }
    uint32_t callEntry(uint32_t entry, uint32_t self, const std::vector<uint32_t> &arguments) {
        return call(_cpu.read32(entry), self, arguments);
    }

private:
    void write(uint32_t at, std::initializer_list<uint8_t> bytes) {
        for (const uint8_t b : bytes)
            _cpu.write8(at++, b);
    }
    void function(uint32_t entry, uint32_t at, std::initializer_list<uint8_t> bytes) {
        write(at, bytes);
        _cpu.write32(entry, at);
    }

    GameProcess &_game;
    x86::Cpu &_cpu;
};

void testCommands(const std::filesystem::path &tmp) {
    audio::Mixer mixer(22050);
    GameProcess game(tmp / "game", tmp / "saves", mixer);
    x86::Cpu &cpu = game.cpu();
    ScriptCommands commands(game);
    CHECK(commands.attach().message == "the script commands are only known in focom.exe 1.0 and 1.1");
    Program program(game);
    CHECK(!commands.attach());

    std::vector<uint32_t> ran;
    const uint32_t move = cpu.addNative("test!move", [&](x86::Cpu &c) {
        ran.push_back(c.arg(3));
        return 0u;
    });
    const uint32_t add = cpu.addNative("test!add", [&](x86::Cpu &c) {
        ran.push_back(c.arg(1));
        return 0u;
    });

    // The functions are in their list before it's given to the library, the
    // names in theirs after.
    const uint32_t library = program.object({0, 0, 0x181});
    const uint32_t functions = program.object({0});
    const uint32_t names = program.object({0});
    program.call(Program::kNameLibrary, library, {0, 0x181, program.text("Vector"), 0, 0});
    const uint32_t moveCall = program.callEntry(Program::kSetCommand, functions, {5, 0x1e, move, 0});
    program.callEntry(Program::kGiveFunctions, library, {functions});
    program.callEntry(Program::kGiveNames, library, {names});
    program.callEntry(Program::kNameGroup, names, {5, program.text("Moving"), 0});
    program.callEntry(Program::kNameGroup, names, {5, 0, 0}); // as each name makes sure of its group
    program.callEntry(Program::kNameCommand, names, {5, 0x1e, program.text("Move"), 0, 0});
    const uint32_t addCall = program.callEntry(Program::kSetOperator, library, {0x46, add, 0});
    program.callEntry(Program::kNameOperator, library, {0x46, program.text("Arithmetic\\+")});
    // An argument's list of choices belongs to no library.
    program.callEntry(Program::kNameCommand, program.object({0}), {5, 0x1e, program.text("a choice"), 0, 0});

    CHECK(commands.libraries().size() == 1);
    const ScriptCommands::Library &vector = commands.libraries().at(0x181);
    CHECK(vector.name == "Vector" && vector.groups.size() == 1 && vector.groups.at(5) == "Moving");
    CHECK(vector.commands.size() == 1 && vector.commands.at(0x5001e).name == "Move" &&
          vector.commands.at(0x5001e).address == move);
    CHECK(vector.operators.size() == 1 && vector.operators.at(0x46).address == add);

    // A line's call and an operator's, from the script of a "Sandtrooper".
    const uint32_t from = game.process().memory().alloc(0x294);
    cpu.write32(from + 0x290, program.text("Sandtrooper"));
    const uint32_t section = program.object({0, 0, 0, program.text("Walk")});
    const uint32_t context = program.object({0, 0, from, 0, 0, 0, 0, 0, section, 0, 0, 7});
    std::vector<ScriptCommands::Call> calls;
    commands.onCall = [&](x86::Cpu &, const ScriptCommands::Call &call) { calls.push_back(call); };
    program.call(moveCall, 0, {0, 0, context, 0x1234, 3, 0});
    program.call(addCall, 0, {context, 0x5678, 4, 0});
    CHECK(ran == std::vector<uint32_t>({0x1234, 0x5678}));
    CHECK(calls.size() == 2);
    if (calls.size() != 2)
        return;
    CHECK(commands.name(calls[0]) == "Vector: Move" && commands.name(calls[1]) == "Vector: Arithmetic\\+");
    CHECK(!calls[0].isOperator && calls[0].arguments == 0x1234 && calls[0].words == 3);
    CHECK(calls[1].isOperator && calls[1].arguments == 0x5678 && calls[1].words == 4);
    for (const ScriptCommands::Call &c : calls)
        CHECK(c.object == "Sandtrooper" && c.section == "Walk" && c.line == 7);

    ScriptCommands::Call unnamed;
    unnamed.library = 0x181;
    unnamed.number = 0x99;
    CHECK(commands.name(unnamed) == "Vector: 0x99");
    unnamed.library = 0x3a8;
    CHECK(commands.name(unnamed) == "0x3a8: 0x99");
}

} // namespace

static const reluva::test::Suite kSuite("gamepp.unit.host", {
                                                                {"settings", testSettings},
                                                                {"script commands", testCommands},
                                                            });
