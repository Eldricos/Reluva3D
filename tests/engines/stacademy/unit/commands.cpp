// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Reluva giving the game commands (host/command_keys.h), and continuing a
// saved game, with a made-up program that takes both as the game's does.

#include "common/stream.h"
#include "engines/stacademy/host/command_keys.h"
#include "engines/stacademy/host/game_process.h"
#include "engines/stacademy/host/player.h"
#include "tests/engines/stacademy/fixtures.h"
#include "tests/engines/stacademy/program.h"
#include "tests/support/test.h"

#include <algorithm>
#include <chrono>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

using namespace reluva;
using namespace reluva::stacademy;
namespace made = reluva::stacademy::test;

namespace {

// What the program writes.
constexpr uint32_t kCount = made::kData;           // commands run
constexpr uint32_t kTablesOpen = made::kData + 4;  // as the game's own
constexpr uint32_t kTables = made::kData + 8;      // where each is, from the second on
constexpr uint32_t kNow = made::kData + 0x20;      // its clock: its frames so far
constexpr uint32_t kHeldNext = made::kData + 0x24; // when held commands are next due
constexpr uint32_t kLoaded = made::kData + 0x28;   // the slot its main menu loaded
constexpr uint32_t kLoader = made::kData + 0x2c;   // and the procedure told of it
constexpr uint32_t kMenus = made::kData + 0x30;    // main menus shown
constexpr uint32_t kScript = made::kData + 0x34;
constexpr uint32_t kRan = made::kData + 0x100; // the commands run, in order, over and over
constexpr uint32_t kKept = 64;

constexpr uint8_t kProcedure = 0x34; // its menu's script's, for loading

// The commands its own keys give each frame, and a joystick button's.
constexpr uint8_t kNativeHeld = 13;
constexpr uint8_t kNativeTyped = 21;
constexpr uint8_t kNativeButton = 20;

// A program whose functions start as the game's do. It shows its main menu
// twice, then goes through `frames` frames (0: without end), taking the
// commands of its joystick's four buttons and of two keys in each.
std::vector<uint8_t> program(uint8_t frames) {
    made::Code code;
    for (int menu = 0; menu < 2; ++menu)
        code.add({0x6a, 0, 0x6a, 0, 0x6a, 0, 0x6a, 0, 0x6a, 0, 0x6a, 0}) // push 0, six times
            .add({0xb9, 0x78, 0, 0, 0, 0xba, kProcedure, 0, 0, 0})       // mov ecx, 0x78; mov edx, kProcedure
            .call("menu");
    code.add({0xbb, frames, 0, 0, 0}); // mov ebx, frames
    const size_t loop = code.bytes.size();
    code.add({0xff, 0x05}).u32(kNow); // inc [kNow]
    for (int button = 0; button < 4; ++button)
        code.add({0x6a, 1, 0x68, 0x11 + button, 2, 0, 0}) // push 1; push the button as a typed key
            .add({0xba, 0xff, 0xff, 0xff, 0xff})          // mov edx, -1
            .add({0xb9, button, 1, 0, 0})                 // mov ecx, 0x100 + button
            .call("button");
    code.add({0xb9, kNativeHeld, 0, 0, 0}).call("run").add({0xb9, kNativeTyped, 0, 0, 0}).call("run");
    code.add({0x4b, 0x0f, 0x85}); // dec ebx; jnz loop
    code.u32(uint32_t(loop - (code.bytes.size() + 4)));
    code.add({0x33, 0xc0, 0xc3}); // xor eax, eax; ret
    made::addRequest(code);
    code.function("run")
        .add({0x83, 0xf9, 0xff, 0x74, 0x22}) // cmp ecx, -1; je the end
        .add({0xc1, 0xe1, 4, 0x8b, 0x81})    // shl ecx, 4; mov eax, [ecx + kRan]
        .u32(kRan)
        .add({0xc1, 0xe9, 4, 0xa1}) // shr ecx, 4; mov eax, [kCount]
        .u32(kCount)
        .add({0x83, 0xe0, kKept - 1, 0x89, 0x0c, 0x85}) // and eax, kKept - 1; mov [eax * 4 + kRan], ecx
        .u32(kRan)
        .add({0xff, 0x05}) // inc [kCount]
        .u32(kCount)
        .add({0xc3, 0xb8, 0xff, 0xff, 0xff, 0xff, 0xc3}); // ret; mov eax, -1; ret
    code.function("one").add({0xb8, 1, 0, 0, 0, 0xc3});
    code.function("button")
        .add({0x53, 0x56, 0x57, 0x8b, 0xf2, 0x8b, 0xd9, 0x33, 0xff}) // the three pushed; esi, ebx and edi set
        .call("one")
        .add({0x85, 0xc0, 0x74, 0x23, 0xa1}) // test eax, eax; jz the end; mov eax, [kNow]
        .u32(kNow)
        .pad("button", 0x20)
        .add({0x83, 0xc9, 0xff, 0x81, 0xfb, 0, 1, 0, 0}) // or ecx, -1; cmp ebx, 0x100
        .add({0x75, 5, 0xb9, kNativeButton, 0, 0, 0})    // jnz past the next; mov ecx, kNativeButton
        .call("run")
        .add({0x8b, 0xc7, 0x5f, 0x5e, 0x5b, 0xc2, 8, 0}); // mov eax, edi; pop the three; ret 8
    code.function("typed")
        .add({0xa1})
        .u32(kTablesOpen)
        .add({0x85, 0xc0, 0x7e, 0x0d, 0x8b, 0x0c, 0x85})
        .u32(kTables)
        .add({0x8b, 0x54, 0x24, 0x10, 0x85, 0xd2, 0xc3});
    code.function("held").add({0xa1}).u32(kNow).add({0x33, 0xff, 0x83, 0xc0, 0x64, 0x33, 0xdb, 0xa3}).u32(kHeldNext);
    code.function("menu")
        .add({0x8b, 0x44, 0x24, 8, 0x56, 0x8b, 0x74, 0x24, 0x14, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0x89, 0x0d})
        .u32(kScript)
        .add({0xff, 0x05}) // inc [kMenus]
        .u32(kMenus)
        .add({0x5f, 0x5e, 0xc2, 0x18, 0}); // pop edi; pop esi; ret 0x18
    code.function("load")
        .add({0x83, 0xec, 8, 0x85, 0xd2, 0x53, 0x74, 0, 0x8b, 0x44, 0x24, 0x14, 0x89, 0x44, 0x24, 4, 0x83, 0xf8, 1})
        .add({0x74, 0, 0x8b, 0x44, 0x24, 0x10, 0xa3}) // mov eax, [its first argument]; mov [kLoaded], eax
        .u32(kLoaded)
        .add({0x89, 0x15}) // mov [kLoader], edx
        .u32(kLoader)
        .add({0x5b, 0x83, 0xc4, 8, 0xc2, 8, 0}); // pop ebx; add esp, 8; ret 8
    return code.program();
}

// The commands the program ran, up to kKept of them.
std::vector<int> ran(x86::Cpu &cpu) {
    std::vector<int> commands;
    for (uint32_t i = 0; i < std::min(cpu.read32(kCount), kKept); ++i)
        commands.push_back(int(cpu.read32(kRan + 4 * i)));
    return commands;
}

struct Made {
    GameProcess game;
    uint32_t exitCode = 0;

    Made(const std::filesystem::path &tmp, uint8_t frames) : game(tmp / "game", tmp / "save") {
        made::writeWholeGame(tmp / "game");
        CHECK(writeFile(tmp / "game" / "sfa.exe", program(frames)));
    }
    void run() {
        CHECK(!game.load() && game.hasCommands());
        CHECK(!game.run(exitCode) && exitCode == 0);
    }
};

void testNative(const std::filesystem::path &tmp) {
    Made m(tmp, 2);
    m.run();
    // Nothing of Reluva's: the program is as it was.
    CHECK((ran(m.game.cpu()) == std::vector<int>{20, 13, 21, 20, 13, 21}));
    CHECK(m.game.cpu().read32(kMenus) == 2 && m.game.cpu().read32(kHeldNext) == 0);
}

void testCommands(const std::filesystem::path &tmp) {
    Made m(tmp, 2);
    int turns = 0;
    m.game.commandTaken = [](int command) { return command == 13 || command == 20; };
    m.game.takeCommands = [&](bool heldDue) {
        CHECK(heldDue && !m.game.submenuOpen() && m.game.submenuCommand('g') == -1);
        return ++turns == 1 ? CommandTurn{{13, 91}, true} : CommandTurn{};
    };
    m.run();
    CHECK(turns == 2); // once a frame, not once a button
    // Its own key for a command taken does nothing; its joystick's button
    // and Reluva still give it.
    CHECK((ran(m.game.cpu()) == std::vector<int>{13, 91, 20, 21, 20, 21}));
    CHECK(m.game.cpu().read32(kHeldNext) == 1 + 100);
}

void testSubmenu(const std::filesystem::path &tmp) {
    Made m(tmp, 1);
    m.game.takeCommands = [&](bool) {
        x86::Cpu &cpu = m.game.cpu();
        const uint32_t table = m.game.process().memory().alloc(4 * 0x215);
        for (uint32_t i = 0; i < 0x215; ++i)
            cpu.write32(table + 4 * i, ~0u);
        cpu.write32(table + 4 * 'g', 58);
        cpu.write32(kTablesOpen, 2);
        cpu.write32(kTables + 8, table);
        CHECK(m.game.submenuOpen());
        CHECK(m.game.submenuCommand('g') == 58 && m.game.submenuCommand('r') == -1);
        CHECK(m.game.submenuCommand(-1) == -1 && m.game.submenuCommand(0x215) == -1);
        return CommandTurn{};
    };
    m.run();
}

void testContinue(const std::filesystem::path &tmp) {
    Made m(tmp, 1);
    int resumed = 0;
    m.game.resumeSlot(7);
    m.game.resumed = [&] { ++resumed; };
    m.run();
    // In place of the first menu; the second is shown.
    CHECK(resumed == 1 && m.game.cpu().read32(kMenus) == 1);
    CHECK(m.game.cpu().read32(kLoaded) == 7 && m.game.cpu().read32(kLoader) == kProcedure);
}

Event keyEvent(uint32_t key, bool down, uint16_t mods = 0) {
    Event ev;
    ev.type = down ? EventType::kKeyDown : EventType::kKeyUp;
    ev.key = key;
    ev.mods = mods;
    return ev;
}

// The launcher's bindings through a player, to the program without end.
void testBindings(const std::filesystem::path &tmp) {
    made::writeWholeGame(tmp / "game");
    CHECK(writeFile(tmp / "game" / "sfa.exe", program(0)));
    CommandKeys keys({{"binding.bridge.turn_left", "key:J"},
                      {"binding.bridge.slide_left", "key:Shift+J"},
                      {"binding.bridge.alert", "mouse:right"},
                      {"binding.bridge.turn_right", "axis:0+"},
                      {"binding.bridge.next_target", "wheel:up"},
                      {"binding.bridge.menu", ""}});
    CHECK((keys.taken() == std::set<int>{9, 13, 14, 33, 44, 117}));
    std::mutex mutex;
    std::vector<int> last;
    Player player(tmp / "game", tmp / "save");
    GameProcess *game = nullptr;
    player.setSetup([&](GameProcess &g) { game = &g; });
    player.setTakenCommands(keys.taken());
    player.setOnTurn([&](uint32_t, const Picture &) {
        std::lock_guard<std::mutex> lock(mutex);
        if (game->cpu().read32(kNow))
            last = ran(game->cpu());
        return true;
    });
    // It writes over the commands it ran long ago, so one given once is
    // counted as it's asked for.
    const auto within = [&](const std::function<bool()> &wanted) {
        const auto give = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (!wanted()) {
            if (std::chrono::steady_clock::now() > give)
                return false;
            keys.update(player);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return true;
    };
    const auto running = [&](int command) {
        std::lock_guard<std::mutex> lock(mutex);
        return std::find(last.begin(), last.end(), command) != last.end();
    };
    Event j = keyEvent('j', true);
    CHECK(!keys.event(j, player)); // not in play yet: the game's
    j = keyEvent('j', false);
    keys.event(j, player);
    player.start();
    CHECK(within([&] { return player.inPlay(); }));
    keys.update(player);
    CHECK(!running(kNativeHeld));

    j = keyEvent('j', true, keymod::kAlt); // firing with Alt meanwhile
    CHECK(keys.event(j, player));
    CHECK(within([&] { return running(13); }));
    j = keyEvent('j', false);
    CHECK(!keys.event(j, player));
    CHECK(within([&] { return !running(13); }));

    j = keyEvent('j', true, keymod::kShift);
    CHECK(keys.event(j, player));
    CHECK(within([&] { return running(9); }));
    keys.clear();
    CHECK(within([&] { return !running(9); }));

    // The game keeps the keys nothing is bound to, and Shift with one.
    Event other = keyEvent('t', true);
    CHECK(!keys.event(other, player));
    GamepadState pad;
    pad.axes[0] = 1;
    pad.axes[1] = 1;
    keys.controller(0, &pad, player);
    CHECK(pad.axes[0] == 0 && pad.axes[1] == 1);
    CHECK(within([&] { return running(14); }));
    keys.controller(0, nullptr, player);
    CHECK(within([&] { return !running(14); }));

    Event mouse;
    mouse.type = EventType::kMouseDown;
    mouse.button = MouseButton::kRight;
    CHECK(keys.event(mouse, player));
    mouse.button = MouseButton::kLeft;
    CHECK(!keys.event(mouse, player));
}

} // namespace

static const reluva::test::Suite kSuite("stacademy.unit.commands", {{"the program's own", testNative},
                                                                    {"commands", testCommands},
                                                                    {"a menu's keys", testSubmenu},
                                                                    {"continue", testContinue},
                                                                    {"bindings", testBindings}});
