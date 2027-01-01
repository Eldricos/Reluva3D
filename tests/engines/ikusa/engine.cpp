// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Ikusa as a whole, without any game's files: the basic engine test, run
// by ctest and CI. It makes a small install of its own, takes the engine
// through what playing does, and writes what happens into a record (counts,
// checksums: tests/support/record.h), compared with
// tests/engines/ikusa/data/engine-record.txt.
//
//   reluva-tests ikusa.engine [--update]
//
// The game's own program is only in the game's files (gamedata.cmake runs
// it), so this goes as far as a run without it does:
//   - an empty folder isn't taken for a game;
//   - the process set up: the PC a Japanese one, the game's folder read
//     from C:, and what's written going to the save folder instead;
//   - the program loaded, played and run by the engine, each failing as it
//     should without the game's files or on made-up ones.

#include "common/headless_system.h"
#include "engines/ikusa/galaxyangel/host/game_process.h"
#include "engines/ikusa/galaxyangel/host/player.h"
#include "engines/registry.h"

#include "tests/support/record.h"
#include "tests/support/test.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace reluva;
using namespace reluva::ikusa::galaxyangel;

namespace {

void writeText(const std::filesystem::path &path, const std::string &text) {
    std::ofstream(path, std::ios::binary) << text;
}

std::string readText(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

// `text` with `dir` taken out, as the record mustn't hold where the test ran.
std::string withoutDir(std::string text, const std::filesystem::path &dir) {
    if (const size_t at = text.find(dir.string()); at != std::string::npos)
        text.replace(at, dir.string().size(), "<dir>");
    std::replace(text.begin(), text.end(), '\\', '/');
    return text;
}

void process(const std::filesystem::path &dir, const std::filesystem::path &saves, test::Record &rec) {
    writeText(dir / "kept.txt", "as it was");
    GameProcess game(dir, saves, nullptr, 32);
    x86::Win32Process &p = game.process();
    x86::Cpu &cpu = game.cpu();
    const auto call = [&](const char *name, const std::vector<uint32_t> &args) {
        uint32_t result = 0;
        CHECK(!cpu.call(p.provided("KERNEL32.dll", name), args, result));
        return result;
    };
    rec.add("process.codepage", int64_t(call("GetACP", {})));
    const uint32_t text = p.memory().alloc(64);
    cpu.writeString(text, "C:\\kept.txt", 64);
    const uint32_t file = call("CreateFileA", {text, 0x40000000, 0, 0, 3, 0, 0}); // to be written, as it is
    cpu.writeString(text + 32, "IS", 3);
    CHECK(call("WriteFile", {file, text + 32, 2, text + 40, 0}) == 1);
    call("CloseHandle", {file});
    rec.add("process.kept", readText(dir / "kept.txt"));
    rec.add("process.written", readText(saves / "kept.txt"));
    rec.add("process.load", withoutDir(game.load().message, dir));
}

void play(const MetaEngine &engine, const std::filesystem::path &dir, const std::filesystem::path &saves,
          test::Record &rec) {
    // The player: its thread finds nothing it can load, and stops.
    {
        Player player(dir, saves, {});
        player.start();
        std::string error;
        const auto give = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (!player.finished(error) && std::chrono::steady_clock::now() < give)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        rec.add("player.error", withoutDir(error, dir));
        // Stopped, it can't be paused, and letting it go on succeeds.
        CHECK(!player.pause(true) && player.pause(false));
    }
    const auto run = [&] {
        HeadlessSystem sys;
        GameTarget target;
        target.engineId = engine.id();
        target.gameId = "galaxyangel";
        target.description = "Galaxy Angel";
        target.path = dir;
        target.savePath = saves;
        return withoutDir(engine.create(sys, target)->run().message, dir);
    };
    rec.add("engine.empty", run());
    writeText(dir / "GA.exe", "not a program");
    for (const char *library : {"IksBase.dll", "Iks2DGrp.dll", "IksApp.dll", "Iks3DGrp.dll", "IksSnd.dll"})
        writeText(dir / library, "not a library");
    rec.add("engine.install", run());
}

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    std::filesystem::create_directories(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("ikusa");
    if (!engine)
        return test::fail("ikusa isn't registered");
    rec.add("detect.games", static_cast<int64_t>(engine->detect(dir).size()));
    process(dir, tmp / "saves", rec);
    play(*engine, dir, tmp / "saves", rec);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/ikusa/data/engine-record.txt", "ikusa.engine",
              "tests/engines/ikusa/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("ikusa.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });
