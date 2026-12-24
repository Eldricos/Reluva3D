// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/xwing/formats/music.h"

#include "audio/vima.h"
#include "common/bytes.h"

#include <algorithm>
#include <cstring>

namespace reluva::xwing {

namespace {

bool isTag(const uint8_t *p, const char (&tag)[5]) {
    return std::memcmp(p, tag, 4) == 0;
}

struct Block {
    uint8_t codec = 0;
    uint32_t unpacked = 0;
    const uint8_t *data = nullptr;
    uint32_t size = 0;
};

// The file's blocks (0x57cee0): a table of them, the codecs' names, and
// the blocks themselves, one after the other to the file's end.
bool findBlocks(const std::vector<uint8_t> &data, std::vector<Block> &out) {
    constexpr size_t kHeader = 6;
    constexpr size_t kEntry = 9;
    if (data.size() < kHeader || !isTag(data.data(), "MCMP"))
        return false;
    const size_t count = readBE16(&data[4]);
    size_t at = kHeader + count * kEntry;
    if (data.size() < at + 2)
        return false;
    const size_t names = readBE16(&data[at]);
    at += 2 + names;
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *e = &data[kHeader + i * kEntry];
        const uint32_t size = readBE32(e + 5);
        if (at > data.size() || size > data.size() - at)
            return false;
        out.push_back({e[0], readBE32(e + 1), data.data() + at, size});
        at += size;
    }
    return at == data.size();
}

} // namespace

Error parseMusic(const std::vector<uint8_t> &data, Music &out, bool withSound) {
    constexpr size_t kMapStart = 16; // past "iMUS", its size, "MAP " and its
    constexpr uint32_t kMaxBlock = 1 << 16;
    out = Music();
    std::vector<Block> blocks;
    if (!findBlocks(data, blocks))
        return Error::fail("not music, or cut short");
    if (blocks.empty() || blocks[0].codec != 0 || blocks[0].size < kMapStart || !isTag(blocks[0].data, "iMUS") ||
        !isTag(blocks[0].data + 8, "MAP "))
        return Error::fail("it doesn't start with a map");
    const uint8_t *head = blocks[0].data;
    const size_t mapSize = readBE32(head + 12);
    if (mapSize > blocks[0].size - kMapStart || blocks[0].size - kMapStart - mapSize != 8 ||
        !isTag(head + kMapStart + mapSize, "DATA"))
        return Error::fail("its map is cut short");

    Music music;
    size_t frameBytes = 0;
    // Places in it are counted in bytes from the start of the file unpacked.
    auto frame = [&](uint32_t at) { return size_t(at - std::min(at, blocks[0].size)) / frameBytes; };
    const uint8_t *p = head + kMapStart;
    const uint8_t *end = p + mapSize;
    while (p != end) {
        if (end - p < 8)
            return Error::fail("its map is damaged");
        const uint8_t *tag = p;
        const uint32_t size = readBE32(p + 4);
        p += 8;
        if (size > size_t(end - p))
            return Error::fail("its map is damaged");
        if (isTag(tag, "FRMT") && size >= 20) {
            const uint32_t bits = readBE32(p + 8);
            const uint32_t rate = readBE32(p + 12);
            const uint32_t channels = readBE32(p + 16);
            if (bits != 16 || rate == 0 || rate > 192000 || channels < 1 || channels > 2)
                return Error::fail("its sound isn't of a kind Reluva plays");
            music.sound.rate = int(rate);
            music.sound.channels = int(channels);
            frameBytes = size_t(channels) * 2;
        } else if (frameBytes == 0) {
            return Error::fail("its map doesn't start with the sound's format");
        } else if (isTag(tag, "REGN") && size >= 8) {
            music.regions.push_back({frame(readBE32(p)), readBE32(p + 4) / frameBytes});
        } else if (isTag(tag, "JUMP") && size >= 16) {
            music.jumps.push_back(
                {frame(readBE32(p)), frame(readBE32(p + 4)), int(readBE32(p + 8)), int(readBE32(p + 12))});
        } else if (isTag(tag, "TEXT") && size >= 4) {
            const std::string text(reinterpret_cast<const char *>(p) + 4, size - 4);
            music.marks.push_back({frame(readBE32(p)), text.c_str()});
        }
        p += size;
    }
    if (frameBytes == 0)
        return Error::fail("its map has no format");

    for (size_t i = 1; i < blocks.size(); ++i) {
        const Block &b = blocks[i];
        if (b.codec != 1 || b.unpacked > kMaxBlock || b.unpacked % frameBytes != 0 ||
            audio::vimaChannels(b.data, b.size) != music.sound.channels)
            return Error::fail("block " + std::to_string(i) + " isn't VIMA sound");
        if (withSound && !audio::decodeVima(b.data, b.size, b.unpacked / frameBytes, music.sound.samples))
            return Error::fail("block " + std::to_string(i) + " doesn't decode");
    }
    out = std::move(music);
    return Error::success();
}

} // namespace reluva::xwing
