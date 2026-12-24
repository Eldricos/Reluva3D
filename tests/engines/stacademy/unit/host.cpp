// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The hosted program (host/game_process.h, host/player.h), with a made-up
// one that only asks for CDs, as the game's asks.

#include "engines/registry.h"
#include "engines/stacademy/host/game_process.h"
#include "engines/stacademy/host/player.h"

#include "common/headless_system.h"
#include "common/stream.h"
#include "tests/engines/stacademy/fixtures.h"
#include "tests/support/test.h"

#include <chrono>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::stacademy;
namespace made = reluva::stacademy::test;

namespace {

constexpr uint32_t kBase = 0x400000;
constexpr uint32_t kCode = 0x1000; // from the base
constexpr uint32_t kHeaders = 0x200;
// What the made-up request returns when it's left to ask by itself.
constexpr uint8_t kAsked = 7;

// A program that asks for CD `first`, then CD `second`, and exits with
// what the first gave times 16 and what the second gave.
std::vector<uint8_t> program(uint8_t first, uint8_t second) {
    std::vector<uint8_t> code = {
        0x6a, 0,      0x6a, 0,       // push 0; push 0
        0xb9, first,  0,    0,    0, // mov ecx, first
        0xe8, 0x15,   0,    0,    0, // call the request
        0xc1, 0xe0,   4,             // shl eax, 4
        0x50, 0x6a,   0,    0x6a, 0, // push eax; push 0; push 0
        0xb9, second, 0,    0,    0, // mov ecx, second
        0xe8, 3,      0,    0,    0, // call the request
        0x59, 0x01,   0xc8, 0xc3,    // pop ecx; add eax, ecx; ret
    };
    code[10] = uint8_t(code.size() - 14);
    code[28] = uint8_t(code.size() - 32);
    const std::vector<uint8_t> request = {
        0x81, 0xec,   0x50, 0x04, 0,    0,    // sub esp, 0x450
        0x89, 0x54,   0x24, 0x0c,             // mov [esp + 0xc], edx
        0x53, 0x56,   0x8b, 0xd9, 0x57, 0x55, // push ebx; push esi; mov ebx, ecx; push edi; push ebp
        0xe8, 0,      0,    0,    0,    0x58, // call the next; pop eax
        0xb8, kAsked, 0,    0,    0,          // mov eax, kAsked
        0x5d, 0x5f,   0x5e, 0x5b,             // pop ebp; pop edi; pop esi; pop ebx
        0x81, 0xc4,   0x50, 0x04, 0,    0,    // add esp, 0x450
        0xc2, 8,      0,                      // ret 8
    };
    code.insert(code.end(), request.begin(), request.end());

    std::vector<uint8_t> exe(kHeaders + 0x200, 0);
    auto put = [&](size_t at, uint32_t value, int bytes = 4) {
        for (int i = 0; i < bytes; ++i)
            exe[at + size_t(i)] = uint8_t(value >> (8 * i));
    };
    put(0, 0x5a4d, 2); // MZ
    put(0x3c, 0x40);
    put(0x40, 0x4550);   // PE
    put(0x44, 0x14c, 2); // 386
    put(0x46, 1, 2);     // sections
    put(0x54, 0xe0, 2);  // the optional header's size
    put(0x56, 0x102, 2);
    const size_t optional = 0x58;
    put(optional, 0x10b, 2);
    put(optional + 16, kCode); // the entry
    put(optional + 28, kBase);
    put(optional + 32, 0x1000); // sections' alignment, in memory and the file
    put(optional + 36, 0x200);
    put(optional + 56, 0x2000); // its size, and its headers'
    put(optional + 60, kHeaders);
    put(optional + 68, 2, 2);
    put(optional + 72, 0x100000);
    put(optional + 76, 0x1000);
    put(optional + 92, 16);
    const size_t section = optional + 0xe0;
    put(section, 0x7865742e); // .tex
    put(section + 8, 0x1000);
    put(section + 12, kCode);
    put(section + 16, 0x200);
    put(section + 20, kHeaders);
    put(section + 36, 0x60000020);
    std::copy(code.begin(), code.end(), exe.begin() + kHeaders);
    return exe;
}

std::string textOf(const std::filesystem::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

void testDiscs(const std::filesystem::path &tmp) {
    made::writeWholeGame(tmp / "game");
    std::filesystem::remove_all(tmp / "game" / "cd5");
    CHECK(writeFile(tmp / "game" / "sfa.exe", program(3, 5)));
    GameProcess game(tmp / "game", tmp / "save");
    CHECK(game.discInDrive() == 1);
    CHECK(!game.load());
    uint32_t exitCode = 0;
    CHECK(!game.run(exitCode));
    // CD 3 is put in; CD 5 isn't there, so the program asks for it itself.
    CHECK(exitCode == (1u << 4) + kAsked);
    CHECK(game.discInDrive() == 3);
    CHECK(!game.insertDisc(0) && !game.insertDisc(kDiscCount + 1) && !game.insertDisc(5));
    CHECK(game.insertDisc(2) && game.discInDrive() == 2);
}

// The settings the installer writes are made once, then the program's own.
void testSettings(const std::filesystem::path &tmp) {
    made::writeWholeGame(tmp / "game");
    CHECK(writeFile(tmp / "game" / "sfa.exe", program(1, 1)));
    CHECK(!GameProcess(tmp / "game", tmp / "save").load());
    CHECK(textOf(tmp / "save" / "sfa.cfg") == "moviePath=D:\nvoicePath=D:\n");
    CHECK(std::filesystem::is_directory(tmp / "save" / "savegame"));
    std::ofstream(tmp / "save" / "sfa.cfg", std::ios::binary) << "kept";
    CHECK(!GameProcess(tmp / "game", tmp / "save").load());
    CHECK(textOf(tmp / "save" / "sfa.cfg") == "kept");
}

void testUnknownPrograms(const std::filesystem::path &tmp) {
    made::writeWholeGame(tmp / "game");
    CHECK(GameProcess(tmp / "game", tmp / "save").load()); // not a program
    std::vector<uint8_t> other = program(1, 1);
    other[kHeaders + 40] ^= 1; // its request for a CD isn't the game's
    CHECK(writeFile(tmp / "game" / "sfa.exe", other));
    CHECK(GameProcess(tmp / "game", tmp / "save").load());
    std::filesystem::remove(tmp / "game" / "sfa.exe");
    CHECK(GameProcess(tmp / "game", tmp / "save").load());
}

void testPlayer(const std::filesystem::path &tmp) {
    made::writeWholeGame(tmp / "game");
    CHECK(writeFile(tmp / "game" / "sfa.exe", program(1, 2)));
    Player player(tmp / "game", tmp / "save");
    player.start();
    bool ended = false;
    std::string error;
    const auto give = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (!player.finished(ended, error) && std::chrono::steady_clock::now() < give)
        player.waitForFrame(std::chrono::milliseconds(5));
    CHECK(ended && error.empty());
    CHECK(!player.suspend(std::chrono::milliseconds(1))); // nothing left to hold
    player.resume();
}

// As the launcher runs it: until the program exits, or saying why it can't.
void testEngine(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("stacademy");
    if (!engine)
        return reluva::test::fail("stacademy isn't registered");
    made::writeWholeGame(tmp / "game");
    GameTarget target;
    target.engineId = "stacademy";
    target.gameId = kGameId;
    target.description = "Star Trek: Starfleet Academy";
    target.path = tmp / "game";
    target.savePath = tmp / "save";
    HeadlessSystem sys;
    CHECK(engine->create(sys, target)->run());
    CHECK(writeFile(tmp / "game" / "sfa.exe", program(1, 4)));
    CHECK(!engine->create(sys, target)->run());
    // The Direct3D program instead, which isn't one yet, by the setting.
    target.settings["drawing"] = "direct3d";
    CHECK(engine->create(sys, target)->run());
    CHECK(writeFile(tmp / "game" / kDirect3DProgram, program(1, 4)));
    CHECK(!engine->create(sys, target)->run());
}

} // namespace

static const reluva::test::Suite kSuite("stacademy.unit.host", {{"discs", testDiscs},
                                                                {"settings", testSettings},
                                                                {"unknown programs", testUnknownPrograms},
                                                                {"player", testPlayer},
                                                                {"engine", testEngine}});
