// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/net/lockstep.h"

#include <algorithm>
#include <bit>
#include <cmath>

namespace reluva::strata {

namespace {

constexpr uint8_t kMagic0 = 'S';
constexpr uint8_t kMagic1 = 'L';
constexpr uint8_t kVersion = 2; // 2 added the second byte of buttons
constexpr uint8_t kInputPacket = 1;
constexpr size_t kHeaderSize = 19;
constexpr size_t kInputSize = 20;
constexpr size_t kSumsSent = 4;
constexpr size_t kSumsKept = 8;
// Input further ahead than this of what's played is taken for damaged: no machine gives so far ahead.
constexpr uint32_t kFurthestAhead = 1024;

void put32(std::vector<uint8_t> &out, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        out.push_back(uint8_t(v >> (8 * i)));
}

uint32_t get32(const uint8_t *p) {
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}

float getFloat(const uint8_t *p) {
    return std::bit_cast<float>(get32(p));
}

namespace bits {
constexpr uint8_t kRun = 1 << 0;
constexpr uint8_t kFire = 1 << 1;
constexpr uint8_t kUse = 1 << 2;
constexpr uint8_t kJump = 1 << 3;
constexpr uint8_t kCentre = 1 << 4;
constexpr uint8_t kUseItem = 1 << 5;
constexpr uint8_t kItemNext = 1 << 6;
constexpr uint8_t kItemBack = 1 << 7;
constexpr uint8_t kCrouch = 1 << 0; // of the second byte
constexpr uint8_t kMore = kCrouch;  // every bit of the second byte that means something
} // namespace bits

} // namespace

void encodeInput(const TickInput &in, std::vector<uint8_t> &out) {
    for (const float f : {in.forward, in.strafe, in.turn, in.look})
        put32(out, std::bit_cast<uint32_t>(f));
    out.push_back(uint8_t((in.run ? bits::kRun : 0) | (in.fire ? bits::kFire : 0) | (in.use ? bits::kUse : 0) |
                          (in.jump ? bits::kJump : 0) | (in.centre ? bits::kCentre : 0) |
                          (in.useItem ? bits::kUseItem : 0) | (in.itemCycle > 0 ? bits::kItemNext : 0) |
                          (in.itemCycle < 0 ? bits::kItemBack : 0)));
    out.push_back(uint8_t(int8_t(in.weapon)));
    out.push_back(uint8_t(int8_t(in.cycle)));
    out.push_back(in.crouch ? bits::kCrouch : 0);
}

bool decodeInput(const uint8_t *&at, const uint8_t *end, TickInput &out) {
    if (end - at < std::ptrdiff_t(kInputSize))
        return false;
    TickInput in;
    in.forward = getFloat(at);
    in.strafe = getFloat(at + 4);
    in.turn = getFloat(at + 8);
    in.look = getFloat(at + 12);
    const uint8_t flags = at[16];
    in.weapon = int8_t(at[17]);
    in.cycle = int8_t(at[18]);
    const uint8_t more = at[19];
    // The ranges a machine's own input has: what's past them is damaged, or not a player's.
    const auto within = [](float v, float most) { return std::isfinite(v) && std::fabs(v) <= most; };
    if (!within(in.forward, 1) || !within(in.strafe, 1) || !within(in.turn, 10) || !within(in.look, 10) ||
        (flags & bits::kItemNext && flags & bits::kItemBack) || (more & ~bits::kMore) || in.weapon < -1 ||
        in.weapon >= kWeapons || in.cycle < -1 || in.cycle > 1)
        return false;
    in.run = flags & bits::kRun;
    in.fire = flags & bits::kFire;
    in.use = flags & bits::kUse;
    in.jump = flags & bits::kJump;
    in.crouch = more & bits::kCrouch;
    in.centre = flags & bits::kCentre;
    in.useItem = flags & bits::kUseItem;
    in.itemCycle = (flags & bits::kItemNext) ? 1 : (flags & bits::kItemBack) ? -1 : 0;
    out = in;
    at += kInputSize;
    return true;
}

Lockstep::Lockstep(net::UdpSocket &socket, std::vector<net::Address> peers, int me, uint32_t session, int delay)
    : _socket(socket), _peers(std::move(peers)), _me(me), _session(session), _delay(std::max(1, delay)) {
    const size_t n = _peers.size();
    _inputs.resize(n);
    // Every player's first `delay` ticks are known to all: nothing done, while the first inputs are on their way.
    for (auto &each : _inputs)
        for (uint32_t t = 0; t < uint32_t(_delay); ++t)
            each[t] = TickInput();
    _received.assign(n, uint32_t(_delay));
    _acked.assign(n, uint32_t(_delay));
    _sentAt.assign(n, 0);
    _sentUpTo.assign(n, 0);
    _theirSums.resize(n);
    _next = uint32_t(_delay);
}

void Lockstep::give(const TickInput &in) {
    if (!canGive())
        return;
    _inputs[size_t(_me)][_next] = in;
    ++_next;
}

void Lockstep::pump(uint64_t millis) {
    net::Address from;
    std::vector<uint8_t> data;
    while (_socket.receive(from, data))
        receive(from, data);
    for (int p = 0; p < players(); ++p)
        if (p != _me && (_sentUpTo[size_t(p)] != _next || millis - _sentAt[size_t(p)] >= kResendMillis ||
                         millis < _sentAt[size_t(p)]))
            send(p, millis);
}

bool Lockstep::ready() const {
    return waitingFor() == kNone;
}

bool Lockstep::heardFromAll() const {
    for (int p = 0; p < players(); ++p)
        if (p != _me && _received[size_t(p)] <= uint32_t(_delay))
            return false;
    return true;
}

int Lockstep::waitingFor() const {
    for (int p = 0; p < players(); ++p)
        if (!_inputs[size_t(p)].contains(_taken))
            return p;
    return kNone;
}

std::vector<TickInput> Lockstep::take() {
    std::vector<TickInput> out(_peers.size());
    if (!ready())
        return out;
    for (size_t p = 0; p < _peers.size(); ++p)
        out[p] = _inputs[p].at(_taken);
    ++_taken;
    // Ours is kept until every other machine has it, to send again; the others' until played.
    uint32_t keepFrom = _taken;
    for (int p = 0; p < players(); ++p)
        if (p != _me)
            keepFrom = std::min(keepFrom, _acked[size_t(p)]);
    for (size_t p = 0; p < _peers.size(); ++p) {
        auto &each = _inputs[p];
        each.erase(each.begin(), each.lower_bound(int(p) == _me ? keepFrom : _taken));
    }
    return out;
}

void Lockstep::check(uint32_t tick, uint32_t sum) {
    _sums[tick] = sum;
    while (_sums.size() > kSumsKept)
        _sums.erase(_sums.begin());
    for (size_t p = 0; p < _peers.size(); ++p) {
        auto &theirs = _theirSums[p];
        if (const auto it = theirs.find(tick); it != theirs.end()) {
            compare(int(p), tick, it->second);
            theirs.erase(it);
        }
        // What's older than ours now can't be compared any more.
        theirs.erase(theirs.begin(), theirs.lower_bound(tick));
    }
}

void Lockstep::compare(int player, uint32_t tick, uint32_t sum) {
    const auto ours = _sums.find(tick);
    if (ours == _sums.end()) {
        // Theirs ahead of ours waits for it; one behind ours, gone from what we keep, can't be compared.
        if (_sums.empty() || tick > _sums.rbegin()->first)
            _theirSums[size_t(player)][tick] = sum;
        return;
    }
    if (ours->second != sum && !_desync)
        _desync = Desync{tick, player, ours->second, sum};
}

void Lockstep::send(int player, uint64_t millis) {
    std::vector<uint8_t> out{kMagic0, kMagic1, kVersion, kInputPacket};
    put32(out, _session);
    out.push_back(uint8_t(_me));
    out.push_back(uint8_t(players()));
    put32(out, _received[size_t(player)]);
    const uint32_t first = _acked[size_t(player)];
    const uint32_t count = std::min(_next - first, kMostInPacket);
    put32(out, first);
    out.push_back(uint8_t(count));
    const auto &ours = _inputs[size_t(_me)];
    for (uint32_t t = first; t < first + count; ++t)
        encodeInput(ours.at(t), out);
    const size_t sums = std::min(_sums.size(), kSumsSent);
    out.push_back(uint8_t(sums));
    for (auto it = std::prev(_sums.end(), std::ptrdiff_t(sums)); it != _sums.end(); ++it) {
        put32(out, it->first);
        put32(out, it->second);
    }
    _socket.send(_peers[size_t(player)], out);
    _sentAt[size_t(player)] = millis;
    _sentUpTo[size_t(player)] = _next;
}

void Lockstep::receive(const net::Address &from, const std::vector<uint8_t> &data) {
    const uint8_t *at = data.data();
    const uint8_t *end = at + data.size();
    if (data.size() < kHeaderSize || at[0] != kMagic0 || at[1] != kMagic1 || at[2] != kVersion ||
        at[3] != kInputPacket || get32(at + 4) != _session || at[9] != players()) {
        ++_ignored;
        return;
    }
    const int player = at[8];
    if (player >= players() || player == _me || _peers[size_t(player)] != from) {
        ++_ignored;
        return;
    }
    const uint32_t ack = get32(at + 10);
    const uint32_t first = get32(at + 14);
    const uint32_t count = at[18];
    at += kHeaderSize;
    // All of it read before any is taken: a damaged packet changes nothing.
    std::vector<TickInput> inputs(count);
    for (TickInput &in : inputs)
        if (!decodeInput(at, end, in)) {
            ++_ignored;
            return;
        }
    if (end - at < 1 || size_t(end - at) != 1 + size_t(at[0]) * 8 || first > _taken + kFurthestAhead) {
        ++_ignored;
        return;
    }
    const size_t sums = at[0];
    ++at;
    // They can't have what we've not given.
    _acked[size_t(player)] = std::max(_acked[size_t(player)], std::min(ack, _next));
    uint32_t &have = _received[size_t(player)];
    for (uint32_t k = 0; k < count; ++k)
        if (first + k == have) {
            _inputs[size_t(player)][have] = inputs[k];
            ++have;
        }
    for (size_t i = 0; i < sums; ++i, at += 8)
        compare(player, get32(at), get32(at + 4));
}

bool DelayedSocket::receive(net::Address &from, std::vector<uint8_t> &data) {
    const uint64_t now = _clock();
    net::Address a;
    std::vector<uint8_t> d;
    while (_inner.receive(a, d))
        _held.push_back({now + _delay, a, std::move(d)});
    if (_held.empty() || _held.front().due > now)
        return false;
    from = _held.front().from;
    data = std::move(_held.front().data);
    _held.pop_front();
    return true;
}

} // namespace reluva::strata
