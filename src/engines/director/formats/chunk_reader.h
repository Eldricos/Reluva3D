// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::director {

/**
 * What a chunk holds, read in order: big-endian, whatever the machine its
 * file was made on. Past the end a number is 0, and failed() is set and
 * stays so: a reader can take a whole record and ask once.
 */
class ChunkReader {
public:
    /** Over `data`, which has to outlive it. */
    explicit ChunkReader(std::span<const uint8_t> data) : _data(data) {}

    /** The next number. */
    ///@{
    uint8_t byte();
    uint16_t u16();
    int16_t s16() { return int16_t(u16()); }
    uint32_t u32();
    int32_t s32() { return int32_t(u32()); }
    ///@}
    /** The next `count` bytes; none, and failed(), if there aren't as many. */
    std::span<const uint8_t> bytes(size_t count);
    /** The same as text, in the character set of the machine it was written on. */
    std::string text(size_t count);
    /** Goes to a place counted from the start. */
    void seek(size_t at);
    /** Passes over the next `count` bytes. */
    void skip(size_t count) { bytes(count); }

    /** Where it is, and how much is left. */
    ///@{
    size_t at() const { return _at; }
    size_t left() const { return _data.size() - _at; }
    ///@}
    /** Whether more has been asked for than there is. */
    bool failed() const { return _failed; }

private:
    std::span<const uint8_t> _data;
    size_t _at = 0;
    bool _failed = false;
};

/**
 * The list of pieces that a member's common part and a movie's list of casts
 * are kept in: how many, where each starts, then the pieces.
 * @param at Where in `data` the list begins.
 * @return False if it is damaged.
 */
bool readPieces(std::span<const uint8_t> data, size_t at, std::vector<std::span<const uint8_t>> &out);

/** The text of a piece with its length in the first byte; empty for an empty piece. */
std::string pieceText(std::span<const uint8_t> piece);

} // namespace reluva::director
