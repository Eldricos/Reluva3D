// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/formats/chunk_reader.h"

#include "common/bytes.h"

namespace reluva::director {

uint8_t ChunkReader::byte() {
    const std::span<const uint8_t> b = bytes(1);
    return b.empty() ? 0 : b[0];
}

uint16_t ChunkReader::u16() {
    const std::span<const uint8_t> b = bytes(2);
    return b.empty() ? 0 : readBE16(b.data());
}

uint32_t ChunkReader::u32() {
    const std::span<const uint8_t> b = bytes(4);
    return b.empty() ? 0 : readBE32(b.data());
}

std::span<const uint8_t> ChunkReader::bytes(size_t count) {
    if (count > left()) {
        _failed = true;
        return {};
    }
    const std::span<const uint8_t> found = _data.subspan(_at, count);
    _at += count;
    return found;
}

std::string ChunkReader::text(size_t count) {
    const std::span<const uint8_t> b = bytes(count);
    return {b.begin(), b.end()};
}

void ChunkReader::seek(size_t at) {
    if (at > _data.size())
        _failed = true;
    else
        _at = at;
}

bool readPieces(std::span<const uint8_t> data, size_t at, std::vector<std::span<const uint8_t>> &out) {
    out.clear();
    ChunkReader reader(data);
    reader.seek(at);
    const size_t count = reader.u16();
    if (reader.failed() || (count + 1) * 4 > reader.left())
        return false;
    std::vector<uint32_t> starts(count + 1);
    for (uint32_t &start : starts)
        start = reader.u32();
    const std::span<const uint8_t> pieces = data.subspan(reader.at());
    for (size_t i = 0; i < count; ++i) {
        if (starts[i] > starts[i + 1] || starts[i + 1] > pieces.size())
            return false;
        out.push_back(pieces.subspan(starts[i], starts[i + 1] - starts[i]));
    }
    return true;
}

std::string pieceText(std::span<const uint8_t> piece) {
    ChunkReader reader(piece);
    return piece.empty() ? std::string() : reader.text(reader.byte());
}

} // namespace reluva::director
