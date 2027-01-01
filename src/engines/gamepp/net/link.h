// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace reluva::gamepp {

using Bytes = std::vector<uint8_t>;

/**
 * Messages to one other copy of the game and back, whole and in order,
 * over datagrams that may be lost, doubled or late: what's sent is one
 * long run of bytes, said again from where the other has got to.
 */
class Link {
public:
    explicit Link(uint64_t nowMs = 0) : _heardMs(nowMs) {}

    void send(const Bytes &message);
    /** Gives what's due to be sent now to `out`, a datagram's contents at a time. */
    void update(uint64_t nowMs, const std::function<void(const Bytes &)> &out);
    /** Takes in a datagram's contents, and adds the messages it completes. @return False if it isn't one of these. */
    bool receive(const Bytes &datagram, uint64_t nowMs, std::vector<Bytes> &messages);

    /** Whether the other has all that was sent. */
    bool isDone() const { return _out.empty(); }
    uint64_t heardMs() const { return _heardMs; }
    /** From here to the other and back. */
    uint64_t roundTripMs() const { return _roundTripMs; }

private:
    Bytes _out;               ///< What the other hasn't said it has.
    uint32_t _outFrom = 0;    ///< Where that starts, in all there has been.
    size_t _told = 0;         ///< How much of it has been sent once.
    Bytes _in;                ///< Of messages that aren't whole yet.
    uint32_t _received = 0;   ///< In all.
    uint64_t _sentMs = 0;     ///< When anything was.
    uint64_t _progressMs = 0; ///< When the other last had more, or had it all.
    uint64_t _heardMs = 0;
    uint64_t _roundTripMs = 0;
    uint32_t _theirMs = 0; ///< The other's clock as it last said, to say back.
    uint64_t _theirHeardMs = 0;
    bool _owesAnswer = false;
};

} // namespace reluva::gamepp
