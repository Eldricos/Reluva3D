// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sparkal engine's unit tests: the hosted program's set-up
// (GameProcess) and its thread (Player), without the game's files: what it
// stands in for that no other game asks, the display modes it offers, its
// network, and what's said when the program isn't there.

#include "engines/sparkal/host/game_process.h"
#include "engines/sparkal/host/player.h"

#include "common/net.h"

#include "tests/support/test.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <optional>
#include <thread>
#include <vector>

using namespace reluva;

namespace {

void testStandIns(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp / "game");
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
    CHECK(!game.glide());
    cpu.write32(out, 7);
    CHECK(call("glide2x.dll", "_grSstQueryBoards@4", {out}) == 1 && cpu.read32(out) == 0);
    // 8-bit modes for the intro, the menus and the renderer.
    const auto &modes = game.directX().modes;
    CHECK(std::any_of(modes.begin(), modes.end(),
                      [](const x86::DirectX::Mode &m) { return m.width == 640 && m.height == 480 && m.bits == 8; }));
    CHECK(std::filesystem::is_directory(tmp / "save"));
    // The careers' folder, as the installer leaves it: New Game writes the
    // career in it at once.
    CHECK(std::filesystem::is_directory(tmp / "save" / "games" / "careers"));
    const uint32_t name = process.memory().alloc(32);
    cpu.writeString(name, "C:\\games\\careers\\joe.str", 32);
    const uint32_t file = call("KERNEL32.dll", "CreateFileA", {name, 0x40000000, 0, 0, 2, 0x80, 0});
    CHECK(file != 0xffffffffu && call("KERNEL32.dll", "CloseHandle", {file}) == 1);
    CHECK(std::filesystem::is_regular_file(tmp / "save" / "games" / "careers" / "joe.str"));
}

// With the 3dfx renderer: one Voodoo Graphics board, its Glide window
// opened and closed as the game's drives do.
void testGlide(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp / "game");
    sparkal::GameProcess game(tmp / "game", tmp / "save", {}, sparkal::Renderer::kGlide);
    CHECK(game.glide());
    if (!game.glide())
        return;
    // Whether the test has a GPU varies: either way it's said, and the
    // window below works the same.
    std::string error;
    if (game.drawGlideOnGpu(error))
        CHECK(game.glideDrawnBy().rfind("the GPU (", 0) == 0);
    else
        CHECK(!error.empty() && game.glideDrawnBy() == "the processor");
    x86::Cpu &cpu = game.cpu();
    x86::Win32Process &process = game.process();
    uint32_t r = 0;
    auto call = [&](const char *name, const std::vector<uint32_t> &args) {
        CHECK(!cpu.call(process.provided("glide2x.dll", name), args, r));
        return r;
    };
    const uint32_t out = process.memory().alloc(4);
    CHECK(call("_grSstQueryBoards@4", {out}) == 1 && cpu.read32(out) == 1);
    call("_grGlideInit@0", {});
    call("_grSstSelect@4", {0});
    // Timed only once asked: grGlideInit before, grSstWinOpen after.
    game.glide()->timeCalls(true);
    CHECK(call("_grSstWinOpen@28", {0, 7, 0, 0, 0, 2, 1}) == 1); // 640x480, 60 Hz
    CHECK(game.glide()->callTimes().count("grSstWinOpen") == 1 && game.glide()->callTimes().count("grGlideInit") == 0);
    game.glide()->clearCallTimes();
    CHECK(game.glide()->callTimes().empty());
    CHECK(game.glide()->core().pipeline().isOpen());
    call("_grSstWinClose@0", {});
    CHECK(!game.glide()->core().pipeline().isOpen());
}

// With the OpenGL renderer: the program's own -o2 first on its command
// line, OpenGL served, and no 3dfx board.
void testOpenGl(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp / "game");
    sparkal::GameProcess game(tmp / "game", tmp / "save", "-w", sparkal::Renderer::kOpenGl);
    CHECK(game.openGl() && !game.glide());
    x86::Cpu &cpu = game.cpu();
    std::string line;
    for (uint32_t a = game.process().commandLineAddress(); cpu.read8(a) != 0; ++a)
        line += char(cpu.read8(a));
    CHECK(line.size() > 7 && line.substr(line.size() - 7) == " -o2 -w");
    CHECK(game.process().provided("OPENGL32.dll", "wglCreateContext") != 0);
    CHECK(game.process().provided("GDI32.dll", "ChoosePixelFormat") != 0);
    std::string error;
    CHECK(!game.drawGlideOnGpu(error) && error == "no 3dfx board" && game.glideDrawnBy() == "the processor");
    sparkal::GameProcess software(tmp / "game", tmp / "save");
    CHECK(!software.openGl());
}

void testNoProgram(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp / "game");
    sparkal::GameProcess game(tmp / "game", tmp / "save");
    const Error e = game.load();
    CHECK(e && e.message.find("SMACKW32.DLL") != std::string::npos);
    uint32_t exitCode = 0;
    CHECK(game.run(exitCode));
}

// Played without the program: the thread ends, saying why, and the
// player can still be asked everything.
void testPlayerWithoutProgram(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp / "game");
    sparkal::Player player(tmp / "game", tmp / "save");
    Event ev;
    ev.type = EventType::kKeyDown;
    ev.key = key::kEscape;
    player.input(ev);
    player.gamepad(0, nullptr);
    player.start();
    bool ended = true;
    std::string error;
    for (int i = 0; i < 500 && !player.finished(ended, error); ++i)
        player.waitForFrame(std::chrono::milliseconds(10));
    CHECK(player.finished(ended, error) && !ended && error.find("SMACKW32.DLL") != std::string::npos);
    std::vector<uint32_t> pixels;
    int w = 0;
    int h = 0;
    CHECK(!player.frame(pixels, w, h) && player.framesShown() == 0);
    CHECK(!player.fileDialog());
    player.answerFileDialog(std::nullopt); // none waiting: nothing happens
    player.askToClose();                   // nor here, with no window
    CHECK(player.pointerShown());
}

// F1's help: offered to the engine once, the game's thread waiting until
// it's closed.
void testHelp(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp / "game");
    sparkal::Player player(tmp / "game", tmp / "save");
    CHECK(!player.helpFile());
    std::atomic<bool> back{false};
    std::thread game([&] {
        player.showHelp(tmp / "STREETS.HLP");
        back = true;
    });
    std::optional<std::filesystem::path> file;
    for (int i = 0; i < 500 && !file; ++i) {
        player.waitForFrame(std::chrono::milliseconds(10));
        file = player.helpFile();
    }
    CHECK(file && *file == tmp / "STREETS.HLP");
    CHECK(!player.helpFile()); // given once
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    CHECK(!back);
    player.helpClosed();
    game.join();
    CHECK(back);
}

// Network play: DirectPlay offers TCP/IP only once there's a network, and
// the network thread, below normal priority, isn't kept from running.
void testNetwork(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp / "game");
    sparkal::GameProcess game(tmp / "game", tmp / "save");
    x86::Cpu &cpu = game.cpu();
    x86::Win32Process &process = game.process();
    CHECK(process.starvedAfter > 0);
    int listed = 0;
    const uint32_t callback = cpu.addNative("test!EnumerateA", [&](x86::Cpu &c) {
        ++listed;
        c.reg[x86::Cpu::EAX] = 1;
        return 20u;
    });
    uint32_t r = 1;
    const uint32_t enumerate = process.provided("DPLAYX.dll", "#2");
    CHECK(!cpu.call(enumerate, {callback, 0}, r) && r == 0 && listed == 0);
    auto network = net::LoopbackNetwork::create();
    game.directPlay().network.open = [network](uint16_t port) { return network->open(port); };
    CHECK(!cpu.call(enumerate, {callback, 0}, r) && r == 0 && listed == 1);
}

// The rear-view mirror on at the start, as on Windows: the drive's view,
// once made, has its field set; another class's object at the address is
// left as it is.
void testMirror(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp / "game");
    for (const uint32_t vtable : {0x5c3e1cu, 0x5c3e14u}) {
        sparkal::GameProcess game(tmp / "game", tmp / "save");
        x86::Cpu &cpu = game.cpu();
        x86::Win32Process &process = game.process();
        process.onSlice(cpu); // no view yet: nothing to do, asked again later
        const uint32_t view = process.memory().alloc(16);
        cpu.write32(view, vtable);
        cpu.write32(view + 4, 0);
        cpu.write32(0x6ef44c, view);
        process.onSlice(cpu);
        CHECK(cpu.read32(view + 4) == (vtable == 0x5c3e1c ? 1u : 0u));
        cpu.write32(view + 4, 0); // M pressed: set only the once
        process.onSlice(cpu);
        CHECK(cpu.read32(view + 4) == 0);
    }
}

} // namespace

static const reluva::test::Suite kSuite("sparkal.unit.host", {
                                                                 {"stand-ins", testStandIns},
                                                                 {"glide", testGlide},
                                                                 {"opengl", testOpenGl},
                                                                 {"network", testNetwork},
                                                                 {"mirror", testMirror},
                                                                 {"help", testHelp},
                                                                 {"no program", testNoProgram},
                                                                 {"player without program", testPlayerWithoutProgram},
                                                             });
