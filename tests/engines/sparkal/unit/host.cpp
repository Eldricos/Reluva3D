// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sparkal engine's unit tests: the hosted program's set-up
// (GameProcess), without the game's files: what it stands in for that no
// other game asks, the display modes it offers, and what's said when the
// program isn't there.

#include "engines/sparkal/host/game_process.h"

#include "tests/support/test.h"

#include <algorithm>
#include <vector>

using namespace reluva;

namespace {

void testStandIns(const std::filesystem::path &tmp) {
    sparkal::GameProcess game(tmp / "game", tmp / "save");
    x86::Cpu &cpu = game.cpu();
    x86::Win32Process &process = game.process();
    uint32_t r = 0;
    auto call = [&](const char *dll, const char *name, const std::vector<uint32_t> &args) {
        CHECK(!cpu.call(process.provided(dll, name), args, r));
        return r;
    };
    const uint32_t out = process.memory().alloc(4);
    // The largest format a codec has, the one metric asked for; no other.
    CHECK(call("MSACM32.dll", "acmMetrics", {0, 50, out}) == 0 && cpu.read32(out) == 50);
    CHECK(call("MSACM32.dll", "acmMetrics", {0, 30, out}) == 8);
    // No 3dfx board, so the software renderer.
    cpu.write32(out, 7);
    CHECK(call("glide2x.dll", "_grSstQueryBoards@4", {out}) == 1 && cpu.read32(out) == 0);
    // 8-bit modes for the intro, the menus and the renderer.
    const auto &modes = game.directX().modes;
    CHECK(std::any_of(modes.begin(), modes.end(),
                      [](const x86::DirectX::Mode &m) { return m.width == 640 && m.height == 480 && m.bits == 8; }));
    CHECK(std::filesystem::is_directory(tmp / "save"));
}

void testNoProgram(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp / "game");
    sparkal::GameProcess game(tmp / "game", tmp / "save");
    const Error e = game.load();
    CHECK(e && e.message.find("SMACKW32.DLL") != std::string::npos);
    uint32_t exitCode = 0;
    CHECK(game.run(exitCode));
}

} // namespace

static const reluva::test::Suite kSuite("sparkal.unit.host", {
                                                                 {"stand-ins", testStandIns},
                                                                 {"no program", testNoProgram},
                                                             });
