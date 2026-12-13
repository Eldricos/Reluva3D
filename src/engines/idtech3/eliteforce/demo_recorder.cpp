// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/idtech3/eliteforce/demo_recorder.h"

#include "engines/idtech3/eliteforce/net_fields.h"

#include <algorithm>
#include <cstring>

namespace reluva::idtech3::eliteforce {

namespace {

// Server message opcodes (Quake III's numbers).
constexpr uint32_t kSvcGamestate = 2;
constexpr uint32_t kSvcConfigstring = 3;
constexpr uint32_t kSvcBaseline = 4;
constexpr uint32_t kSvcServerCommand = 5;
constexpr uint32_t kSvcSnapshot = 7;

void putWord(std::vector<uint8_t> &out, int32_t v) {
    uint8_t b[4];
    std::memcpy(b, &v, 4);
    out.insert(out.end(), b, b + 4);
}

} // namespace

std::vector<uint8_t> DemoRecorder::gamestate(const std::map<int32_t, std::string> &configstrings,
                                             const std::map<int32_t, std::vector<uint8_t>> &baselines,
                                             int32_t commandSequence, int32_t clientNum, int32_t checksumFeed) {
    _baselines = baselines;
    _commandsWritten = commandSequence;
    _haveLast = false;
    _lastPlayer.clear();
    _lastEntities.clear();
    wire::MessageWriter w = _protocol.writer();
    // Keyed protocols' messages start with the last client command the
    // server has, which a demo has none of.
    if (_protocol.keyed)
        w.longValue(0);
    w.byte(kSvcGamestate);
    w.longValue(commandSequence);
    for (const auto &[index, text] : configstrings) {
        if (text.empty())
            continue;
        w.byte(kSvcConfigstring);
        w.shortValue(index);
        w.bigString(text);
    }
    static const std::vector<uint8_t> kNone;
    for (const auto &[number, state] : _baselines) {
        w.byte(kSvcBaseline);
        _protocol.writeEntityDelta(w, kNone, state, true);
    }
    if (_protocol.serverEnd >= 0) {
        w.byte(uint32_t(_protocol.serverEnd));
        w.longValue(clientNum);
    } else {
        w.byte(0);
    }
    w.longValue(checksumFeed);
    return frame(w);
}

std::vector<uint8_t> DemoRecorder::snapshot(const GameHost::Snapshot &snap, const std::vector<std::string> &commands) {
    wire::MessageWriter w = _protocol.writer();
    if (_protocol.keyed)
        w.longValue(0);
    // Those the client game has with this snapshot, which may be fewer
    // than have come.
    const int32_t upTo = std::min(snap.serverCommandSequence, int32_t(commands.size()));
    for (; _commandsWritten < upTo; ++_commandsWritten) {
        w.byte(kSvcServerCommand);
        w.longValue(_commandsWritten + 1);
        w.string(commands[size_t(_commandsWritten)]);
    }
    std::map<int32_t, std::vector<uint8_t>> entities;
    for (const std::vector<uint8_t> &e : snap.entities) {
        int32_t number = 0;
        if (e.size() >= 4)
            std::memcpy(&number, e.data(), 4);
        entities[number] = e;
    }
    w.byte(kSvcSnapshot);
    if (!_protocol.keyed)
        w.longValue(0);
    w.longValue(snap.serverTime);
    // Each a change from the message before, which a player keeps.
    w.byte(_haveLast ? 1 : 0);
    w.byte(uint32_t(snap.snapFlags));
    w.byte(uint32_t(snap.areaMask.size()));
    w.data(snap.areaMask.data(), snap.areaMask.size());
    static const std::vector<uint8_t> kNone;
    _protocol.writePlayerDelta(w, _haveLast ? _lastPlayer : kNone, snap.playerState);
    static const std::map<int32_t, std::vector<uint8_t>> kNoEntities;
    const auto &before = _haveLast ? _lastEntities : kNoEntities;
    auto o = before.begin();
    auto n = entities.begin();
    while (o != before.end() || n != entities.end()) {
        if (n != entities.end() && (o == before.end() || n->first < o->first)) {
            const auto base = _baselines.find(n->first);
            _protocol.writeEntityDelta(w, base != _baselines.end() ? base->second : kNone, n->second, true);
            ++n;
        } else if (o != before.end() && (n == entities.end() || o->first < n->first)) {
            _protocol.writeEntityRemoved(w, o->first);
            ++o;
        } else {
            _protocol.writeEntityDelta(w, o->second, n->second, false);
            ++o;
            ++n;
        }
    }
    w.bits(uint32_t(kNoEntity), kEntityNumberBits);
    _haveLast = true;
    _lastPlayer = snap.playerState;
    _lastEntities = std::move(entities);
    return frame(w);
}

std::vector<uint8_t> DemoRecorder::end() {
    std::vector<uint8_t> out;
    putWord(out, -1);
    putWord(out, -1);
    return out;
}

std::vector<uint8_t> DemoRecorder::frame(wire::MessageWriter &w) {
    if (_protocol.serverEnd >= 0)
        w.byte(uint32_t(_protocol.serverEnd));
    const std::vector<uint8_t> bytes = w.bytes();
    std::vector<uint8_t> out;
    putWord(out, ++_sequence);
    putWord(out, int32_t(bytes.size()));
    out.insert(out.end(), bytes.begin(), bytes.end());
    return out;
}

} // namespace reluva::idtech3::eliteforce
