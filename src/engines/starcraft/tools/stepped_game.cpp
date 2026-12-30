// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starcraft/tools/stepped_game.h"

#include "common/fs.h"
#include "engines/starcraft/folders.h"
#include "engines/starcraft/host/game_process.h"

#include <algorithm>
#include <chrono>
#include <deque>
#include <utility>

namespace reluva::starcraft {

namespace {

// The processor's speed, 100 MHz: the game asks for a Pentium of 90.
constexpr uint64_t kInstructionsPerMs = 100000;
constexpr uint32_t kPressMs = 80;

// A map every release has, for a network game; not the player's others.
constexpr const char *kMap = "maps/(2)Challenger.scm";

/** A link to a file, or a copy where the disk doesn't have links. */
void link(const std::filesystem::path &file, const std::filesystem::path &folder) {
    std::filesystem::create_directories(folder);
    std::error_code ec;
    std::filesystem::create_hard_link(std::filesystem::canonical(file), folder / file.filename(), ec);
    if (ec)
        std::filesystem::copy_file(file, folder / file.filename());
}

/** What the game needs of an install, in a folder of the test's. */
void linkInstall(const std::filesystem::path &install, const std::filesystem::path &to) {
    for (const auto &entry : std::filesystem::directory_iterator(install))
        if (entry.is_regular_file())
            link(entry.path(), to);
    if (const auto map = fs::findFile(install, kMap))
        link(*map, to / "maps");
}

} // namespace

SteppedGame::SteppedGame(const std::filesystem::path &install, const std::filesystem::path &folder,
                         const std::map<std::string, std::string> &settings, const Network &network) {
    linkInstall(install, folder / "install");
    _player = std::make_unique<Player>(folder / "install", findCds(install, {}), folder / "save", nullptr, network);
    _controls = std::make_unique<Controls>(settings, [this](const Event &ev) { _player->input(ev); });
    _player->setSetup([this](GameProcess &game) {
        _game = &game;
        x86::Win32Process &process = game.process();
        process.milliseconds = [this] { return uint32_t(now()); };
        // Joining a network game it draws nothing, and waits for the other.
        process.idleTick = [this] {
            ++_idle;
            hold();
        };
        process.fixedDate = x86::Win32Process::kTestDate;
        // Before the player's own, which take the input given while it was held.
        game.directX().presented = [this, own = game.directX().presented](const x86::DirectX::Frame &shown) {
            _pixels = shown.pixels;
            _width = shown.width;
            _height = shown.height;
            hold();
            own(shown);
        };
        process.idle = [this, own = process.idle] {
            hold();
            own();
        };
    });
    _player->start();
    waitUntilHeld();
}

SteppedGame::~SteppedGame() {
    {
        const std::lock_guard lock(_mutex);
        _leaving = true;
        _held = false;
    }
    _changed.notify_all();
    _player.reset();
}

uint64_t SteppedGame::now() const {
    return _game->cpu().executed() / kInstructionsPerMs + _idle;
}

void SteppedGame::hold() {
    if (now() < _until)
        return;
    std::unique_lock lock(_mutex);
    if (_leaving)
        return;
    _held = true;
    _changed.notify_all();
    _changed.wait(lock, [this] { return !_held; });
}

bool SteppedGame::waitUntilHeld() {
    std::unique_lock lock(_mutex);
    // A game that ends says so to its player alone, so that's looked at now and then.
    while (!_changed.wait_for(lock, std::chrono::milliseconds(20), [this] { return _held; }))
        if (_player->finished(_error)) {
            _ended = true;
            return false;
        }
    return true;
}

bool SteppedGame::run(uint32_t ms) {
    if (_ended)
        return false;
    _until = now() + ms;
    {
        const std::lock_guard lock(_mutex);
        _held = false;
    }
    _changed.notify_all();
    if (!waitUntilHeld())
        return false;
    _controls->update(now(), {}, takesCommands(), _width, _height);
    return true;
}

void SteppedGame::event(EventType type, uint32_t key, int x, int y) {
    Event ev;
    ev.type = type;
    ev.key = key;
    ev.button = MouseButton::kLeft;
    ev.mouseX = x;
    ev.mouseY = y;
    _controls->event(ev);
}

void SteppedGame::key(uint32_t key, uint32_t held) {
    if (held)
        event(EventType::kKeyDown, held);
    event(EventType::kKeyDown, key);
    run(kPressMs);
    event(EventType::kKeyUp, key);
    if (held)
        event(EventType::kKeyUp, held);
    run(kPressMs);
}

void SteppedGame::type(const std::string &text) {
    for (const char c : text)
        key(uint8_t(c));
}

void SteppedGame::click(int x, int y) {
    event(EventType::kMouseMove, 0, x, y);
    run(kPressMs);
    event(EventType::kMouseDown, 0, x, y);
    run(kPressMs);
    event(EventType::kMouseUp, 0, x, y);
    run(kPressMs);
}

bool SteppedGame::takesCommands() const {
    return !_ended && _game->takesCommands();
}

/** One game's sockets: datagrams alone. */
class Wire::End : public net::Sockets {
public:
    End(Wire &wire, uint32_t address) : _wire(wire), _address(address) {}

    int open(Type type) override {
        if (type != kDatagram)
            return -1;
        _sockets[_next];
        return _next++;
    }
    void close(int s) override { _sockets.erase(s); }
    Result bind(int s, const net::Address &at) override {
        const auto it = _sockets.find(s);
        if (it == _sockets.end())
            return kInvalid;
        it->second.port = at.port;
        return kOk;
    }
    Result listen(int, int) override { return kInvalid; }
    Result accept(int, int &, net::Address &) override { return kInvalid; }
    Result connect(int, const net::Address &) override { return kInvalid; }
    Result send(int, const uint8_t *, size_t, size_t &) override { return kInvalid; }
    Result receive(int, uint8_t *, size_t, size_t &, bool) override { return kInvalid; }
    Result sendTo(int s, const net::Address &to, const uint8_t *data, size_t size) override {
        const auto it = _sockets.find(s);
        if (it == _sockets.end())
            return kInvalid;
        if (_wire.cut)
            return kOk;
        const net::Address from{_address, it->second.port};
        for (const auto &weak : _wire._ends)
            if (const auto end = weak.lock(); end && (to.ip == end->_address || to.ip == 0xffffffff))
                for (auto &[number, socket] : end->_sockets)
                    if (socket.port == to.port)
                        socket.arrived.emplace_back(from, std::vector<uint8_t>(data, data + size));
        return kOk;
    }
    Result receiveFrom(int s, uint8_t *data, size_t size, size_t &done, net::Address &from, bool peek) override {
        const auto it = _sockets.find(s);
        if (it == _sockets.end())
            return kInvalid;
        auto &arrived = it->second.arrived;
        if (arrived.empty())
            return kWouldBlock;
        from = arrived.front().first;
        done = std::min(size, arrived.front().second.size());
        std::copy_n(arrived.front().second.begin(), done, data);
        if (!peek)
            arrived.pop_front();
        return kOk;
    }
    Result setOption(int, Option, int) override { return kOk; }
    Result shutdown(int, int) override { return kOk; }
    Result localAddress(int s, net::Address &out) override {
        const auto it = _sockets.find(s);
        if (it == _sockets.end())
            return kInvalid;
        out = {_address, it->second.port};
        return kOk;
    }
    Result peerAddress(int, net::Address &) override { return kNotConnected; }
    Result pending(int s, uint32_t &bytes) override {
        const auto it = _sockets.find(s);
        if (it == _sockets.end())
            return kInvalid;
        bytes = it->second.arrived.empty() ? 0 : uint32_t(it->second.arrived.front().second.size());
        return kOk;
    }
    Ready ready(int s, int) override {
        Ready found;
        const auto it = _sockets.find(s);
        found.write = it != _sockets.end();
        found.read = found.write && !it->second.arrived.empty();
        return found;
    }
    std::string hostName() override { return "test"; }
    bool resolve(const std::string &, uint32_t &) override { return false; }

private:
    struct Socket {
        uint16_t port = 0;
        std::deque<std::pair<net::Address, std::vector<uint8_t>>> arrived;
    };

    Wire &_wire;
    uint32_t _address;
    std::map<int, Socket> _sockets;
    int _next = 1;
};

std::shared_ptr<net::Sockets> Wire::connect(uint32_t address) {
    auto end = std::make_shared<End>(*this, address);
    _ends.push_back(end);
    return end;
}

} // namespace reluva::starcraft
