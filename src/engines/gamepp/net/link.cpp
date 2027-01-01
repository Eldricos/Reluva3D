// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/net/link.h"

#include "engines/gamepp/net/packed.h"

#include <algorithm>

namespace reluva::gamepp {

namespace {

// What a datagram may have and still go through any network whole.
constexpr size_t kMostInOne = 1100;
// So much is on its way at once at most.
constexpr size_t kMostAhead = 8 * kMostInOne;
constexpr size_t kLongestMessage = 1 << 20;
constexpr size_t kLengthBytes = 4;

constexpr uint64_t kAgainMs = 150;
constexpr uint64_t kQuietMs = 250; // then it says it's still there
constexpr uint64_t kLongestTripMs = 10000;

struct Part {
    uint32_t from = 0;
    uint32_t received = 0;
    uint32_t sentMs = 0; ///< By the sender's clock.
    uint32_t backMs = 0; ///< The other's clock, as it last said, with the time since.
    Bytes bytes;
    void keep(Snapshot &s) { s(from, received, sentMs, backMs, bytes); }
};

} // namespace

void Link::send(const Bytes &message) {
    const auto size = uint32_t(message.size());
    for (size_t i = 0; i < kLengthBytes; ++i)
        _out.push_back(uint8_t(size >> (8 * i)));
    _out.insert(_out.end(), message.begin(), message.end());
}

void Link::update(uint64_t nowMs, const std::function<void(const Bytes &)> &out) {
    if (_out.empty())
        _progressMs = nowMs;
    const uint64_t again = std::max(kAgainMs, 2 * _roundTripMs);
    size_t from = _told;
    if (nowMs - _progressMs >= again) {
        from = 0;
        _progressMs = nowMs;
    } else if (_told < _out.size() && _out.size() <= kMostInOne) {
        // A short run is said again with what's new, in case it was lost.
        from = 0;
    }
    const size_t end = std::min(_out.size(), kMostAhead);
    if (from >= end && !_owesAnswer && nowMs - _sentMs < kQuietMs)
        return;
    do {
        Part part;
        part.from = _outFrom + uint32_t(from);
        part.received = _received;
        part.sentMs = uint32_t(nowMs);
        part.backMs = _theirHeardMs ? _theirMs + uint32_t(nowMs - _theirHeardMs) : 0;
        const size_t size = from < end ? std::min(kMostInOne, end - from) : 0;
        if (size)
            part.bytes.assign(_out.begin() + ptrdiff_t(from), _out.begin() + ptrdiff_t(from + size));
        from += size;
        _told = std::max(_told, from);
        out(packed(part));
    } while (from < end);
    _sentMs = nowMs;
    _owesAnswer = false;
}

bool Link::receive(const Bytes &datagram, uint64_t nowMs, std::vector<Bytes> &messages) {
    Part part;
    if (!unpack(datagram, part))
        return false;
    _heardMs = nowMs;
    _theirMs = part.sentMs;
    _theirHeardMs = std::max<uint64_t>(nowMs, 1);
    if (part.backMs) {
        const uint32_t trip = uint32_t(nowMs) - part.backMs;
        if (trip < kLongestTripMs)
            _roundTripMs = trip;
    }
    const uint32_t has = part.received - _outFrom;
    if (has && has <= _out.size()) {
        _out.erase(_out.begin(), _out.begin() + ptrdiff_t(has));
        _outFrom += has;
        _told -= std::min<size_t>(_told, has);
        _progressMs = nowMs;
    }
    if (part.bytes.empty())
        return true;
    _owesAnswer = true;
    // One that leaves a gap waits for what's missing to be said again.
    const uint32_t known = _received - part.from;
    if (known >= part.bytes.size())
        return true;
    _in.insert(_in.end(), part.bytes.begin() + ptrdiff_t(known), part.bytes.end());
    _received += uint32_t(part.bytes.size()) - known;
    size_t at = 0;
    while (_in.size() - at >= kLengthBytes) {
        uint32_t size = 0;
        for (size_t i = 0; i < kLengthBytes; ++i)
            size |= uint32_t(_in[at + i]) << (8 * i);
        if (size > kLongestMessage)
            return false;
        if (_in.size() - at - kLengthBytes < size)
            break;
        at += kLengthBytes;
        messages.emplace_back(_in.begin() + ptrdiff_t(at), _in.begin() + ptrdiff_t(at + size));
        at += size;
    }
    _in.erase(_in.begin(), _in.begin() + ptrdiff_t(at));
    return true;
}

} // namespace reluva::gamepp
