// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool hasbroclassic together: two copies of the game at one table,
// joined by a network in memory, each on its own thread and a fixed clock.

#include "common/net.h"
#include "devtools/tool.h"
#include "emulation/x86/dplay.h"
#include "engines/hasbroclassic/host/game_process.h"
#include "engines/hasbroclassic/host/player.h"
#include "engines/hasbroclassic/tools/script.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::hasbroclassic;

constexpr uint64_t kInstructionsPerMs = 25000;
constexpr uint32_t kWaitMs = 5; // one wait of DirectPlay's for an answer

/**
 * Lets one of two games' threads run at a time, the one whose program's
 * clock is behind: what each has received by any moment is then the same
 * in every run.
 */
class Turns {
public:
    /** Waits for `side`'s first turn. */
    void begin(size_t side) {
        std::unique_lock<std::mutex> lock(_mutex);
        _changed.wait(lock, [&] { return _running == side; });
    }
    /** `side`'s clock has come to `ms`: the other runs until it's there too. */
    void at(size_t side, uint64_t ms) {
        std::unique_lock<std::mutex> lock(_mutex);
        _ms[side] = std::max(_ms[side], ms);
        const size_t other = 1 - side;
        if (_left[other] || _ms[other] > _ms[side])
            return;
        _running = other;
        _changed.notify_all();
        _changed.wait(lock, [&] { return _running == side; });
    }
    /** `side`'s thread has ended. */
    void leave(size_t side) {
        std::lock_guard<std::mutex> lock(_mutex);
        _left[side] = true;
        _running = 1 - side;
        _changed.notify_all();
    }

private:
    std::mutex _mutex;
    std::condition_variable _changed;
    size_t _running = 0;
    std::array<uint64_t, 2> _ms{};
    std::array<bool, 2> _left{};
};

constexpr uint32_t kFirstAddress = 0x0a000001; // 10.0.0.1

// A machine with a name and an address, which is all the program asks
// Windows Sockets for: without one, its TCP/IP page won't be left.
class Machine : public net::Sockets {
public:
    explicit Machine(uint32_t ip) : _ip(ip) {}
    int open(Type) override { return -1; }
    void close(int) override {}
    Result bind(int, const net::Address &) override { return kInvalid; }
    Result listen(int, int) override { return kInvalid; }
    Result accept(int, int &, net::Address &) override { return kInvalid; }
    Result connect(int, const net::Address &) override { return kInvalid; }
    Result send(int, const uint8_t *, size_t, size_t &) override { return kInvalid; }
    Result receive(int, uint8_t *, size_t, size_t &, bool) override { return kInvalid; }
    Result sendTo(int, const net::Address &, const uint8_t *, size_t) override { return kInvalid; }
    Result receiveFrom(int, uint8_t *, size_t, size_t &, net::Address &, bool) override { return kInvalid; }
    Result setOption(int, Option, int) override { return kInvalid; }
    Result shutdown(int, int) override { return kInvalid; }
    Result localAddress(int, net::Address &) override { return kInvalid; }
    Result peerAddress(int, net::Address &) override { return kInvalid; }
    Result pending(int, uint32_t &) override { return kInvalid; }
    Ready ready(int, int) override { return {}; }
    std::string hostName() override { return "player"; }
    bool resolve(const std::string &name, uint32_t &ip) override {
        ip = _ip;
        return name == hostName();
    }

private:
    uint32_t _ip;
};

struct Side {
    const char *name = "";
    Script script;
    std::unique_ptr<Player> player;
    uint32_t ms = 0;       // the program's, at its last turn
    uint64_t waitedMs = 0; // in DirectPlay's waits, which the program's clock stands still for
};

void setUp(Side &side, size_t index, Turns &turns, const std::shared_ptr<net::LoopbackNetwork> &network) {
    Player &player = *side.player;
    side.script.setUp(player);
    player.setFixedClock(kInstructionsPerMs);
    x86::DirectPlay::Network sessions;
    sessions.open = [network](uint16_t port) { return network->open(port); };
    sessions.search = {net::Address::broadcast(x86::kDirectPlayPort)};
    player.setNetwork(std::move(sessions), std::make_shared<Machine>(kFirstAddress + uint32_t(index)));
    player.setSetup([&side, index, &turns](GameProcess &game) {
        game.directPlay().log = [&side](const std::string &line) { std::printf("%s: %s\n", side.name, line.c_str()); };
        const auto clock = [&side, &game] { return uint64_t(game.process().milliseconds()) + side.waitedMs; };
        game.directPlay().clock = clock;
        game.directPlay().waiting = [&side, index, &turns, clock] {
            side.waitedMs += kWaitMs;
            turns.at(index, clock());
        };
        turns.begin(index);
    });
    player.setOnTurn([&side, index, &turns](uint32_t ms, const std::vector<uint32_t> &picture) {
        side.ms = ms;
        side.script.turn(*side.player, ms / 1000.0, picture);
        if (ms / 1000.0 >= side.script.seconds) {
            side.script.end(picture);
            return false;
        }
        turns.at(index, ms + side.waitedMs);
        return true;
    });
}

int cmdTogether(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr,
                     "usage: reluva-tool hasbroclassic together <game folder> ... (reluva-tool help hasbroclassic)\n");
        return 2;
    }
    std::array<Side, 2> sides;
    sides[0].name = "first";
    sides[1].name = "second";
    size_t reading = 0;
    std::string error;
    const std::vector<std::string> args(argv, argv + argc);
    for (size_t a = 3; a < args.size(); ++a) {
        if (args[a] == "--" && reading == 0) {
            reading = 1;
        } else if (!sides[reading].script.parse(args, a, error)) {
            std::fprintf(stderr, "%s\n", error.c_str());
            return 2;
        }
    }
    for (Side &side : sides)
        if (!side.script.ready(error)) {
            std::fprintf(stderr, "the %s: %s\n", side.name, error.c_str());
            return 2;
        }
    const std::shared_ptr<net::LoopbackNetwork> network = net::LoopbackNetwork::create();
    Turns turns;
    for (size_t i = 0; i < sides.size(); ++i) {
        sides[i].player = std::make_unique<Player>(args[2], sides[i].script.saveDir);
        setUp(sides[i], i, turns, network);
    }
    for (Side &side : sides)
        side.player->start();
    bool failed = false;
    while (sides[0].player || sides[1].player) {
        for (size_t i = 0; i < sides.size(); ++i) {
            bool ended = false;
            Side &side = sides[i];
            if (!side.player || !side.player->finished(ended, error))
                continue;
            // Gone, with its sockets, before the other goes on.
            side.player.reset();
            std::printf("%s: %s after %.1f s%s%s\n", side.name,
                        ended ? "the game exited" : (error.empty() ? "stopped" : "the game failed"), side.ms / 1000.0,
                        error.empty() ? "" : ": ", error.c_str());
            failed = failed || !error.empty();
            turns.leave(i);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return failed ? 1 : 0;
}

const reluva::tool::Commands kCommands(
    "hasbroclassic",
    {
        {"together", "<game folder> <one's options> -- <the other's options>",
         "play two copies of the game over a network in memory, each with a save folder of its own and play's options "
         "for input, pictures and its end; both are on a fixed clock, so a run repeats exactly",
         cmdTogether},
    });

} // namespace
