// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/net.h"

#include <cstdint>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reluva::nfs {

/**
 * The content fingerprints (P6.3) of copies of Reluva playing a game whose
 * network protocol is the original program's, exchanged beside it in
 * datagrams of Reluva's own, so the game's messages stay as they were and
 * an original copy, which never answers, is never compared.
 *
 * Each side greets the players the game links it to (meet) and answers
 * any greeting to where it came from, so a player behind a router hears
 * back. Peers go by their IPv4 address alone, as the game's links do.
 */
class ContentExchange {
public:
    /** The UDP port it's on: the game's TCP port's, 1030. */
    static constexpr uint16_t kPort = 1030;
    /** How many greetings go to a peer that hasn't answered, a second apart. */
    static constexpr int kGreetings = 5;

    /** What's become known of a peer's files. */
    enum class Files {
        kUnknown, ///< nothing heard yet, or a copy that sends none
        kSame,
        kOther
    };

    /** Something to tell the player, once a peer. */
    struct Notice {
        uint32_t ip = 0;
        bool cut = false; ///< the link to it cut, as `sameOnly` asks
    };

    /**
     * On `socket`; `fingerprint` (empty: this copy compares nothing, but
     * still answers) is worked out on a thread of its own, as it reads
     * every mod's files, and greetings wait for it. With `sameOnly`, a
     * peer with other files is to be cut off (cut()).
     */
    ContentExchange(std::unique_ptr<net::UdpSocket> socket, std::function<std::string()> fingerprint, bool sameOnly);
    ~ContentExchange();
    ContentExchange(const ContentExchange &) = delete;
    ContentExchange &operator=(const ContentExchange &) = delete;

    /** A player the game linked to (connected, accepted, sent to, heard from). */
    void meet(uint32_t ip);
    /** Reads what has arrived and greets again; `nowMs` is any clock in milliseconds. */
    void update(uint64_t nowMs);
    /** Whether this copy's fingerprint has been worked out; greetings wait for it. */
    bool ready();
    /** What's known of `ip`'s files. */
    Files files(uint32_t ip) const;
    /** Whether the game's link to `ip` is to be cut: other files, with sameOnly. */
    bool cut(uint32_t ip) const { return _sameOnly && files(ip) == Files::kOther; }
    /** The notices since the last call. */
    std::vector<Notice> takeNotices();

    /** A datagram of the exchange: `kind` 1 a greeting, 2 an answer. */
    static std::vector<uint8_t> encode(uint8_t kind, const std::string &fingerprint);
    /** `data`'s kind and fingerprint; false if it isn't one of the exchange's. */
    static bool decode(const std::vector<uint8_t> &data, uint8_t &kind, std::string &fingerprint);

private:
    struct Peer {
        Files files = Files::kUnknown;
        std::string theirs;
        bool answered = false; // it has said its fingerprint, so needs no more greetings
        bool owed = false;     // it greeted us: answered, at replyTo, once ours is worked out
        net::Address replyTo;
        int greetings = 0;
        uint64_t nextMs = 0;
    };
    void heard(const net::Address &from, uint8_t kind, const std::string &print);
    void compare(uint32_t ip, Peer &peer);

    std::unique_ptr<net::UdpSocket> _socket;
    std::future<std::string> _working;
    std::string _own;
    bool _ready = false;
    bool _sameOnly = false;
    std::map<uint32_t, Peer> _peers;
    std::vector<Notice> _notices;
};

/** What `notice` tells the player, in a line. */
std::string contentNoticeText(const ContentExchange::Notice &notice);

/**
 * A UDP socket of `sockets` bound at `ip` (0: any) and kPort, for the
 * exchange; nullptr if it can't be (the port taken).
 */
std::unique_ptr<net::UdpSocket> openExchangeSocket(const std::shared_ptr<net::Sockets> &sockets, uint32_t ip);

} // namespace reluva::nfs
