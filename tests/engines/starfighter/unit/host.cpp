// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Wars: Starfighter's unit tests: the process its program runs in,
// with a made-up program and libraries.

#include "engines/starfighter/host/game_process.h"

#include "tests/support/installshield_writer.h"
#include "tests/support/pe_writer.h"
#include "tests/support/test.h"

#include <string>
#include <vector>

using namespace reluva;

namespace {

using starfighter::GameProcess;

// The program needs one library, which needs another; all the libraries
// ask for one place, and a third is there for one loaded by name.
void testRun(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "install" / "Game";
    test::writeFile(game / "mss32.dll", test::makePe({}));
    test::writeFile(game / "LECCORE.DLL", test::makePe({{{"MSVCRT.dll", {"_chsize", "acos"}}}}));
    test::writeFile(game / "LECGame.dll", test::makePe({{{"LECCore.dll", {"made"}}}}));
    // mov eax, 7; ret
    test::writeFile(
        game / "Europa.exe",
        test::makePe(
            {{{"LECGame.dll", {"made"}}, {"KERNEL32.dll", {"LocalLock"}}}, 0x400000, false, {0xb8, 7, 0, 0, 0, 0xc3}}));
    GameProcess process(tmp / "install", tmp / "saves", {});
    CHECK(!process.load());
    const auto *exe = process.process().module("Europa.exe");
    CHECK(exe && exe->base == 0x400000);
    std::vector<uint32_t> places;
    for (const char *name : {"mss32.dll", "LECCore.dll", "LECGame.dll"}) {
        const auto *library = process.process().module(name);
        CHECK(library && (library->base + library->size <= 0x400000 || library->base >= 0x560000));
        for (const uint32_t place : places)
            CHECK(library && library->base != place);
        places.push_back(library ? library->base : 0);
    }
    // Only what the made-up libraries don't export is missing.
    CHECK(process.process().missingImports().size() == 2);
    uint32_t code = 0;
    CHECK(!process.run(code) && code == 7);
}

// The program ending itself by the C runtime, as the game's menu does.
void testQuit(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "Game";
    test::writeFile(game / "mss32.dll", test::makePe({}));
    // push 3; call [exit], whose address is after the directory and the names' table
    test::writeFile(
        game / "Europa.exe",
        test::makePe({{{"MSVCRT.dll", {"exit"}}}, 0x400000, false, {0x6a, 3, 0xff, 0x15, 0x30, 0x10, 0x40, 0}}));
    GameProcess process(tmp, {}, {});
    CHECK(!process.load());
    uint32_t code = 0;
    CHECK(!process.run(code) && code == 3);
}

void testMissing(const std::filesystem::path &tmp) {
    GameProcess process(tmp, {}, {});
    const Error error = process.load();
    CHECK(error && error.message.find("mss32.dll") != std::string::npos);
    uint32_t code = 0;
    CHECK(process.run(code));
}

// What the program needs of the registry to start: its folders, a renderer
// and the size to draw at.
void testRegistry(const std::filesystem::path &tmp) {
    GameProcess process(tmp, {}, {{1024, 768}});
    const std::string root =
        "HKEY_LOCAL_MACHINE\\SOFTWARE\\LucasArts Entertainment Company LLC\\Star Wars Starfighter\\1.0";
    const auto text = [&](const std::string &key, const std::string &name) {
        const auto value = process.process().registryValue(root + key, name);
        return value ? std::string(value->begin(), value->end()).c_str() : std::string("(none)");
    };
    CHECK(text("", "GameDir") == "C:\\Game" && text("", "Install Path") == "C:");
    CHECK(text("", "Packages") == "C:\\Game\\english.pak;C:\\Game\\resource.pak");
    CHECK(text("\\Renderers", "") == "Direct3D");
    CHECK(process.process().registryValue(root + "\\Renderers\\Direct3D", "DefaultWidth") ==
          std::vector<uint8_t>({0, 4, 0, 0}));
    CHECK(process.process().screenWidth == 1024 && process.process().screenHeight == 768);
}

} // namespace

static const reluva::test::Suite kSuite("starfighter.unit.host",
                                        {
                                            {"run", [](const std::filesystem::path &tmp) { testRun(tmp); }},
                                            {"quit", [](const std::filesystem::path &tmp) { testQuit(tmp); }},
                                            {"missing", [](const std::filesystem::path &tmp) { testMissing(tmp); }},
                                            {"registry", [](const std::filesystem::path &tmp) { testRegistry(tmp); }},
                                        });
