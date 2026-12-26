// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/swbf/network.h"

#include "common/fs.h"
#include "common/system.h"
#include "engines/zero/formats/catalog.h"

#include <algorithm>
#include <utility>

namespace reluva::zero::swbf {

namespace {

constexpr const char *kMeetingGame = "swbf"; // whose sessions are listed at a meeting server
constexpr uint64_t kAskEveryMs = 2000;

} // namespace

Network::Machine Network::machineOf(System &sys) {
    Machine out;
    out.open = [&sys](uint16_t port) {
        std::unique_ptr<net::UdpSocket> socket;
        if (sys.openUdp(port, socket))
            socket.reset();
        return socket;
    };
    out.resolve = [&sys](const std::string &host, uint32_t &ip) { return sys.resolveHost(host, ip); };
    out.now = [&sys] { return sys.getMillis(); };
    out.openRouter = [&sys](uint16_t port) {
        return std::make_unique<net::PortMapper>(net::PortMapper::through(sys), port);
    };
    out.broadcasts = sys.broadcastAddresses();
    out.addresses = sys.localAddresses();
    return out;
}

Network::Network(Machine machine, std::string meetingServer, uint32_t fingerprint)
    : _machine(std::move(machine)), _meetingServer(std::move(meetingServer)), _fingerprint(fingerprint) {
}

Network::~Network() {
    leave();
}

std::optional<net::Address> Network::addressOf(const std::string &text, uint16_t port) const {
    const auto [host, given] = net::splitHostPort(text, port);
    net::Address out;
    if (net::parseAddress(text, port, out))
        return out;
    out.port = given;
    if (host.empty() || !_machine.resolve || !_machine.resolve(host, out.ip))
        return std::nullopt;
    return out;
}

void Network::look(bool onInternet) {
    stopLooking();
    std::unique_ptr<net::UdpSocket> socket = _machine.open(0);
    if (!socket)
        return;
    if (!onInternet) {
        _finder = std::make_unique<SessionFinder>(std::move(socket));
        _finder->setBroadcasts(_machine.broadcasts);
        return;
    }
    if (_meetingServer.empty())
        return;
    if (const auto server = addressOf(_meetingServer, net::kMeetingPort)) {
        _meeting = std::make_unique<net::MeetingSocket>(std::move(socket), *server, kMeetingGame);
        _meeting->setClock(_machine.now);
        _askedMs = 0;
    }
}

void Network::stopLooking() {
    _finder.reset();
    _meeting.reset();
}

std::vector<Network::Found> Network::found() const {
    std::vector<Found> out;
    if (_finder)
        for (const SessionFinder::Found &each : _finder->found())
            out.push_back({each.info, each.address, 0, each.ping});
    if (_meeting)
        for (const net::MeetingSocket::Listed &each : _meeting->listed())
            if (Found one; one.info.read(each.info)) {
                one.meeting = each.id;
                out.push_back(std::move(one));
            }
    return out;
}

bool Network::host(HostSession::Setup setup, bool onInternet) {
    leave();
    // Any other port does where that's taken, for those who find it by looking.
    std::unique_ptr<net::UdpSocket> socket = _machine.open(kNetPort);
    if (!socket)
        socket = _machine.open(0);
    if (!socket)
        return false;
    const uint16_t port = socket->port();
    if (onInternet) {
        if (!_meetingServer.empty())
            if (const auto server = addressOf(_meetingServer, net::kMeetingPort)) {
                auto listed = std::make_unique<net::MeetingSocket>(std::move(socket), *server, kMeetingGame);
                listed->setClock(_machine.now);
                _published = listed.get();
                _askedMs = 0;
                socket = std::move(listed);
            }
        if (_machine.openRouter)
            _router = _machine.openRouter(port);
        _routerSaid = false;
    }
    setup.fingerprint = _fingerprint;
    auto session = std::make_unique<HostSession>(std::move(socket), std::move(setup), _machine.now());
    _hosted = session.get();
    _session = std::move(session);
    return true;
}

void Network::begin(std::unique_ptr<net::UdpSocket> socket, const net::Address &host, const std::string &player,
                    const std::string &password) {
    _session = std::make_unique<GuestSession>(
        std::move(socket), GuestSession::Setup{host, player, password, _fingerprint}, _machine.now());
}

bool Network::join(const Found &session, const std::string &player, const std::string &password) {
    leave();
    std::unique_ptr<net::UdpSocket> socket = _machine.open(0);
    if (!socket)
        return false;
    if (session.meeting == 0) {
        begin(std::move(socket), session.address, player, password);
        return true;
    }
    const auto server = addressOf(_meetingServer, net::kMeetingPort);
    if (!server)
        return false;
    auto through = std::make_unique<net::MeetingSocket>(std::move(socket), *server, kMeetingGame);
    through->setClock(_machine.now);
    const net::Address host = through->connect(session.meeting);
    begin(std::move(through), host, player, password);
    return true;
}

bool Network::join(const std::string &address, const std::string &player, const std::string &password) {
    leave();
    const auto host = addressOf(address, kNetPort);
    std::unique_ptr<net::UdpSocket> socket = host ? _machine.open(0) : nullptr;
    if (!socket)
        return false;
    begin(std::move(socket), *host, player, password);
    return true;
}

void Network::leave() {
    if (_published)
        _published->unpublish();
    _published = nullptr;
    _hosted = nullptr;
    _session.reset();
    _router.reset();
}

void Network::update() {
    const uint64_t now = _machine.now();
    if (_finder)
        _finder->update(now);
    if (_meeting) {
        if (_askedMs == 0 || now >= _askedMs + kAskEveryMs) {
            _askedMs = now;
            _meeting->requestList();
        }
        // Only the server sends anything here, and that's taken on the way.
        net::Address from;
        std::vector<uint8_t> data;
        while (_meeting->receive(from, data)) {}
    }
    if (_published && (_askedMs == 0 || now >= _askedMs + kAskEveryMs)) {
        _askedMs = now;
        _published->publish(_session->info().name, _session->info().write());
    }
    if (_session)
        _session->update(now);
}

std::string Network::address() const {
    const uint32_t ip = _machine.addresses.empty() ? 0x7f000001u : _machine.addresses.front();
    const std::string withPort = net::Address{ip, 0}.toString();
    return withPort.substr(0, withPort.find(':'));
}

std::string Network::routerSays() {
    // Those who come by the meeting server need nothing of the router.
    if (!_router || _published || _routerSaid || !_router->done())
        return {};
    _routerSaid = true;
    const net::PortMapping mapping = _router->result();
    return mapping.way == net::PortMapping::Way::kNone ? mapping.why : std::string();
}

uint32_t fingerprintOf(const Catalog &catalog) {
    // Two copies may differ in the case of the files' names, and so in their order.
    std::vector<std::pair<std::string, uint64_t>> files;
    for (const std::string &file : catalog.files()) {
        std::error_code failed;
        const uintmax_t size = std::filesystem::file_size(catalog.folder() / file, failed);
        files.emplace_back(fs::toLower(fs::normalizeDosPath(file)), failed ? 0 : size);
    }
    std::stable_sort(files.begin(), files.end());
    constexpr uint32_t kStart = 0x811c9dc5u; // FNV-1a's
    constexpr uint32_t kPrime = 0x01000193u;
    uint32_t hash = kStart;
    const auto add = [&hash](uint8_t byte) { hash = (hash ^ byte) * kPrime; };
    for (const auto &[name, size] : files) {
        for (const char c : name)
            add(uint8_t(c));
        for (int bit = 0; bit < 64; bit += 8)
            add(uint8_t(size >> bit));
    }
    return hash;
}

} // namespace reluva::zero::swbf
