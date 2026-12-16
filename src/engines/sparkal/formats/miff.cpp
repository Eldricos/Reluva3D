// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Maxis's MIFF files (docs/engines/sparkal/games/streets/formats/miff.md).

#include "engines/sparkal/formats/miff.h"

#include "common/bytes.h"
#include "common/stream.h"
#include "common/text.h"

#include <algorithm>
#include <utility>

namespace reluva::sparkal {

namespace {

constexpr size_t kHeader = 28; // as the program reads it (0x512530)
constexpr size_t kChunkHeader = 8;

} // namespace

std::string miffTag(const uint8_t *bytes) {
    return {char(bytes[3]), char(bytes[2]), char(bytes[1]), char(bytes[0])};
}

Error MiffFile::open(const std::filesystem::path &path) {
    std::vector<uint8_t> bytes;
    if (!readFile(path, bytes))
        return Error::fail("can't read " + path.string());
    return read(bytes);
}

Error MiffFile::read(const std::vector<uint8_t> &bytes) {
    *this = MiffFile();
    if (bytes.size() < kHeader || std::string_view(reinterpret_cast<const char *>(bytes.data()), 4) != "MIFF")
        return Error::fail("not a MIFF file (it doesn't start with MIFF)");
    if (readLE32(bytes.data() + 20) != bytes.size())
        return Error::fail("its header's length isn't the file's");
    _family = miffTag(bytes.data() + 8);
    _kind = miffTag(bytes.data() + 12);
    size_t at = kHeader;
    while (at < bytes.size()) {
        if (bytes.size() - at < kChunkHeader)
            return Error::fail("a chunk's header cut off at the end");
        const uint32_t size = readLE32(bytes.data() + at + 4);
        if (size < kChunkHeader || size > bytes.size() - at)
            return Error::fail("chunk " + std::to_string(_chunks.size()) + " (" + miffTag(bytes.data() + at) +
                               ") gives a length of " + std::to_string(size));
        MiffChunk c;
        c.tag = miffTag(bytes.data() + at);
        c.data.assign(bytes.begin() + std::ptrdiff_t(at + kChunkHeader), bytes.begin() + std::ptrdiff_t(at + size));
        _chunks.push_back(std::move(c));
        at += size;
    }
    return Error::success();
}

const MiffChunk *MiffFile::chunk(std::string_view tag) const {
    for (const MiffChunk &c : _chunks)
        if (c.tag == tag)
            return &c;
    return nullptr;
}

std::optional<int32_t> MiffFile::number(std::string_view tag) const {
    const MiffChunk *c = chunk(tag);
    if (!c || c->data.size() != 4)
        return std::nullopt;
    return int32_t(readLE32(c->data.data()));
}

std::string MiffFile::text(std::string_view tag) const {
    const MiffChunk *c = chunk(tag);
    if (!c)
        return {};
    const auto end = std::find(c->data.begin(), c->data.end(), uint8_t(0));
    return text::windows1252ToUtf8(std::string(c->data.begin(), end));
}

} // namespace reluva::sparkal
