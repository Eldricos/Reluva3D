// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// id Tech 3 unit tests: the QVM interpreter and console variables.

#include "common/fs.h"
#include "engines/idtech3/client/bindings.h"
#include "engines/idtech3/client/joystick_input.h"
#include "engines/idtech3/client/player_input.h"
#include "engines/idtech3/botlib/aas.h"
#include "engines/idtech3/botlib/bot_library.h"
#include "engines/idtech3/botlib/bot_script.h"
#include "engines/idtech3/botlib/character.h"
#include "engines/idtech3/formats/bsp.h"
#include "engines/idtech3/collision.h"
#include "engines/idtech3/cvars.h"
#include "engines/idtech3/eliteforce/cgame_host.h"
#include "engines/idtech3/eliteforce/game_host.h"
#include "engines/idtech3/eliteforce/game_info.h"
#include "engines/idtech3/eliteforce/net_client.h"
#include "engines/idtech3/raven/savegame.h"
#include "engines/idtech3/server/server_world.h"
#include "engines/idtech3/eliteforce/net_fields.h"
#include "engines/idtech3/eliteforce/net_server.h"
#include "engines/idtech3/eliteforce/sp_game_host.h"
#include "engines/idtech3/eliteforce/ui_host.h"
#include "engines/idtech3/formats/entities.h"
#include "engines/idtech3/filesystem.h"
#include "engines/idtech3/info_string.h"
#include "engines/idtech3/games.h"
#include "engines/idtech3/formats/lexer.h"
#include "engines/idtech3/formats/marks.h"
#include "engines/idtech3/render/light_grid.h"
#include "engines/idtech3/formats/md3.h"
#include "engines/idtech3/render/model_cache.h"
#include "engines/idtech3/wire/message.h"
#include "engines/idtech3/wire/netchan.h"
#include "engines/idtech3/render/patch.h"
#include "engines/idtech3/formats/player_animation.h"
#include "engines/idtech3/pure.h"
#include "engines/idtech3/vm/qvm.h"
#include "engines/idtech3/client/server_browser.h"
#include "backends/networking/sockets/socket_net.h"
#include "engines/idtech3/formats/shader.h"
#include "engines/idtech3/raven/ambient_sets.h"
#include "engines/idtech3/audio/sound_system.h"
#include "engines/idtech3/audio/sounds.h"
#include "engines/idtech3/client/page.h"
#include "audio/wav.h"
#include "common/md4.h"
#include "common/zip.h"
#include "engines/registry.h"
#include "tests/engines/idtech3/data/qvm/fake_cgame_qvm.h"
#include "tests/engines/idtech3/data/qvm/fake_game_qvm.h"
#include "tests/engines/idtech3/data/qvm/fake_ui_qvm.h"
#include "tests/engines/idtech3/data/qvm/test_vm_qvm.h"
#include "engines/idtech3/vm/vm_services.h"
#include "tests/engines/idtech3/fixtures.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <random>
#include <memory>
#include <thread>
#include <chrono>
#include <set>
#include <string>

using namespace reluva;
using namespace reluva::idtech3;
namespace q3 = reluva::idtech3;
using namespace reluva::idtech3::fixtures;

// Builds a QVM from instructions, initialised data and literals.
struct QvmAsm {
    std::vector<std::pair<uint8_t, int32_t>> code;
    std::vector<uint8_t> data;
    std::vector<uint8_t> lit;
    int32_t bss = 0;
    int add(uint8_t op, int32_t operand = 0) {
        code.emplace_back(op, operand);
        return int(code.size()) - 1;
    }
    std::vector<uint8_t> build(int32_t magic = 0x12721444) const {
        std::vector<uint8_t> bytes;
        for (const auto &[op, v] : code) {
            bytes.push_back(op);
            const int n = qvmop::operandSize(op);
            for (int i = 0; i < n; ++i)
                bytes.push_back(uint8_t(uint32_t(v) >> (8 * i)));
        }
        while (bytes.size() % 4)
            bytes.push_back(0);
        std::vector<uint8_t> out;
        auto i32 = [&](int32_t x) {
            for (int i = 0; i < 4; ++i)
                out.push_back(uint8_t(uint32_t(x) >> (8 * i)));
        };
        const int32_t header = 32;
        i32(magic);
        i32(int32_t(code.size()));
        i32(header);
        i32(int32_t(bytes.size()));
        i32(header + int32_t(bytes.size()));
        i32(int32_t(data.size()));
        i32(int32_t(lit.size()));
        i32(bss);
        out.insert(out.end(), bytes.begin(), bytes.end());
        out.insert(out.end(), data.begin(), data.end());
        out.insert(out.end(), lit.begin(), lit.end());
        return out;
    }
};

static void testQvm() {
    using namespace qvmop;
    int32_t r = 0;
    // vmMain(command, a, b) = command + a * b; arguments sit at
    // sp + frame + 8 after ENTER frame.
    {
        QvmAsm a;
        a.add(kEnter, 8);
        a.add(kLocal, 16), a.add(kLoad4);
        a.add(kLocal, 20), a.add(kLoad4), a.add(kLocal, 24), a.add(kLoad4), a.add(kMuli), a.add(kAdd);
        a.add(kLeave, 8);
        Qvm vm;
        CHECK(!vm.load(a.build()));
        CHECK(!vm.call(3, {4, 5}, r) && r == 23);
        CHECK(!vm.call(-7, {-2, 3}, r) && r == -13);
    }
    // Recursion: factorial through calls, frames and ARG.
    QvmAsm f;
    f.add(kEnter, 16);
    f.add(kLocal, 24), f.add(kLoad4), f.add(kArg, 8), f.add(kConst, 0), f.add(kCall), f.add(kLeave, 16);
    const int fact = f.add(kEnter, 16);
    f.code[4].second = fact;
    f.add(kLocal, 24), f.add(kLoad4), f.add(kConst, 1);
    const int gt = f.add(kGti, 0);
    f.add(kConst, 1), f.add(kLeave, 16);
    f.code[size_t(gt)].second = int32_t(f.code.size());
    f.add(kLocal, 24), f.add(kLoad4);
    f.add(kLocal, 24), f.add(kLoad4), f.add(kConst, 1), f.add(kSub), f.add(kArg, 8), f.add(kConst, fact), f.add(kCall);
    f.add(kMuli), f.add(kLeave, 16);
    Qvm vm;
    CHECK(!vm.load(f.build()));
    CHECK(!vm.call(5, {}, r) && r == 120);
    CHECK(!vm.call(10, {}, r) && r == 3628800);

    // A system call with a string and a number, and one that calls back
    // into the VM while it's running.
    {
        QvmAsm a;
        a.lit = {'h', 'i', 0, 0};
        a.data = {0, 0, 0, 0};
        a.add(kEnter, 16);
        a.add(kConst, 4), a.add(kArg, 8), a.add(kConst, 42), a.add(kArg, 12), a.add(kConst, -2), a.add(kCall);
        a.add(kConst, 1), a.add(kAdd);
        a.add(kLocal, 24), a.add(kLoad4), a.add(kArg, 8), a.add(kConst, -6), a.add(kCall), a.add(kAdd);
        a.add(kLeave, 16);
        Qvm s;
        CHECK(!s.load(a.build()));
        Qvm inner;
        CHECK(!inner.load(f.build()));
        std::string seen;
        int calls = 0;
        s.setSystemCall([&](Qvm &v, int number, const int32_t *args) -> int32_t {
            ++calls;
            if (number == 1) {
                seen = v.string(args[0]) + "/" + std::to_string(args[1]);
                return 100;
            }
            if (number == 5) {
                // Back into a VM from a system call: here another one, and
                // the running one keeps its state.
                int32_t out = 0;
                return inner.call(args[0], {}, out) ? -1 : out;
            }
            return 0;
        });
        CHECK(!s.call(4, {}, r) && r == 101 + 24 && seen == "hi/42" && calls == 2);
        CHECK(s.executed() > 10);
    }

    // Memory: bytes and halfwords sign-extended, block copy, initialised data.
    {
        QvmAsm a;
        a.data = {0x80, 0xff, 0x34, 0x12, 1, 2, 3, 4};
        a.bss = 64;
        a.add(kEnter, 8);
        a.add(kConst, 0), a.add(kLoad1), a.add(kSex8);               // -128
        a.add(kConst, 0), a.add(kLoad2), a.add(kSex16), a.add(kAdd); // -128 + -128
        a.add(kConst, 16), a.add(kConst, 4), a.add(kBlockCopy, 4);
        a.add(kConst, 16), a.add(kLoad4), a.add(kAdd); // + 0x04030201
        a.add(kConst, 20), a.add(kConst, 0x55), a.add(kStore1);
        a.add(kConst, 20), a.add(kLoad1), a.add(kAdd); // + 0x55
        a.add(kLeave, 8);
        Qvm m;
        CHECK(!m.load(a.build()));
        CHECK(!m.call(0, {}, r) && r == -256 + 0x04030201 + 0x55);
        CHECK(m.readInt(16) == 0x04030201 && m.memory()[20] == 0x55 && m.readInt(0) == int32_t(0x1234ff80));
    }

    // Floats, unsigned comparison, division edge cases.
    {
        QvmAsm a;
        a.add(kEnter, 8);
        a.add(kConst, Qvm::fromFloat(1.5f)), a.add(kConst, Qvm::fromFloat(2.25f)), a.add(kMulf);
        a.add(kConst, 3), a.add(kCvif), a.add(kAddf), a.add(kNegf), a.add(kCvfi); // -(3.375 + 3) -> -6
        a.add(kConst, -1), a.add(kConst, 1);
        const int b = a.add(kLtu, 0); // 0xffffffff < 1 unsigned: false
        a.add(kConst, 1000), a.add(kAdd);
        a.code[size_t(b)].second = int32_t(a.code.size());
        a.add(kConst, INT32_MIN), a.add(kConst, -1), a.add(kDivi), a.add(kConst, INT32_MIN), a.add(kSub), a.add(kAdd);
        a.add(kConst, -7), a.add(kConst, 2), a.add(kModi), a.add(kAdd);  // -1
        a.add(kConst, -8), a.add(kConst, 1), a.add(kRshi), a.add(kAdd);  // -4
        a.add(kConst, -8), a.add(kConst, 28), a.add(kRshu), a.add(kAdd); // 15
        a.add(kLeave, 8);
        Qvm m;
        CHECK(!m.load(a.build()));
        CHECK(!m.call(0, {}, r) && r == -6 + 1000 + 0 - 1 - 4 + 15);
    }

    // Faults are errors that name the instruction, not crashes.
    auto runs = [&](std::vector<std::pair<uint8_t, int32_t>> code, uint64_t limit = 0) {
        QvmAsm a;
        a.code = std::move(code);
        Qvm m;
        if (m.load(a.build()))
            return std::string("load");
        m.setInstructionLimit(limit);
        Error err = m.call(0, {}, r);
        return err ? err.message : std::string();
    };
    CHECK(runs({{kEnter, 8}, {kConst, -100}, {kLoad4, 0}, {kLeave, 8}}).find("reads outside memory") !=
          std::string::npos);
    CHECK(runs({{kEnter, 8}, {kConst, 1 << 29}, {kConst, 1}, {kStore4, 0}, {kLeave, 8}}).find("writes outside") !=
          std::string::npos);
    CHECK(runs({{kEnter, 8}, {kConst, 1}, {kConst, 0}, {kDivi, 0}, {kLeave, 8}}).find("division by zero") !=
          std::string::npos);
    CHECK(runs({{kEnter, 8}, {kConst, 99}, {kJump, 0}}).find("jumps to 99") != std::string::npos);
    CHECK(runs({{kEnter, 8}, {kConst, 1}, {kJump, 0}}, 1000).find("instruction limit") != std::string::npos);
    CHECK(runs({{kEnter, 0x20000}, {kLeave, 0x20000}}).find("stack overflow") != std::string::npos);
    CHECK(runs({{kEnter, 8}, {kAdd, 0}, {kLeave, 8}}).find("operand stack") != std::string::npos);
    CHECK(runs({{kEnter, 8}, {kConst, 5}, {kCall, 0}, {kLeave, 8}}).find("calls 5") != std::string::npos);
    CHECK(runs({{kEnter, 8}, {kEq, 50}, {kLeave, 8}}) == "load"); // branch target checked on load
    // Damaged files.
    Qvm bad;
    CHECK(bad.load({1, 2, 3}));
    auto file = f.build();
    file[0] = 0;
    CHECK(bad.load(file));
    file = f.build();
    file[32] = 200; // an unknown opcode
    CHECK(bad.load(file));
    file = f.build();
    file[4] = 100; // more instructions than the code holds
    CHECK(bad.load(file));
    CHECK(!bad.load(f.build(0x12721445))); // the second version's magic
}

// A call that would never end fails, whatever fills its time: its own
// instructions, copies, or system calls; and one that fits doesn't.
static void testQvmLimit(const std::filesystem::path &tmp) {
    using namespace qvmop;
    constexpr int32_t kBig = 1 << 20;
    int32_t r = 0;
    // `body` for ever, in a program with 1 MB to fill twice.
    auto endless = [&](const std::vector<std::pair<uint8_t, int32_t>> &body, uint64_t limit, uint64_t &executed) {
        QvmAsm a;
        a.bss = 4 * kBig;
        a.add(kEnter, 32);
        const int start = int(a.code.size());
        a.code.insert(a.code.end(), body.begin(), body.end());
        a.add(kConst, start), a.add(kJump);
        Qvm vm;
        CHECK(!vm.load(a.build()));
        vm.setSystemCall([](Qvm &v, int number, const int32_t *args) {
            int32_t result = 0;
            commonSystemCall(v, number, args, result);
            return result;
        });
        vm.setInstructionLimit(limit);
        const Error err = vm.call(0, {}, r);
        executed = vm.executed();
        return err ? err.message : std::string();
    };
    uint64_t executed = 0;
    CHECK(endless({}, 100'000, executed).find("instruction limit") != std::string::npos && executed == 100'001);
    // 1 MB copied by one instruction, or filled by one system call: far
    // fewer instructions run before it's over.
    CHECK(endless({{kConst, kBig}, {kConst, 0}, {kBlockCopy, kBig}}, 1'000'000, executed).find("instruction limit") !=
          std::string::npos);
    CHECK(executed < 1000);
    CHECK(endless({{kConst, 0},
                   {kArg, 8},
                   {kConst, 0},
                   {kArg, 12},
                   {kConst, kBig},
                   {kArg, 16},
                   {kConst, -1 - 100},
                   {kCall, 0},
                   {kPop, 0}},
                  1'000'000, executed)
              .find("instruction limit") != std::string::npos);
    CHECK(executed < 1000);
    // Files listed or opened over and over: the program does next to
    // nothing, the engine goes through every name, or the whole file.
    {
        SearchSet set;
        std::vector<test::ZipFile> items;
        items.push_back({"big.dat", std::vector<uint8_t>(100'000), {}});
        for (int i = 0; i < 1000; ++i)
            items.push_back({"models/" + std::to_string(i) + ".md3", {}, {}});
        test::writeFile(tmp / "BaseEF" / "pak0.pk3", test::buildZip(items));
        std::vector<std::string> warnings;
        CHECK(!mountGameDir(set, tmp, "BaseEF", 0, warnings));
        VmFiles files(set);
        QvmAsm a;
        a.bss = 1024;
        a.add(kEnter, 32), a.add(kConst, -1), a.add(kCall), a.add(kPop), a.add(kConst, 1), a.add(kJump);
        for (const bool list : {true, false}) {
            Qvm vm;
            CHECK(!vm.load(a.build()));
            vm.writeString(16, "big.dat", 16);
            int calls = 0;
            vm.setSystemCall([&](Qvm &v, int, const int32_t *) {
                ++calls;
                return list ? files.list(v, 0, 0, 64, 64) : files.open(v, 16, 0, 0);
            });
            vm.setInstructionLimit(1'000'000);
            const Error err = vm.call(0, {}, r);
            CHECK(err && err.message.find("instruction limit") != std::string::npos);
            CHECK(calls > 1 && calls < 100);
        }
    }
    // System calls that do little count too (106: a square root).
    CHECK(endless({{kConst, 0}, {kArg, 8}, {kConst, -1 - 106}, {kCall, 0}, {kPop, 0}}, 1'000'000, executed)
              .find("instruction limit") != std::string::npos);
    CHECK(executed < 100'000);

    // Every program has the limit unless told otherwise, each call from
    // the start again; what a system call runs in it counts with it.
    QvmAsm a;
    a.add(kEnter, 16);
    a.add(kLocal, 24), a.add(kLoad4), a.add(kConst, 0);
    const int ne = a.add(kNe, 0);
    a.add(kConst, -1), a.add(kCall), a.add(kLeave, 16); // command 0: system call 0
    a.code[size_t(ne)].second = int32_t(a.code.size());
    const int loop = int(a.code.size());
    a.add(kConst, loop), a.add(kJump); // any other: for ever
    Qvm vm;
    CHECK(vm.instructionLimit() == Qvm::kCallLimit);
    CHECK(!vm.load(a.build()));
    int nested = 0;
    vm.setSystemCall([&](Qvm &v, int, const int32_t *) {
        int32_t ignored = 0;
        nested += v.call(1, {}, ignored) ? 1 : 0;
        return 0;
    });
    vm.setInstructionLimit(10'000);
    CHECK(vm.call(0, {}, r) && nested == 1);
    vm.setSystemCall(nullptr);
    for (int i = 0; i < 100; ++i)
        CHECK(!vm.call(0, {}, r));
}

// A program that does each command's part of `commands`, then gives 0.
static std::vector<uint8_t>
commandProgram(const std::vector<std::pair<int32_t, std::function<void(QvmAsm &)>>> &commands, int32_t memory = 4096) {
    using namespace qvmop;
    constexpr int32_t kFrame = 64;
    QvmAsm a;
    a.bss = memory;
    a.add(kEnter, kFrame);
    for (const auto &[command, part] : commands) {
        a.add(kLocal, kFrame + 8), a.add(kLoad4), a.add(kConst, command);
        const int other = a.add(kNe, 0);
        part(a);
        a.add(kConst, 0), a.add(kLeave, kFrame);
        a.code[size_t(other)].second = int32_t(a.code.size());
    }
    a.add(kConst, 0), a.add(kLeave, kFrame);
    return a.build();
}

// A system call with these arguments, its result dropped; and the same over and over.
static void systemCall(QvmAsm &a, int32_t number, const std::vector<int32_t> &args) {
    using namespace qvmop;
    for (size_t i = 0; i < args.size(); ++i)
        a.add(kConst, args[i]), a.add(kArg, 8 + 4 * int32_t(i));
    a.add(kConst, -1 - number), a.add(kCall), a.add(kPop);
}
static void endlessCalls(QvmAsm &a, int32_t number, const std::vector<int32_t> &args) {
    const int loop = int(a.code.size());
    systemCall(a, number, args);
    a.add(qvmop::kConst, loop), a.add(qvmop::kJump);
}

static void endlessLoop(QvmAsm &a) {
    const int loop = int(a.code.size());
    a.add(qvmop::kConst, loop), a.add(qvmop::kJump);
}

static bool stoppedAtLimit(const Error &err) {
    return err && err.message.find("instruction limit") != std::string::npos;
}

// The programs' hosts keep the limit, and whatever part of the game's code
// never ends stops the level's frame, or the command it was run for, with
// an error, rather than each frame from then on taking as long as the
// limit lets it.
static void testHostsKeepLimit(const std::filesystem::path &tmp) {
    namespace ef = eliteforce;
    constexpr int32_t kAddBot = 99;
    constexpr int32_t kSetup = 200;       // system calls: BotLibSetup
    constexpr int32_t kAllocate = 34;     // BotAllocateClient
    constexpr int32_t kUserCommand = 211; // BotUserCommand
    constexpr int32_t kCommand = 407;     // EA_Command
    constexpr int32_t kSendConsoleCommand = 14;
    constexpr int32_t kLocateGameData = 15;
    constexpr int32_t kSendServerCommand = 17;
    constexpr int32_t kLinkEntity = 30;
    constexpr int32_t kCommandText = 64;
    using Commands = std::vector<std::pair<int32_t, std::function<void(QvmAsm &)>>>;
    auto addBot = [&](QvmAsm &a) { systemCall(a, kSetup, {}), systemCall(a, kAllocate, {}); };
    auto queueCommand = [&](QvmAsm &a) { systemCall(a, kSendConsoleCommand, {0, kCommandText}); };

    SearchSet set;
    CvarStore cvars;
    std::unique_ptr<ef::GameHost> game;
    // A level started with this game code, the limit then lowered.
    auto start = [&](const Commands &commands) {
        game.reset();
        set = SearchSet{};
        std::filesystem::remove_all(tmp);
        test::writeFile(tmp / "BaseEF" / "pak0.pk3", test::buildZip({{"vm/qagame.qvm", commandProgram(commands), {}}}));
        std::vector<std::string> warnings;
        CHECK(!mountGameDir(set, tmp, "BaseEF", 0, warnings));
        game = std::make_unique<ef::GameHost>(set, cvars);
        CHECK(!game->load() && !game->startLevel("borg2", collisionMap()));
        game->vm().setInstructionLimit(100'000);
        game->vm().writeString(kCommandText, "nothing much", 64);
    };

    start({{ef::GameHost::kBotAiStartFrame, endlessLoop}, {kAddBot, addBot}});
    CHECK(!game->runFrame()); // no bots yet
    int32_t ignored = 0;
    CHECK(!game->call(kAddBot, {}, ignored) && stoppedAtLimit(game->runFrame()));

    // A console command, typed at the server or queued by the game itself.
    start({{ef::GameHost::kConsoleCommand, endlessLoop}});
    CHECK(!game->runFrame() && stoppedAtLimit(game->serverCommand("nothing much")));
    start({{ef::GameHost::kRunFrame,
            [&](QvmAsm &a) {
                // Once the level has settled.
                a.add(qvmop::kLocal, 64 + 12), a.add(qvmop::kLoad4), a.add(qvmop::kConst, 1000);
                const int late = a.add(qvmop::kGei, 0);
                a.add(qvmop::kConst, 0), a.add(qvmop::kLeave, 64);
                a.code[size_t(late)].second = int32_t(a.code.size());
                queueCommand(a);
            }},
           {ef::GameHost::kConsoleCommand, endlessLoop}});
    Error err;
    for (int i = 0; i < 100 && !err; ++i)
        err = game->runFrame();
    CHECK(stoppedAtLimit(err) && game->consoleCommands().empty());

    // The engine's own commands that run the game's code.
    start({{ef::GameHost::kShutdown, endlessLoop}});
    CHECK(stoppedAtLimit(game->serverCommand("map_restart 0")));
    start({{ef::GameHost::kClientDisconnect, endlessLoop}, {kAddBot, addBot}});
    CHECK(!game->call(kAddBot, {}, ignored) && stoppedAtLimit(game->serverCommand("clientkick 0")));

    // Whatever else is wrong with what a bot has the game do for it stops it as well.
    const auto fault = [](QvmAsm &a) { a.add(qvmop::kConst, 1 << 20), a.add(qvmop::kJump); };
    start({{ef::GameHost::kBotAiStartFrame, [&](QvmAsm &a) { systemCall(a, kUserCommand, {0, kCommandText}); }},
           {ef::GameHost::kClientThink, fault},
           {kAddBot, addBot}});
    CHECK(!game->call(kAddBot, {}, ignored) && bool(game->runFrame()));
    start({{ef::GameHost::kBotAiStartFrame, [&](QvmAsm &a) { systemCall(a, kCommand, {0, kCommandText}); }},
           {ef::GameHost::kClientCommand, fault},
           {kAddBot, addBot}});
    CHECK(!game->call(kAddBot, {}, ignored) && bool(game->runFrame()));

    // What the engine keeps for the program counts by its size: sent to
    // the players over and over, a long command stops it sooner than a
    // short one, and neither has taken more than a 16th of the limit in
    // bytes.
    constexpr uint64_t kLimit = 10'000'000;
    size_t queued[2] = {};
    for (const size_t length : {1, 1000}) {
        start({{ef::GameHost::kConsoleCommand,
                [&](QvmAsm &a) { endlessCalls(a, kSendServerCommand, {-1, kCommandText}); }}});
        game->vm().writeString(kCommandText, std::string(length, 'a'), 1024);
        game->vm().setInstructionLimit(kLimit);
        CHECK(stoppedAtLimit(game->serverCommand("nothing much")));
        const size_t n = game->serverCommands().size();
        CHECK(n > 100 && n * (length + sizeof(std::string)) < kLimit / 16);
        queued[length > 1] = n;
    }
    CHECK(queued[1] * 8 < queued[0]);

    // Only so many of its console commands wait to be run, whether it
    // queues them over and over or a variable's text runs itself.
    const auto waiting = [&] {
        size_t characters = 0;
        for (const std::string &c : game->consoleCommands())
            characters += c.size();
        return characters;
    };
    start(
        {{ef::GameHost::kConsoleCommand, [&](QvmAsm &a) { endlessCalls(a, kSendConsoleCommand, {0, kCommandText}); }}});
    game->vm().setInstructionLimit(kLimit);
    CHECK(stoppedAtLimit(game->serverCommand("nothing much")) && waiting() > 1000 && waiting() <= 16384);
    start({});
    std::string itself = "vstr itself";
    for (int i = 0; i < 100; ++i)
        itself += ";vstr itself";
    cvars.set("itself", itself);
    CHECK(!game->serverCommand("vstr itself"));
    for (int i = 0; i < 3; ++i)
        CHECK(!game->runFrame() && waiting() > 1000 && waiting() <= 16384);
    // A map cycle, the next map's command unquoted as players write it.
    start({});
    cvars.set("d1", "map borg2 ; set nextmap vstr d2");
    CHECK(!game->serverCommand("vstr d1") && !game->runFrame());
    CHECK(game->takeRequestedMap() == "borg2" && cvars.string("nextmap") == "vstr d2");
    // A level that restarts itself as it starts does so once a frame.
    start({{ef::GameHost::kInit, [&](QvmAsm &a) {
                const std::string text = "map_restart 0";
                for (size_t c = 0; c < text.size(); ++c)
                    a.add(qvmop::kConst, kCommandText + int32_t(c)), a.add(qvmop::kConst, text[c]),
                        a.add(qvmop::kStore1);
                queueCommand(a);
            }}});
    const int restarts = game->restarts();
    CHECK(!game->runFrame() && game->restarts() == restarts + 1 && !game->consoleCommands().empty());

    // Entities and clients the original has no room for are ignored.
    start({{ef::GameHost::kConsoleCommand, [&](QvmAsm &a) {
                systemCall(a, kLocateGameData, {0, 1 << 20, 4, 0, 0});
                systemCall(a, kLinkEntity, {4 * 1023});
                systemCall(a, kLinkEntity, {4 * 1024});
            }}});
    CHECK(!game->serverCommand("nothing much") && game->linked() == std::set<int32_t>{1023});

    ef::CgameHost cgame(set, cvars);
    ef::UiHost ui(set, cvars);
    CHECK(ef::GameHost(set, cvars).vm().instructionLimit() == Qvm::kCallLimit &&
          cgame.vm().instructionLimit() == Qvm::kCallLimit && ui.vm().instructionLimit() == Qvm::kCallLimit);
    std::filesystem::remove_all(tmp);
}

// The client game's and the menus' pictures and entities count as what's kept too.
static void testDrawnCountsTowardsLimit(const std::filesystem::path &tmp) {
    namespace ef = eliteforce;
    constexpr int32_t kDraw = 98;
    constexpr int32_t kGetServerCommand = 53;
    constexpr int32_t kArgv = 8;
    constexpr uint64_t kLimit = 10'000'000;
    struct Kept {
        int32_t systemCall;
        std::vector<int32_t> args;
        size_t bytes; // of each, at the least
    };
    auto stops = [&](ef::CgameHost &cgame, const Kept &kept) {
        Qvm &vm = cgame.vm();
        CHECK(!vm.load(commandProgram({{kDraw, [&](QvmAsm &a) { endlessCalls(a, kept.systemCall, kept.args); }}})));
        vm.setInstructionLimit(kLimit);
        int32_t ignored = 0;
        CHECK(stoppedAtLimit(vm.call(kDraw, {}, ignored)));
        const size_t n = cgame.pictures().size() + cgame.scene().entities.size() + cgame.scene().polys.size() +
                         cgame.scene().lights.size() + cgame.scene().views.size();
        CHECK(n > 100 && n * kept.bytes < kLimit / 16);
    };
    std::filesystem::remove_all(tmp);
    test::writeFile(tmp / "BaseEF" / "pak0.pk3", test::buildZip({{"vm/cgame.qvm", commandProgram({}), {}}}));
    SearchSet set;
    std::vector<std::string> warnings;
    CHECK(!mountGameDir(set, tmp, "BaseEF", 0, warnings));
    const Kept cases[] = {
        {46, {0, 0, 0, 0, 0, 0, 0, 0, 1}, sizeof(Picture)}, // R_DrawStretchPic
        {41, {64}, sizeof(SceneEntity) + kRefEntityKept},   // R_AddRefEntityToScene
        {42, {1, 4, 64}, sizeof(Scene::Poly) + 4 * 24},     // R_AddPolyToScene
        {43, {64, 0, 0, 0, 0}, sizeof(Scene::Light)},       // R_AddLightToScene
        {44, {64}, sizeof(View) + kRefdefSize},             // R_RenderScene
    };
    for (const Kept &kept : cases) {
        CvarStore cvars;
        ef::CgameHost cgame(set, cvars);
        CHECK(!cgame.load());
        stops(cgame, kept);
    }

    // A configstring the server sends in endless pieces is cut short.
    CvarStore cvars;
    ef::CgameHost cgame(set, cvars);
    CHECK(!cgame.load());
    ef::ServerCommands commands;
    commands.push("bcs1 5 " + std::string(1000, 'a'));
    commands.push("bcs2 5 b");
    cgame.setServerCommands(commands);
    CHECK(!cgame.vm().load(commandProgram({{kDraw,
                                            [](QvmAsm &a) {
                                                for (int i = 0; i < 100; ++i)
                                                    systemCall(a, kGetServerCommand, {1});
                                                systemCall(a, kGetServerCommand, {2});
                                                systemCall(a, kArgv, {2, 64, 100'000});
                                            }}},
                                          1 << 18)));
    int32_t ignored = 0;
    CHECK(!cgame.vm().call(kDraw, {}, ignored));
    CHECK(cgame.vm().string(64, 100'000) == std::string(ef::kMaxBigString, 'a'));
    std::filesystem::remove_all(tmp);
}

// tests/engines/idtech3/data/qvm/test_vm.c compiled by the Quake III compiler: every case
// must give what the same program gives compiled natively.
static void testCompiledQvm() {
    Qvm vm;
    Error err = vm.load(std::vector<uint8_t>(std::begin(kTestVmQvm), std::end(kTestVmQvm)));
    CHECK(!err);
    if (err)
        return;
    std::string printed;
    vm.setSystemCall([&](Qvm &v, int number, const int32_t *args) -> int32_t {
        switch (number) {
        case 0:
            printed = v.string(args[0]);
            return int32_t(printed.size()) * 3;
        case 1:
            return args[0] * 2 + args[1];
        case 2: {
            int32_t out = 0;
            return v.call(args[0], {args[1]}, out) ? -999 : out;
        }
        case 3:
            return Qvm::fromFloat(Qvm::asFloat(args[0]) / 2.0f);
        default:
            return 0;
        }
    });
    for (const QvmCase &c : kQvmCases) {
        int32_t r = 0;
        err = vm.call(c.command, {c.arg0, c.arg1, 6, 0, 0, 0, 0, 0, 0, 0, 0, 100}, r);
        if (err || r != c.expected)
            std::fprintf(stderr, "case %d(%d, %d): got %d, expected %d %s\n", c.command, c.arg0, c.arg1, r, c.expected,
                         err ? err.message.c_str() : "");
        CHECK(!err && r == c.expected);
    }
    // Case 7 builds a string and prints it.
    int32_t r = 0;
    CHECK(!vm.call(7, {42, -17}, r) && printed == "value 42 and -17");
}

static void testCvars() {
    CvarStore cvars;
    const CvarStore::Cvar &a = cvars.create("Sensitivity", "5.5", CvarStore::kArchive);
    CHECK(a.handle == 1 && a.modificationCount == 1);
    CHECK(cvars.value("sensitivity") == 5.5f && cvars.integer("SENSITIVITY") == 5);
    cvars.create("sensitivity", "1", CvarStore::kCheat); // exists: keeps its value, gains the flag
    CHECK(cvars.string("sensitivity") == "5.5" &&
          cvars.find("sensitivity")->flags == (CvarStore::kArchive | CvarStore::kCheat));
    cvars.set("sensitivity", "3");
    CHECK(cvars.find("sensitivity")->modificationCount == 2);
    cvars.set("sensitivity", "3"); // unchanged: not counted
    CHECK(cvars.find("sensitivity")->modificationCount == 2);
    cvars.create("version", "1.0", CvarStore::kReadOnly);
    cvars.set("version", "2.0");
    CHECK(cvars.string("version") == "1.0");
    cvars.set("version", "2.0", true);
    CHECK(cvars.string("version") == "2.0");
    // A Latch variable (g_gametype, the Holomatch modes) keeps its value
    // until a level starts; forcing sets it at once; setting it back
    // forgets the wait.
    CvarStore latch;
    latch.create("g_pModAssimilation", "0", CvarStore::kServerInfo | CvarStore::kLatch);
    latch.set("g_pModAssimilation", "1");
    CHECK(latch.integer("g_pModAssimilation") == 0 && latch.hasLatched("g_pModAssimilation") &&
          latch.pending("g_pModAssimilation") == "1");
    latch.applyLatched();
    CHECK(latch.integer("g_pModAssimilation") == 1 && !latch.hasLatched("g_pModAssimilation"));
    latch.set("g_pModAssimilation", "0");
    latch.set("g_pModAssimilation", "1");
    CHECK(!latch.hasLatched("g_pModAssimilation"));
    latch.set("g_pModAssimilation", "0", true);
    CHECK(latch.integer("g_pModAssimilation") == 0 && !latch.hasLatched("g_pModAssimilation"));
    cvars.set("made_up", "x"); // created by the user, then claimed by the code with its default
    CHECK(cvars.find("made_up")->flags == CvarStore::kUserCreated);
    cvars.create("made_up", "y", 0);
    CHECK(cvars.find("made_up")->flags == 0 && cvars.find("made_up")->defaultValue == "y" &&
          cvars.string("made_up") == "x");
    CHECK(cvars.byHandle(2)->name == "version" && !cvars.byHandle(0) && !cvars.byHandle(4));
}

// The tables switch statements jump through are found and kept from
// writes: a system call writing over one stops the run, named.
static void testJumpTableGuard() {
    Qvm vm;
    CHECK(!vm.load(std::vector<uint8_t>(std::begin(kFakeUiQvm), std::end(kFakeUiQvm))));
    CHECK(!vm.protectedRanges().empty());
    if (vm.protectedRanges().empty())
        return;
    // vmMain's (commands 0..33) and test command 32's (cases 100..107):
    // exactly their entries, nothing before them.
    // (They may sit side by side, as one range.)
    size_t bytes = 0;
    for (const auto &[first, end] : vm.protectedRanges())
        bytes += end - first;
    CHECK(bytes == 4 * (34 + 8));
    const auto table = vm.protectedRanges().front();
    vm.setSystemCall([&](Qvm &v, int number, const int32_t *) -> int32_t {
        if (number == 1) // Print, during Init
            v.writeString(int32_t(table.first), "-75", 4);
        return 0;
    });
    int32_t r = 0;
    const Error err = vm.call(1, {}, r);
    CHECK(err && err.message.find("system call 1") != std::string::npos &&
          err.message.find("jump table") != std::string::npos);
    CHECK(vm.readInt(int32_t(table.first)) >= 0 && vm.readInt(int32_t(table.first)) < int32_t(vm.code().size()));
    vm.setSystemCall(nullptr);
    CHECK(!vm.call(0, {}, r) && r == 4); // the table intact, it still works
    const int expected[8] = {1, 7, 3, 9, 2, 8, 4, 6};
    for (int i = 0; i < 8; ++i)
        CHECK(!vm.call(32, {100 + i}, r) && r == expected[i]);
    CHECK(!vm.call(32, {99}, r) && r == 0);
}

static const reluva::test::Suite kSuite(
    "idtech3.unit.qvm",
    {
        {"qvm", [](const std::filesystem::path &) { testQvm(); }},
        {"limit", [](const std::filesystem::path &tmp) { testQvmLimit(tmp); }},
        {"hosts keep the limit", [](const std::filesystem::path &tmp) { testHostsKeepLimit(tmp); }},
        {"drawn counts towards the limit", [](const std::filesystem::path &tmp) { testDrawnCountsTowardsLimit(tmp); }},
        {"compiled qvm", [](const std::filesystem::path &) { testCompiledQvm(); }},
        {"jump table guard", [](const std::filesystem::path &) { testJumpTableGuard(); }},
        {"cvars", [](const std::filesystem::path &) { testCvars(); }},
    });
