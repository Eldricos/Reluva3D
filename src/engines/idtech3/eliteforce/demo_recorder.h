// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/idtech3/eliteforce/game_host.h"
#include "engines/idtech3/eliteforce/net_protocol.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace reluva::idtech3::eliteforce {

/**
 * Writes a recorded match (.efdemo, .dm_15) in the form the original's
 * `record` does and NetClient plays: each message after its sequence
 * number and length, in the protocol's Huffman code and unkeyed, ending
 * with -1 -1. The messages are made again from what the client game is
 * given, whether the server is ours or another's: a game state, then each
 * snapshot with the server commands before it
 * (docs/engines/idtech3/games/stvef/systems/network.md).
 */
class DemoRecorder {
public:
    explicit DemoRecorder(const NetProtocol &protocol) : _protocol(protocol) {}

    /// The level as the client game has it, starting the file or a new
    /// level in it; the next snapshot is written whole.
    /// @param baselines entity states by number, which the snapshots'
    ///        new entities are written as changes from
    /// @param commandSequence the last server command the client game has
    /// @param clientNum the player's number (Quake III's game state only)
    /// @return the message, framed for the file
    std::vector<uint8_t> gamestate(const std::map<int32_t, std::string> &configstrings,
                                   const std::map<int32_t, std::vector<uint8_t>> &baselines, int32_t commandSequence,
                                   int32_t clientNum, int32_t checksumFeed);
    /// A snapshot, after the server commands up to its
    /// serverCommandSequence not yet written; a change from the last
    /// snapshot written.
    /// @param commands all the server commands, by sequence from 1
    /// @return the message, framed for the file
    std::vector<uint8_t> snapshot(const GameHost::Snapshot &snap, const std::vector<std::string> &commands);
    /// The two -1 words that end the file.
    static std::vector<uint8_t> end();

private:
    std::vector<uint8_t> frame(wire::MessageWriter &w);

    const NetProtocol &_protocol;
    std::map<int32_t, std::vector<uint8_t>> _baselines;
    int32_t _sequence = 0; // the last message's
    int32_t _commandsWritten = 0;
    bool _haveLast = false;
    std::vector<uint8_t> _lastPlayer;
    std::map<int32_t, std::vector<uint8_t>> _lastEntities;
};

} // namespace reluva::idtech3::eliteforce
