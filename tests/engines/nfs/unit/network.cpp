// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The players' files compared beside the game's own network messages
// (host/content_exchange.*), between copies on a loopback network.

#include "engines/nfs/host/content_exchange.h"
#include "engines/nfs/host/game_host.h"
#include "backends/networking/sockets/socket_net.h"

#include "tests/support/test.h"

#include <algorithm>
#include <chrono>
#include <future>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace reluva;
using namespace reluva::nfs;

namespace {

using Files = ContentExchange::Files;

// A loopback network, where every socket is 127.0.0.1 and told apart by its
// port, as machines of their own: each socket has an address, and those
// `reachable` take datagrams at ContentExchange::kPort. One that isn't
// stands behind a router: it's reached only at the port it sent from.
struct Machines {
    std::shared_ptr<net::LoopbackNetwork> network = net::LoopbackNetwork::create();
    std::map<uint16_t, uint32_t> ipOfPort;
    std::map<uint32_t, uint16_t> reachable;

    class Socket : public net::UdpSocket {
    public:
        Socket(Machines &machines, std::unique_ptr<net::UdpSocket> inner) : _m(machines), _inner(std::move(inner)) {}
        uint16_t port() const override { return _inner->port(); }
        bool send(const net::Address &to, const std::vector<uint8_t> &data) override {
            ++sent;
            if (to.port != ContentExchange::kPort)
                return _inner->send({0x7f000001, to.port}, data);
            const auto it = _m.reachable.find(to.ip);
            return it == _m.reachable.end() || _inner->send({0x7f000001, it->second}, data); // lost
        }
        bool receive(net::Address &from, std::vector<uint8_t> &data) override {
            if (!_inner->receive(from, data))
                return false;
            const uint32_t ip = _m.ipOfPort[from.port];
            from = {ip, _m.reachable.contains(ip) ? ContentExchange::kPort : from.port};
            return true;
        }
        int sent = 0;

    private:
        Machines &_m;
        std::unique_ptr<net::UdpSocket> _inner;
    };

    // A machine at `ip`; reached at the exchange's port unless `behindRouter`.
    std::unique_ptr<Socket> machine(uint32_t ip, bool behindRouter = false) {
        auto inner = network->open(0);
        ipOfPort[inner->port()] = ip;
        if (!behindRouter)
            reachable[ip] = inner->port();
        return std::make_unique<Socket>(*this, std::move(inner));
    }
};

constexpr uint32_t kA = 0x0a000001; // 10.0.0.1
constexpr uint32_t kB = 0x0a000002;
constexpr uint32_t kC = 0x0a000003;

std::function<std::string()> playing(const std::string &print) {
    return [print] { return print; };
}

// Updates each as many times, a second apart from `ms` on, so each greets
// and answers what came.
void run(const std::vector<ContentExchange *> &exchanges, uint64_t &ms, int rounds = 4) {
    for (int i = 0; i < rounds; ++i, ms += 1000)
        for (ContentExchange *e : exchanges)
            e->update(ms);
}

// Until its fingerprint's thread is done, as a copy's would be by the time
// a player joins it.
template<typename... Exchanges>
void ready(Exchanges &...exchanges) {
    for (ContentExchange *e : {&exchanges...})
        for (int i = 0; i < 100000 && !e->ready(); ++i)
            std::this_thread::yield();
}

void testDatagram(const std::filesystem::path &) {
    uint8_t kind = 0;
    std::string print;
    const auto greeting = ContentExchange::encode(1, "abc");
    CHECK(greeting == std::vector<uint8_t>({'R', 'L', 'V', 'F', 1, 1, 3, 'a', 'b', 'c'}));
    CHECK(ContentExchange::decode(greeting, kind, print) && kind == 1 && print == "abc");
    CHECK(ContentExchange::decode(ContentExchange::encode(2, ""), kind, print) && kind == 2 && print.empty());
    // Not the exchange's: another tag, version, kind or length.
    for (size_t at : {0u, 4u, 5u, 6u}) {
        auto changed = greeting;
        changed[at] = at == 6 ? 4 : 9;
        CHECK(!ContentExchange::decode(changed, kind, print));
    }
    CHECK(!ContentExchange::decode({'R', 'L', 'V', 'F', 1, 1}, kind, print));
    auto longer = greeting;
    longer.push_back('d');
    CHECK(!ContentExchange::decode(longer, kind, print));
}

void testSameFiles(const std::filesystem::path &) {
    Machines m;
    ContentExchange a(m.machine(kA), playing("same"), true);
    ContentExchange b(m.machine(kB), playing("same"), true);
    ready(a, b);
    a.meet(kB); // a joined b's game
    uint64_t ms = 0;
    run({&a, &b}, ms);
    CHECK(a.files(kB) == Files::kSame && b.files(kA) == Files::kSame);
    CHECK(!a.cut(kB) && !b.cut(kA));
    CHECK(a.takeNotices().empty() && b.takeNotices().empty());
    CHECK(a.files(kC) == Files::kUnknown);
}

void testOtherFiles(const std::filesystem::path &) {
    for (const bool sameOnly : {false, true}) {
        Machines m;
        ContentExchange a(m.machine(kA), playing("mine"), sameOnly);
        ContentExchange b(m.machine(kB), playing("theirs"), false);
        ready(a, b);
        b.meet(kA);
        uint64_t ms = 0;
        run({&a, &b}, ms);
        CHECK(a.files(kB) == Files::kOther && b.files(kA) == Files::kOther);
        // Cut only by the copy that asked for it.
        CHECK(a.cut(kB) == sameOnly && !b.cut(kA));
        const auto toldA = a.takeNotices();
        const auto toldB = b.takeNotices();
        CHECK(toldA.size() == 1 && toldA[0].ip == kB && toldA[0].cut == sameOnly);
        CHECK(toldB.size() == 1 && toldB[0].ip == kA && !toldB[0].cut);
        // Told once: meeting again and greeting again say nothing more.
        a.meet(kB);
        b.meet(kA);
        run({&a, &b}, ms);
        CHECK(a.takeNotices().empty() && b.takeNotices().empty());
    }
}

// A copy with nothing to compare (its files couldn't be worked out)
// answers, so it isn't greeted for long, and is never compared.
void testNoFingerprint(const std::filesystem::path &) {
    Machines m;
    auto socketA = m.machine(kA);
    Machines::Socket &sentA = *socketA;
    ContentExchange a(std::move(socketA), playing("mine"), true);
    ContentExchange b(m.machine(kB), playing(""), true);
    ready(a, b);
    a.meet(kB);
    b.meet(kA);
    uint64_t ms = 0;
    run({&a, &b}, ms, 8);
    CHECK(a.files(kB) == Files::kUnknown && b.files(kA) == Files::kUnknown);
    CHECK(!a.cut(kB) && !b.cut(kA));
    CHECK(a.takeNotices().empty() && b.takeNotices().empty());
    CHECK(sentA.sent == 1);
    // Nor without a fingerprint at all.
    ContentExchange none(m.machine(kC), nullptr, true);
    none.meet(kA);
    run({&none, &a}, ms);
    CHECK(none.files(kA) == Files::kUnknown && a.files(kC) == Files::kUnknown);
}

// An original copy never answers: greeted kGreetings times, a second
// apart, then left, never compared and never cut off.
void testNoAnswer(const std::filesystem::path &) {
    Machines m;
    auto socket = m.machine(kA);
    Machines::Socket &sent = *socket;
    ContentExchange a(std::move(socket), playing("mine"), true);
    auto original = m.machine(kB);
    ready(a);
    a.meet(kB);
    uint64_t ms = 0;
    a.update(ms);
    a.update(ms + 500); // not yet a second
    CHECK(sent.sent == 1);
    run({&a}, ms, 20);
    CHECK(sent.sent == ContentExchange::kGreetings);
    net::Address from;
    std::vector<uint8_t> data;
    int greeted = 0;
    while (original->receive(from, data))
        ++greeted;
    CHECK(greeted == ContentExchange::kGreetings && from.ip == kA);
    CHECK(a.files(kB) == Files::kUnknown && !a.cut(kB));
    // Broadcasts and nobody aren't players.
    a.meet(0);
    a.meet(0xffffffffu);
    run({&a}, ms);
    CHECK(sent.sent == ContentExchange::kGreetings);
}

// A player behind a router can't be greeted, but greets, and the answer
// goes back where its greeting came from.
void testBehindRouter(const std::filesystem::path &) {
    Machines m;
    ContentExchange host(m.machine(kA), playing("mine"), false);
    ContentExchange player(m.machine(kB, true), playing("theirs"), false);
    ready(host, player);
    host.meet(kB);
    player.meet(kA);
    uint64_t ms = 0;
    run({&player, &host}, ms);
    CHECK(host.files(kB) == Files::kOther && player.files(kA) == Files::kOther);
}

// Greetings wait for the fingerprint, which is worked out on a thread of
// its own; one that came meanwhile is answered once it's done.
void testLateFingerprint(const std::filesystem::path &) {
    Machines m;
    auto release = std::make_shared<std::promise<void>>();
    std::shared_future<void> released = release->get_future().share();
    auto socket = m.machine(kA);
    Machines::Socket &sent = *socket;
    ContentExchange a(
        std::move(socket),
        [released] {
            released.wait();
            return std::string("mine");
        },
        false);
    ContentExchange b(m.machine(kB), playing("theirs"), false);
    ready(b);
    a.meet(kB);
    b.meet(kA);
    uint64_t ms = 0;
    run({&b, &a}, ms, 2);
    CHECK(sent.sent == 0); // nothing to say yet
    CHECK(a.files(kB) == Files::kUnknown && b.files(kA) == Files::kUnknown);
    release->set_value();
    ready(a);
    a.update(ms);
    CHECK(a.files(kB) == Files::kOther);
    run({&a, &b}, ms, 2);
    CHECK(b.files(kA) == Files::kOther);
}

void testNoticeText(const std::filesystem::path &) {
    CHECK(contentNoticeText({0xc0a8010e, false}) ==
          "The player at 192.168.1.14 plays other files than yours: other mods, their order or the game's release");
    CHECK(contentNoticeText({0x0a000002, true}) ==
          "The player at 10.0.0.2 plays other files than yours: other mods, their order or the game's release. "
          "You play only with players who have your files, so they were cut off");
}

#ifndef __APPLE__
// Two hosts' Winsock, as two copies of the game call it: one listens,
// the other connects, both polling. macOS gives the machine 127.0.0.1
// alone, so it can't have two copies of its own.
struct Copy {
    std::unique_ptr<GameHost> host;
    std::vector<std::string> told;
    std::vector<std::string> logged;

    Copy(const std::filesystem::path &tmp, uint32_t ip, const std::string &print, bool sameOnly,
         const std::string &serial = {}) {
        GameHost::Options options;
        options.serial = serial;
        options.program = "nfs3.exe";
        options.saveFolder = tmp / std::to_string(ip);
        options.sockets = net::systemSockets();
        options.netAddress = ip;
        options.contentFingerprint = playing(print);
        options.sameContentOnly = sameOnly;
        options.onContentNotice = [this](const std::string &line) { told.push_back(line); };
        GameFolders folders;
        folders.install = tmp;
        host = std::make_unique<GameHost>(folders, options);
        host->log = [this](const std::string &line) { logged.push_back(line); };
    }
    uint32_t call(const char *name, const std::vector<uint32_t> &args) const {
        uint32_t result = 0;
        CHECK(!host->cpu().call(host->process().provided("WSOCK32.dll", name), args, result));
        return result;
    }
    uint32_t alloc(uint32_t bytes) const { return host->process().memory().alloc(bytes); }
    // A sockaddr_in in the game's memory.
    uint32_t address(uint32_t ip, uint16_t port) const {
        const uint32_t at = alloc(16);
        auto &cpu = host->cpu();
        cpu.write16(at, 2);
        cpu.write8(at + 2, uint8_t(port >> 8));
        cpu.write8(at + 3, uint8_t(port));
        for (int i = 0; i < 4; ++i)
            cpu.write8(at + 4 + uint32_t(i), uint8_t(ip >> (24 - 8 * i)));
        for (uint32_t i = 8; i < 16; ++i)
            cpu.write8(at + i, 0);
        return at;
    }
    // A non-blocking TCP socket.
    uint32_t stream() const {
        const uint32_t s = call("#23", {2, 1, 0});
        const uint32_t one = alloc(4);
        host->cpu().write32(one, 1);
        CHECK(call("#12", {s, 0x8004667e, one}) == 0); // FIONBIO
        return s;
    }
    // recv's result, and Winsock's error if it failed.
    uint32_t receive(uint32_t s, uint32_t &error) const {
        const uint32_t buffer = alloc(16);
        const uint32_t n = call("#16", {s, buffer, 16, 0});
        error = n == 0xffffffffu ? call("#111", {}) : 0;
        return n;
    }
};

void testHostLinks(const std::filesystem::path &tmp) {
    constexpr uint32_t kHost = 0x7f000003;   // 127.0.0.3
    constexpr uint32_t kPlayer = 0x7f000002; // 127.0.0.2
    constexpr uint32_t kSocketError = 0xffffffffu;
    constexpr uint32_t kWouldBlock = 10035;
    constexpr uint32_t kReset = 10054;
    // The same files; other files, cut off by the player, then by the host.
    for (const int pass : {0, 1, 2}) {
        const bool same = pass == 0;
        const bool hostCuts = pass == 2;
        Copy host(tmp / std::to_string(pass), kHost, "mine", hostCuts);
        Copy player(tmp / std::to_string(pass), kPlayer, same ? "mine" : "theirs", !hostCuts);
        for (Copy *c : {&host, &player}) {
            const uint32_t data = c->alloc(400);
            CHECK(c->call("#115", {0x0101, data}) == 0); // WSAStartup
        }
        const uint32_t listener = host.stream();
        CHECK(host.call("#2", {listener, host.address(0, 1030), 16}) == 0);
        CHECK(host.call("#13", {listener, 1}) == 0);
        const uint32_t link = player.stream();
        player.call("#4", {link, player.address(kHost, 1030), 16}); // under way
        uint32_t accepted = kSocketError;
        uint32_t error = 0;
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        // Both poll, as the game does, until each has been told, or for a
        // second and a half with the same files.
        const auto quiet = std::chrono::steady_clock::now() + std::chrono::milliseconds(1500);
        while (std::chrono::steady_clock::now() < until) {
            if (accepted == kSocketError)
                accepted = host.call("#1", {listener, host.alloc(16), host.alloc(4)});
            else
                host.receive(accepted, error);
            player.receive(link, error);
            if (same ? std::chrono::steady_clock::now() > quiet : !host.told.empty() && !player.told.empty())
                break;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        CHECK(accepted != kSocketError);
        if (same) {
            CHECK(host.told.empty() && player.told.empty());
            const uint32_t hi = player.alloc(2);
            player.host->cpu().write16(hi, 0x6968);
            CHECK(player.call("#19", {link, hi, 2, 0}) == 2);
            uint32_t got = kSocketError;
            for (int i = 0; i < 200 && got == kSocketError; ++i) {
                got = host.receive(accepted, error);
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            CHECK(got == 2);
            continue;
        }
        CHECK(host.told == std::vector<std::string>{contentNoticeText({kPlayer, hostCuts})});
        CHECK(player.told == std::vector<std::string>{contentNoticeText({kHost, !hostCuts})});
        // The side that plays only with the same files has cut the link;
        // the other hasn't, and waits.
        Copy &cutter = hostCuts ? host : player;
        Copy &other = hostCuts ? player : host;
        const uint32_t cut = hostCuts ? accepted : link;
        CHECK(cutter.receive(cut, error) == kSocketError && error == kReset);
        const uint32_t hi = cutter.alloc(2);
        CHECK(cutter.call("#19", {cut, hi, 2, 0}) == kSocketError && cutter.call("#111", {}) == kReset);
        CHECK(other.receive(hostCuts ? link : accepted, error) == kSocketError && error == kWouldBlock);
    }
}

// The same over datagrams, as IPX's go: a datagram to a player meets it,
// and once cut off it gets nothing, nor is anything taken from it.
void testHostDatagrams(const std::filesystem::path &tmp) {
    constexpr uint32_t kHost = 0x7f000005;
    constexpr uint32_t kPlayer = 0x7f000004;
    constexpr uint32_t kSocketError = 0xffffffffu;
    constexpr uint32_t kWouldBlock = 10035;
    Copy host(tmp, kHost, "mine", false);
    Copy player(tmp, kPlayer, "theirs", true);
    uint32_t sockets[2] = {};
    Copy *copies[2] = {&host, &player};
    for (int i = 0; i < 2; ++i) {
        Copy &c = *copies[i];
        CHECK(c.call("#115", {0x0101, c.alloc(400)}) == 0);
        sockets[i] = c.call("#23", {2, 2, 0});
        const uint32_t one = c.alloc(4);
        c.host->cpu().write32(one, 1);
        CHECK(c.call("#12", {sockets[i], 0x8004667e, one}) == 0);
        CHECK(c.call("#2", {sockets[i], c.address(0, 2000), 16}) == 0);
    }
    const uint32_t buffer = player.alloc(16);
    auto sendTo = [&](Copy &c, uint32_t s, uint32_t ip) {
        return c.call("#20", {s, buffer, 2, 0, c.address(ip, 2000), 16});
    };
    auto receive = [&](Copy &c, uint32_t s) {
        const uint32_t at = c.alloc(16);
        return c.call("#17", {s, at, 16, 0, c.alloc(16), c.alloc(4)});
    };
    CHECK(sendTo(player, sockets[1], kHost) == 2);
    bool got = false;
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (std::chrono::steady_clock::now() < until && (host.told.empty() || player.told.empty())) {
        // The host answers the player, as the game's does a player joining.
        if (receive(host, sockets[0]) == 2 && !got) {
            got = true;
            CHECK(sendTo(host, sockets[0], kPlayer) == 2);
        }
        receive(player, sockets[1]);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    CHECK(got);
    CHECK(host.told == std::vector<std::string>{contentNoticeText({kPlayer, false})});
    CHECK(player.told == std::vector<std::string>{contentNoticeText({kHost, true})});
    // Sent as far as the game knows, but it goes nowhere; and what the host
    // sends is thrown away.
    CHECK(sendTo(player, sockets[1], kHost) == 2);
    CHECK(sendTo(host, sockets[0], kPlayer) == 2);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    CHECK(receive(host, sockets[0]) == kSocketError && host.call("#111", {}) == kWouldBlock);
    CHECK(receive(player, sockets[1]) == kSocketError && player.call("#111", {}) == kWouldBlock);
}

// A serial link (a cable, stood in for as TCP), the modem's too: the cable
// pulled by the side that plays only with the same files, and not dialed
// again.
void testHostSerial(const std::filesystem::path &tmp) {
    constexpr uint32_t kListener = 0x7f000006;
    constexpr uint32_t kDialer = 0x7f000007;
    for (const int pass : {0, 1, 2}) {
        const bool same = pass == 0;
        const bool listenerCuts = pass == 2;
        Copy listener(tmp / std::to_string(pass), kListener, "mine", listenerCuts, "listen:2301");
        Copy dialer(tmp / std::to_string(pass), kDialer, same ? "mine" : "theirs", !listenerCuts, "127.0.0.6:2301");
        auto heard = listener.host->process().openSerialPort(1);
        auto calling = dialer.host->process().openSerialPort(1);
        CHECK(heard && calling);
        if (!heard || !calling)
            return;
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        const auto quiet = std::chrono::steady_clock::now() + std::chrono::milliseconds(1500);
        while (std::chrono::steady_clock::now() < until) {
            heard->readable();
            calling->readable();
            if (same ? std::chrono::steady_clock::now() > quiet : !listener.told.empty() && !dialer.told.empty())
                break;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        auto &cpu = dialer.host->cpu();
        const uint32_t hi = dialer.alloc(2);
        cpu.write16(hi, 0x6968);
        uint32_t done = 0;
        uint32_t error = 0;
        if (same) {
            CHECK(listener.told.empty() && dialer.told.empty());
            CHECK(calling->write(cpu, hi, 2, done, error) && done == 2);
            const uint32_t got = listener.alloc(2);
            for (int i = 0; i < 200 && !heard->readable(); ++i)
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            CHECK(heard->read(listener.host->cpu(), got, 2, true, done, error) && done == 2);
            continue;
        }
        CHECK(listener.told == std::vector<std::string>{contentNoticeText({kDialer, listenerCuts})});
        CHECK(dialer.told == std::vector<std::string>{contentNoticeText({kListener, !listenerCuts})});
        // The cutter's end stays unplugged, though the other's dials again.
        auto &cutter = listenerCuts ? heard : calling;
        auto &other = listenerCuts ? calling : heard;
        Copy &otherCopy = listenerCuts ? dialer : listener;
        const uint32_t buffer = otherCopy.alloc(16);
        for (int i = 0; i < 300; ++i) {
            CHECK(!cutter->readable());
            // Read as the game does, which finds the other end gone.
            other->read(otherCopy.host->cpu(), buffer, 16, true, done, error);
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        CHECK(!cutter->readable());
        // Linked once: the cutter neither takes the call again nor dials again.
        auto count = [](const Copy &c, const std::string &line) {
            return std::count(c.logged.begin(), c.logged.end(), line);
        };
        CHECK(std::count_if(listener.logged.begin(), listener.logged.end(),
                            [](const std::string &line) { return line.starts_with("  serial: connected from"); }) == 1);
        CHECK(listenerCuts || count(dialer, "  serial: connected") == 1);
    }
}
#endif

} // namespace

static const reluva::test::Suite kSuite("nfs.unit.network", {
                                                                {"datagram", testDatagram},
                                                                {"same files", testSameFiles},
                                                                {"other files", testOtherFiles},
                                                                {"no fingerprint", testNoFingerprint},
                                                                {"no answer", testNoAnswer},
                                                                {"behind a router", testBehindRouter},
                                                                {"late fingerprint", testLateFingerprint},
                                                                {"notice", testNoticeText},
#ifndef __APPLE__
                                                                {"host's links", testHostLinks},
                                                                {"host's datagrams", testHostDatagrams},
                                                                {"host's serial link", testHostSerial},
#endif
                                                            });
