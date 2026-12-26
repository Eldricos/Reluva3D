// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/crypto.h"
#include "common/stream.h"

#include <cstdint>
#include <deque>
#include <string>
#include <utility>
#include <vector>

namespace reluva::zero {

/** The first bytes of every datagram; the third says what it is. */
///@{
constexpr uint8_t kMagic[] = {'R', 'Z'};
constexpr uint8_t kSealed = 7; ///< Of a Link's; the others are in session.cpp.
///@}

/**
 * The key two ends agree on: from what each knows of the other's, and the
 * session's password, so that only one who has it can read or say anything.
 */
crypto::Key linkKey(const crypto::Key &mine, const crypto::Key &theirs, const crypto::Key &guest,
                    const crypto::Key &host, const std::string &password);

/**
 * One end of a connection between a host and a guest, over datagrams that
 * may be lost, doubled or late. Each is sealed; messages posted arrive once
 * each and in order; and it knows how long a datagram takes
 * (docs/engines/zero/games/swbf/systems/network-protocol.md).
 */
class Link {
public:
    /** @param id The host's number for it, sent with each datagram. */
    Link(uint32_t id, const crypto::Key &key, bool isHost, uint64_t nowMs)
        : _id(id), _key(key), _isHost(isHost), _heardMs(nowMs) {}

    /** Sends a message, again and again until the other end has it. */
    void post(std::vector<uint8_t> message) { _posted.push_back(std::move(message)); }
    /** The messages that have come since this was last asked. */
    std::vector<std::vector<uint8_t>> takeMessages() { return std::exchange(_come, {}); }

    /** Begins a datagram: what this end has to say of itself, and its messages; the rest goes after. */
    MemoryWriteStream begin(uint64_t nowMs);
    /** Seals one that's written. */
    std::vector<uint8_t> seal(const MemoryWriteStream &datagram);
    /**
     * Opens one that came and takes in what begin() wrote.
     * @param rest What was written after that.
     * @return False for one that isn't the other end's, or came before.
     */
    bool open(const std::vector<uint8_t> &datagram, uint64_t nowMs, std::vector<uint8_t> &rest);
    /** The id in a sealed datagram; 0 for anything else. */
    static uint32_t idOf(const std::vector<uint8_t> &datagram);

    uint32_t id() const { return _id; }
    /** Milliseconds there and back, lately; 0 before it's known. */
    int ping() const { return int(_ping); }
    uint64_t heardMs() const { return _heardMs; }
    /** Whether everything posted has arrived. */
    bool isIdle() const { return _posted.empty(); }

private:
    bool isNew(uint32_t number);

    uint32_t _id;
    crypto::Key _key;
    bool _isHost;
    uint32_t _sent = 0;     // datagrams, which numbers them
    uint32_t _latest = 0;   // the last number that came,
    uint64_t _received = 0; // and which of those before it did
    std::deque<std::vector<uint8_t>> _posted;
    uint32_t _firstPosted = 0; // the number of the first of those
    uint32_t _expected = 0;    // the next message that's to come
    std::vector<std::vector<uint8_t>> _come;
    uint64_t _heardMs;
    uint32_t _theirTime = 0;
    float _ping = 0;
};

} // namespace reluva::zero
