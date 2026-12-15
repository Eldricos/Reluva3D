// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Its datagram: "RLVF", the version (1), the kind (1 a greeting, which
// asks for an answer; 2 an answer), the fingerprint's length and its
// characters. Reluva's own, so nothing of the game's is in it.

#include "engines/nfs/host/content_exchange.h"

#include <algorithm>
#include <chrono>
#include <utility>

namespace reluva::nfs {

namespace {

constexpr uint8_t kVersion = 1;
constexpr uint8_t kGreeting = 1;
constexpr uint8_t kAnswer = 2;
constexpr uint64_t kGreetingGapMs = 1000;

// A UDP socket of the game's network (net::Sockets), as the exchange wants one.
class ExchangeSocket : public net::UdpSocket {
public:
    ExchangeSocket(std::shared_ptr<net::Sockets> sockets, int socket) : _sockets(std::move(sockets)), _socket(socket) {}
    ~ExchangeSocket() override { _sockets->close(_socket); }
    ExchangeSocket(const ExchangeSocket &) = delete;
    ExchangeSocket &operator=(const ExchangeSocket &) = delete;
    uint16_t port() const override { return ContentExchange::kPort; }
    bool send(const net::Address &to, const std::vector<uint8_t> &data) override {
        return _sockets->sendTo(_socket, to, data.data(), data.size()) == net::Sockets::kOk;
    }
    bool receive(net::Address &from, std::vector<uint8_t> &data) override {
        data.resize(512);
        size_t done = 0;
        if (_sockets->receiveFrom(_socket, data.data(), data.size(), done, from, false) != net::Sockets::kOk)
            return false;
        data.resize(done);
        return true;
    }

private:
    std::shared_ptr<net::Sockets> _sockets;
    int _socket;
};

} // namespace

std::unique_ptr<net::UdpSocket> openExchangeSocket(const std::shared_ptr<net::Sockets> &sockets, uint32_t ip) {
    if (!sockets)
        return nullptr;
    const int s = sockets->open(net::Sockets::kDatagram);
    if (s < 0)
        return nullptr;
    if (sockets->bind(s, {ip, ContentExchange::kPort}) != net::Sockets::kOk) {
        sockets->close(s);
        return nullptr;
    }
    return std::make_unique<ExchangeSocket>(sockets, s);
}

std::string contentNoticeText(const ContentExchange::Notice &notice) {
    const uint32_t ip = notice.ip;
    const std::string at = std::to_string(ip >> 24) + "." + std::to_string((ip >> 16) & 0xff) + "." +
                           std::to_string((ip >> 8) & 0xff) + "." + std::to_string(ip & 0xff);
    std::string line =
        "The player at " + at + " plays other files than yours: other mods, their order or the game's release";
    if (notice.cut)
        line += ". You play only with players who have your files, so they were cut off";
    return line;
}

ContentExchange::ContentExchange(std::unique_ptr<net::UdpSocket> socket, std::function<std::string()> fingerprint,
                                 bool sameOnly)
    : _socket(std::move(socket)), _sameOnly(sameOnly) {
    if (fingerprint)
        _working = std::async(std::launch::async, std::move(fingerprint));
    else
        _ready = true;
}

// Waits for the fingerprint's thread, which nothing can stop.
ContentExchange::~ContentExchange() = default;

std::vector<uint8_t> ContentExchange::encode(uint8_t kind, const std::string &fingerprint) {
    const size_t n = (std::min)(fingerprint.size(), size_t(255));
    std::vector<uint8_t> out = {'R', 'L', 'V', 'F', kVersion, kind, uint8_t(n)};
    out.insert(out.end(), fingerprint.begin(), fingerprint.begin() + std::ptrdiff_t(n));
    return out;
}

bool ContentExchange::decode(const std::vector<uint8_t> &data, uint8_t &kind, std::string &fingerprint) {
    if (data.size() < 7 || data[0] != 'R' || data[1] != 'L' || data[2] != 'V' || data[3] != 'F' || data[4] != kVersion)
        return false;
    if ((data[5] != kGreeting && data[5] != kAnswer) || data.size() != 7u + data[6])
        return false;
    kind = data[5];
    fingerprint.assign(data.begin() + 7, data.end());
    return true;
}

bool ContentExchange::ready() {
    if (!_ready && _working.valid() && _working.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        _own = _working.get();
        _ready = true;
        for (auto &[ip, peer] : _peers)
            compare(ip, peer);
    }
    return _ready;
}

void ContentExchange::meet(uint32_t ip) {
    if (ip && ip != 0xffffffffu)
        _peers.try_emplace(ip);
}

void ContentExchange::compare(uint32_t ip, Peer &peer) {
    if (peer.files != Files::kUnknown || _own.empty() || peer.theirs.empty())
        return;
    peer.files = peer.theirs == _own ? Files::kSame : Files::kOther;
    if (peer.files == Files::kOther)
        _notices.push_back({ip, _sameOnly});
}

void ContentExchange::heard(const net::Address &from, uint8_t kind, const std::string &print) {
    Peer &peer = _peers[from.ip];
    // An empty one says this copy compares nothing: no more greetings, nothing to compare.
    peer.answered = true;
    if (peer.theirs.empty())
        peer.theirs = print;
    if (kind == kGreeting) {
        peer.owed = true;
        peer.replyTo = from;
    }
    if (_ready)
        compare(from.ip, peer);
}

void ContentExchange::update(uint64_t nowMs) {
    if (!_socket)
        return;
    net::Address from;
    std::vector<uint8_t> data;
    uint8_t kind = 0;
    std::string print;
    while (_socket->receive(from, data))
        if (decode(data, kind, print))
            heard(from, kind, print);
    if (!ready())
        return;
    for (auto &[ip, peer] : _peers) {
        if (peer.owed) {
            _socket->send(peer.replyTo, encode(kAnswer, _own));
            peer.owed = false;
        }
        if (_own.empty() || peer.answered || peer.greetings >= kGreetings || nowMs < peer.nextMs)
            continue;
        _socket->send({ip, kPort}, encode(kGreeting, _own));
        ++peer.greetings;
        peer.nextMs = nowMs + kGreetingGapMs;
    }
}

ContentExchange::Files ContentExchange::files(uint32_t ip) const {
    const auto it = _peers.find(ip);
    return it == _peers.end() ? Files::kUnknown : it->second.files;
}

std::vector<ContentExchange::Notice> ContentExchange::takeNotices() {
    return std::exchange(_notices, {});
}

} // namespace reluva::nfs
