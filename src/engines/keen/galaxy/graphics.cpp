// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/graphics.h"

#include "common/bytes.h"

#include <algorithm>
#include <string>
#include <utility>

namespace reluva::keen::galaxy {

namespace {

using Bytes = std::vector<uint8_t>;

constexpr uint32_t kUnused = 0xffffff;
constexpr size_t kLargest = 0x1'0000; // a chunk's; only damage asks for more
constexpr size_t kGlyphBytes = size_t(8) * ega::kPlanes;
constexpr size_t kMaskedGlyphBytes = size_t(8) * (ega::kPlanes + 1);
constexpr size_t kTileBytes = size_t(32) * ega::kPlanes;
constexpr size_t kMaskedTileBytes = size_t(32) * (ega::kPlanes + 1);
constexpr size_t kPictureEntry = 4;
constexpr size_t kSpriteEntry = 18;

// The file cut into its chunks.
class Chunks {
public:
    Chunks(std::span<const uint8_t> file, const Program &program)
        : _file(file), _offsets(program.graphicsOffsets()), _dictionary(program.graphicsDictionary()) {}

    // Every chunk used has to be in the file, one after another to its end.
    bool fit() const {
        uint32_t last = 0;
        for (const uint32_t offset : _offsets) {
            if (offset == kUnused)
                continue;
            if (offset < last || offset > _file.size())
                return false;
            last = offset;
        }
        return _offsets.front() == 0 && last == _file.size();
    }

    bool used(size_t chunk) const { return _offsets[chunk] != kUnused; }

    // A chunk as it's stored.
    std::span<const uint8_t> packed(size_t chunk) const {
        size_t next = chunk + 1;
        while (_offsets[next] == kUnused)
            ++next;
        return _file.subspan(_offsets[chunk], _offsets[next] - _offsets[chunk]);
    }

    // One that starts with its unpacked size.
    Error unpack(size_t chunk, Bytes &out) const {
        const auto data = packed(chunk);
        const size_t size = data.size() < 4 ? 0 : readLE32(data.data());
        if (size == 0 || size > kLargest)
            return fault(chunk);
        return unpackSized(chunk, data.subspan(4), size, out);
    }

    // One whose size the program knows.
    Error unpackSized(size_t chunk, std::span<const uint8_t> data, size_t size, Bytes &out) const {
        // Some are followed by 4 spare bytes, and by one where the bits end with a byte.
        constexpr size_t kSpare = 4;
        const size_t took = _dictionary.unpack(data, size, out);
        return took == 0 || data.size() - took > kSpare ? fault(chunk) : Error::success();
    }

    // Small tiles, all in one chunk, as many as there's room for: the
    // program asks for more than there are and gets nonsense for the rest.
    void unpackGlyphs(size_t chunk, size_t bytesEach, Mask mask, std::vector<Picture> &out) const {
        const auto data = packed(chunk);
        // Its last 4 bytes are spare, and would add part of another tile.
        constexpr size_t kSpare = 4;
        size_t count = 0;
        Bytes bytes;
        while (_dictionary.unpack(data.first(data.size() - std::min(data.size(), kSpare)), (count + 1) * bytesEach,
                                  bytes) != 0)
            ++count;
        _dictionary.unpack(data, count * bytesEach, bytes);
        for (size_t i = 0; i < count; ++i)
            out.push_back(
                readPicture(std::span<const uint8_t>(bytes).subspan(i * bytesEach, bytesEach), 8, 1, 8, mask));
    }

    static Error fault(size_t chunk) { return Error::fail("part " + std::to_string(chunk) + " is damaged"); }

private:
    std::span<const uint8_t> _file;
    const std::vector<uint32_t> &_offsets;
    const Dictionary &_dictionary;
};

Error readFont(std::span<const uint8_t> data, Font &out) {
    constexpr size_t kWidths = 2 + size_t(256) * 2;
    constexpr size_t kHeader = kWidths + 256;
    if (data.size() < kHeader)
        return Error::fail("");
    out.height = readLE16(data.data());
    for (size_t c = 0; c < out.glyphs.size(); ++c) {
        Font::Glyph &glyph = out.glyphs[c];
        const size_t at = readLE16(&data[2 + c * 2]);
        glyph.width = data[kWidths + c];
        const size_t rowBytes = size_t(glyph.width + 7) / 8;
        if (at > data.size() || rowBytes * size_t(out.height) > data.size() - at)
            return Error::fail("");
        for (size_t y = 0; y < size_t(out.height); ++y)
            for (size_t x = 0; x < size_t(glyph.width); ++x)
                glyph.pixels.push_back(data[at + y * rowBytes + x / 8] >> (7 - x % 8) & 1);
    }
    return Error::success();
}

// Pictures from `chunk` on, their sizes in `table`.
Error readPictures(const Chunks &chunks, size_t chunk, std::span<const uint8_t> table, Mask mask,
                   std::vector<Picture> &out) {
    const size_t planes = ega::kPlanes + (mask == Mask::kNone ? 0 : 1);
    for (; table.size() >= kPictureEntry; table = table.subspan(kPictureEntry), ++chunk) {
        const int widthBytes = readLE16(&table[0]);
        const int height = readLE16(&table[2]);
        Bytes bytes;
        Picture &picture = out.emplace_back();
        if (!chunks.used(chunk))
            continue;
        if (Error err = chunks.unpack(chunk, bytes))
            return err;
        const size_t plane = size_t(widthBytes) * size_t(height);
        if (plane == 0 || bytes.size() != plane * planes)
            return Chunks::fault(chunk);
        picture = readPicture(bytes, plane, widthBytes, height, mask);
    }
    return Error::success();
}

Error readSprites(const Chunks &chunks, size_t chunk, std::span<const uint8_t> table, std::vector<Sprite> &out) {
    for (; table.size() >= kSpriteEntry; table = table.subspan(kSpriteEntry), ++chunk) {
        const auto word = [&](size_t i) { return int(int16_t(readLE16(&table[i * 2]))); };
        std::vector<Picture> picture;
        if (Error err = readPictures(chunks, chunk, table.first(kPictureEntry), Mask::kFirst, picture))
            return err;
        out.push_back({std::move(picture[0]), word(2), word(3), word(4), word(5), word(6), word(7), word(8)});
    }
    return Error::success();
}

Error readTiles(const Chunks &chunks, size_t first, size_t count, Mask mask, std::vector<Picture> &out) {
    const size_t size = mask == Mask::kNone ? kTileBytes : kMaskedTileBytes;
    Bytes bytes;
    for (size_t chunk = first; chunk < first + count; ++chunk) {
        Picture &tile = out.emplace_back();
        if (!chunks.used(chunk))
            continue;
        if (Error err = chunks.unpackSized(chunk, chunks.packed(chunk), size, bytes))
            return err;
        tile = readPicture(bytes, 32, 2, 16, mask);
    }
    return Error::success();
}

} // namespace

int Font::measure(std::span<const uint8_t> text) const {
    int width = 0;
    for (const uint8_t c : text)
        width += glyphs[c].width;
    return width;
}

Error readGraphics(std::span<const uint8_t> file, const Program &program, Graphics &out) {
    out = {};
    const GraphicsLayout &layout = program.layout();
    const Chunks chunks(file, program);
    if (!chunks.fit())
        return Error::fail("it doesn't match the program");
    std::array<Bytes, 3> tables; // the pictures' sizes, the masked ones' and the sprites'
    for (size_t i = 0; i < tables.size(); ++i)
        if (Error err = chunks.unpack(i, tables[i]))
            return err;
    const size_t masked = Graphics::kFirstPicture + tables[0].size() / kPictureEntry;
    const size_t sprites = masked + tables[1].size() / kPictureEntry;
    if (sprites + tables[2].size() / kSpriteEntry != layout.glyphs)
        return Error::fail("it doesn't match the program");

    for (size_t i = 0; i < Graphics::kFonts; ++i) {
        Bytes bytes;
        if (Error err = chunks.unpack(Graphics::kFirstFont + i, bytes))
            return err;
        if (readFont(bytes, out.fonts.emplace_back()))
            return Chunks::fault(Graphics::kFirstFont + i);
    }
    if (Error err = readPictures(chunks, Graphics::kFirstPicture, tables[0], Mask::kNone, out.pictures))
        return err;
    if (Error err = readPictures(chunks, masked, tables[1], Mask::kFirst, out.pictures))
        return err;
    out.maskedPictures = sprites - masked;
    if (Error err = readSprites(chunks, sprites, tables[2], out.sprites))
        return err;
    chunks.unpackGlyphs(layout.glyphs, kGlyphBytes, Mask::kNone, out.glyphs);
    chunks.unpackGlyphs(layout.glyphs + 1, kMaskedGlyphBytes, Mask::kFirst, out.maskedGlyphs);
    if (Error err = readTiles(chunks, layout.tiles, layout.tileCount, Mask::kNone, out.tiles))
        return err;
    const size_t maskedTiles = layout.tiles + layout.tileCount;
    if (Error err = readTiles(chunks, maskedTiles, layout.maskedCount, Mask::kFirst, out.maskedTiles))
        return err;

    for (size_t i = 0; i < layout.extras.size(); ++i) {
        Extra &extra = out.extras.emplace_back();
        extra.chunk = maskedTiles + layout.maskedCount + i;
        extra.kind = layout.extras[i];
        if (Error err = chunks.unpack(extra.chunk, extra.bytes))
            return err;
    }
    return Error::success();
}

Error readLetters(std::span<const uint8_t> chunk, Picture &out) {
    constexpr uint16_t kLineEnd = 0xffff;
    out = {};
    const Error damaged = Error::fail("the letters are damaged");
    if (chunk.size() < 4)
        return damaged;
    const size_t height = readLE16(&chunk[0]);
    const size_t width = readLE16(&chunk[2]);
    if (chunk.size() < 4 + height * 2)
        return damaged;
    Picture picture{int(width), int(height), {}};
    picture.pixels.reserve(width * height);
    for (size_t y = 0; y < height; ++y) {
        // Runs of black and white in turn, the first black.
        uint8_t color = 0;
        size_t x = 0;
        for (size_t at = readLE16(&chunk[4 + y * 2]);; at += 2, color ^= ega::kColors - 1) {
            if (at + 2 > chunk.size())
                return damaged;
            const size_t run = readLE16(&chunk[at]);
            if (run == kLineEnd)
                break;
            if (run > width - x)
                return damaged;
            picture.pixels.insert(picture.pixels.end(), run, color);
            x += run;
        }
        picture.pixels.insert(picture.pixels.end(), width - x, 0);
    }
    out = std::move(picture);
    return Error::success();
}

Error readStars(std::span<const uint8_t> chunk, std::vector<Star> &out) {
    constexpr size_t kStars = 4000;
    out.clear();
    if (chunk.size() != kStars * 8)
        return Error::fail("the stars are damaged");
    // A list of each: across, its speed, down, its speed (0xf5df).
    const auto word = [&](size_t list, size_t star) { return readLE16(&chunk[(list * kStars + star) * 2]); };
    for (size_t i = 0; i < kStars; ++i)
        out.push_back({word(0, i), word(2, i), int16_t(word(1, i)), int16_t(word(3, i))});
    return Error::success();
}

Error readDemo(std::span<const uint8_t> chunk, Demo &out) {
    constexpr size_t kHeader = 4;
    out = {};
    if (chunk.size() < kHeader)
        return Error::fail("the recording is damaged");
    const size_t size = readLE16(&chunk[2]);
    if (size % 2 || size > chunk.size() - kHeader)
        return Error::fail("the recording is damaged");
    out.level = readLE16(&chunk[0]);
    for (size_t at = kHeader; at < kHeader + size; at += 2)
        out.keys.push_back({chunk[at], chunk[at + 1]});
    return Error::success();
}

std::vector<uint8_t> packDemo(const Demo &demo) {
    std::vector<uint8_t> out;
    for (const size_t word : {size_t(demo.level), demo.keys.size() * 2}) {
        out.push_back(uint8_t(word));
        out.push_back(uint8_t(word >> 8));
    }
    for (const Demo::Keys &keys : demo.keys) {
        out.push_back(keys.steps);
        out.push_back(keys.held);
    }
    return out;
}

void Demo::add(uint8_t held) {
    constexpr uint8_t kMostSteps = 255;
    if (!keys.empty() && keys.back().held == held && keys.back().steps < kMostSteps)
        ++keys.back().steps;
    else
        keys.push_back({1, held});
}

} // namespace reluva::keen::galaxy
