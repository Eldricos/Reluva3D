// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Maxis's texture files (docs/engines/sparkal/games/streets/formats/textures.md).

#include "engines/sparkal/formats/textures.h"

#include "common/bytes.h"
#include "common/stream.h"

#include <string>
#include <utility>

namespace reluva::sparkal {

namespace {

constexpr size_t kHeader = 16;
constexpr size_t kEntry = 12; // its width, its height, and 4 bytes left as they were in memory

} // namespace

Error TextureFile::open(const std::filesystem::path &path) {
    std::vector<uint8_t> bytes;
    if (!readFile(path, bytes))
        return Error::fail("can't read " + path.string());
    return read(bytes);
}

Error TextureFile::read(const std::vector<uint8_t> &bytes) {
    *this = TextureFile();
    if (bytes.size() < kHeader || readLE32(bytes.data()) != bytes.size() || readLE32(bytes.data() + 4) != 0)
        return Error::fail("not a Maxis texture file (its length isn't the first thing in it)");
    const uint32_t count = readLE32(bytes.data() + 8);
    if (readLE32(bytes.data() + 12) != count || (bytes.size() - kHeader) / kEntry < count)
        return Error::fail("its count of pictures doesn't fit the file");
    size_t at = kHeader + size_t(count) * kEntry;
    for (uint32_t i = 0; i < count; i++) {
        const std::string which = "picture " + std::to_string(i);
        const uint8_t *entry = bytes.data() + kHeader + size_t(i) * kEntry;
        if (bytes.size() - at < 12 || readLE32(bytes.data() + at) != readLE32(entry) ||
            readLE32(bytes.data() + at + 4) != readLE32(entry + 4))
            return Error::fail(which + "'s size isn't the one the list gives");
        const uint32_t width = readLE32(entry);
        const uint32_t height = readLE32(entry + 4);
        if (width == 0 || height == 0 || width > 4096 || height > 4096)
            return Error::fail(which + " is " + std::to_string(width) + " by " + std::to_string(height));
        at += 12;
        const size_t rows = at;
        const size_t pixels = rows + size_t(height) * 4;
        const size_t size = size_t(width) * height;
        if (bytes.size() < pixels || bytes.size() - pixels < size)
            return Error::fail(which + " runs past the end of the file");
        Texture t;
        t.width = int(width);
        t.height = int(height);
        t.pixels.reserve(size);
        // Each row where its offset says, from the first pixel.
        for (uint32_t y = 0; y < height; y++) {
            const uint32_t offset = readLE32(bytes.data() + rows + size_t(y) * 4);
            if (offset > size - width)
                return Error::fail(which + "'s row " + std::to_string(y) + " is past its pixels");
            const uint8_t *row = bytes.data() + pixels + offset;
            t.pixels.insert(t.pixels.end(), row, row + width);
        }
        at = pixels + size;
        _textures.push_back(std::move(t));
    }
    if (at != bytes.size())
        return Error::fail("bytes are left after the last picture");
    return Error::success();
}

} // namespace reluva::sparkal
