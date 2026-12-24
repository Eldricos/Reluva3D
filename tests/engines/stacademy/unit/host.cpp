// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The hosted program (host/game_process.h, host/player.h), with a made-up
// one that only asks for CDs, as the game's asks.

#include "engines/registry.h"
#include "engines/stacademy/host/game_process.h"
#include "engines/stacademy/host/player.h"

#include "backends/networking/sockets/socket_net.h"
#include "common/headless_system.h"
#include "common/stream.h"
#include "tests/engines/stacademy/fixtures.h"
#include "tests/engines/stacademy/program.h"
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

// A program that asks for CD `first`, then CD `second`, and exits with
// what the first gave times 16 and what the second gave.
std::vector<uint8_t> program(uint8_t first, uint8_t second) {
    made::Code code;
    code.add({0x6a, 0, 0x6a, 0, 0xb9, first, 0, 0, 0}) // push 0; push 0; mov ecx, first
        .call("request")
        .add({0xc1, 0xe0, 4, 0x50})                     // shl eax, 4; push eax
        .add({0x6a, 0, 0x6a, 0, 0xb9, second, 0, 0, 0}) // push 0; push 0; mov ecx, second
        .call("request")
        .add({0x59, 0x01, 0xc8, 0xc3}); // pop ecx; add eax, ecx; ret
    made::addRequest(code);
    return code.program();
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
    CHECK(exitCode == (1u << 4) + made::kAsked);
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

// A program that writes a message, as the game's do, with no output of its own.
void testMessages(const std::filesystem::path &tmp) {
    made::writeWholeGame(tmp / "game");
    made::Code code;
    code.call("print").add({0x31, 0xc0, 0xc3}); // xor eax, eax; ret
    made::addRequest(code);
    code.function("print")
        .add({0x81, 0xec, 0, 1, 0, 0, 0xa1}) // sub esp, 0x100; mov eax, [the output]
        .u32(made::kData)
        .add({0x85, 0xc0, 0x90, 0x53, 0x74, 0x2f}) // test eax, eax; nop; push ebx; je to the end
        .add({0x8d, 0x4c, 0x24, 0x04, 0xc7, 0x01}) // lea ecx, [esp + 4]; mov dword [ecx], the text
        .add({'H', 'i', '!', 0, 0xff, 0x15})       // call [the output]
        .u32(made::kData)
        .pad("print", 17 + 0x2f)
        .add({0x5b, 0x81, 0xc4, 0, 1, 0, 0, 0xc3}); // pop ebx; add esp, 0x100; ret
    CHECK(writeFile(tmp / "game" / "sfa.exe", code.program()));
    GameProcess game(tmp / "game", tmp / "save");
    std::vector<std::string> messages;
    game.message = [&](const std::string &text) { messages.push_back(text); };
    CHECK(!game.load());
    uint32_t exitCode = 1;
    CHECK(!game.run(exitCode) && exitCode == 0);
    CHECK(messages == std::vector<std::string>{"Hi!"});

    // One without that function can't show any.
    CHECK(writeFile(tmp / "game" / "sfa.exe", program(1, 1)));
    GameProcess other(tmp / "game", tmp / "save");
    other.message = [](const std::string &) {};
    CHECK(other.load());
}

void testUnknownPrograms(const std::filesystem::path &tmp) {
    made::writeWholeGame(tmp / "game");
    CHECK(GameProcess(tmp / "game", tmp / "save").load()); // not a program
    std::vector<uint8_t> other = program(1, 1);
    other[made::kHeaders + 45] ^= 1; // its request for a CD isn't the game's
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

// It's in a network game while it has a socket open, and has none without a network.
void testNetworked(const std::filesystem::path &tmp) {
    made::writeWholeGame(tmp / "game");
    const auto call = [](GameProcess &game, int ordinal, const std::vector<uint32_t> &arguments) {
        uint32_t result = 0;
        CHECK(
            !game.cpu().call(game.process().provided("WSOCK32.dll", "#" + std::to_string(ordinal)), arguments, result));
        return result;
    };
    constexpr int kStartup = 115;
    constexpr int kSocket = 23;
    constexpr int kClose = 3;
    const std::vector<uint32_t> ipx{6, 2, 1000};
    GameProcess alone(tmp / "game");
    CHECK(call(alone, kStartup, {0x101, 0}) != 0 && !alone.networked());
    x86::Winsock::Options network;
    network.sockets = net::systemSockets();
    GameProcess game(tmp / "game", {}, kProgram, network);
    CHECK(call(game, kStartup, {0x101, 0}) == 0 && !game.networked());
    const uint32_t socket = call(game, kSocket, ipx);
    CHECK(game.networked());
    CHECK(call(game, kClose, {socket}) == 0 && !game.networked());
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
                                                                {"messages", testMessages},
                                                                {"unknown programs", testUnknownPrograms},
                                                                {"player", testPlayer},
                                                                {"networked", testNetworked},
                                                                {"engine", testEngine}});
