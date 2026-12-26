// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/terraglyph/formats/art.h"

#include "common/bytes.h"
#include "common/text.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <string_view>
#include <system_error>

namespace reluva::terraglyph {

namespace {

constexpr uint32_t kHeaderSize = 64 * kArtBlock;
constexpr uint32_t kNameSize = 0x44; // the key, then the name in 64 bytes
constexpr uint32_t kFrameHeader = 24;
constexpr uint32_t kPlacementSize = 0x94;
constexpr uint8_t kRun = 0xf0;

// Where a room's header holds its size, its background's record, and the
// count and offset of its objects.
constexpr uint32_t kRoomSize = 0x0c;
constexpr uint32_t kRoomBackground = 0x80;
constexpr uint32_t kRoomPlacements = 0xc0;

Error readAt(const std::filesystem::path &path, uint64_t offset, size_t size, std::vector<uint8_t> &out) {
    std::ifstream in(path, std::ios::binary);
    out.resize(size);
    if (!in || !in.seekg(std::streamoff(offset)) ||
        !in.read(reinterpret_cast<char *>(out.data()), std::streamsize(size)))
        return Error::fail("can't read " + path.filename().string());
    return Error::success();
}

// Whether `size` bytes from `offset` are inside the block.
bool inside(const std::vector<uint8_t> &b, uint64_t offset, uint64_t size) {
    return offset <= b.size() && size <= b.size() - offset;
}

// A run of numbers in the block: `count` of them at `offset`, as an
// object's lists are.
Error list(const std::vector<uint8_t> &b, uint32_t count, uint32_t offset, std::vector<uint32_t> &out) {
    if (!inside(b, offset, uint64_t(count) * 4))
        return Error::fail("a list runs past its block");
    out.resize(count);
    for (uint32_t i = 0; i < count; i++)
        out[i] = readLE32(&b[offset + i * 4]);
    return Error::success();
}

std::string fixedString(const uint8_t *p, size_t size) {
    const char *s = reinterpret_cast<const char *>(p);
    return std::string(s, strnlen(s, size));
}

} // namespace

image::Image ArtFrame::toImage(bool keyed) const {
    image::Image img;
    img.w = width;
    img.h = height;
    img.rgba.resize(size_t(width) * height * 4);
    for (size_t i = 0; i < pixels.size(); i++) {
        const uint16_t v = pixels[i];
        uint8_t *p = &img.rgba[i * 4];
        p[0] = uint8_t((v >> 11) * 255 / 31);
        p[1] = uint8_t(((v >> 5) & 63) * 255 / 63);
        p[2] = uint8_t((v & 31) * 255 / 31);
        p[3] = keyed && v == 0 ? 0 : 255;
    }
    return img;
}

Error decodeArtFrame(const std::vector<uint8_t> &b, uint32_t offset, ArtFrame &out) {
    if (!inside(b, offset, kFrameHeader))
        return Error::fail("a frame is outside its block");
    out.width = readLE16(&b[offset + 4]);
    out.height = readLE16(&b[offset + 6]);
    const size_t count = size_t(out.width) * out.height;
    out.pixels.clear();
    out.pixels.reserve(count);
    // Each pixel high byte first; F0 starts a run: its length, then the
    // pixel (0x43a72d).
    size_t p = offset + kFrameHeader;
    while (out.pixels.size() < count) {
        if (p + 2 > b.size())
            return Error::fail("a frame's pixels run past its block");
        if (b[p] == kRun) {
            if (p + 4 > b.size())
                return Error::fail("a frame's pixels run past its block");
            out.pixels.insert(out.pixels.end(), b[p + 1], uint16_t(readBE16(&b[p + 2])));
            p += 4;
        } else {
            out.pixels.push_back(readBE16(&b[p]));
            p += 2;
        }
    }
    // A run may go past the last pixel, in two frames.
    out.pixels.resize(count);
    return Error::success();
}

Error ArtObject::frame(uint32_t offset, ArtFrame &out) const {
    return decodeArtFrame(data, offset, out);
}

Error ArtRoom::backgroundFrame(ArtFrame &out) const {
    return decodeArtFrame(data, background, out);
}

Error ArtFile::open(const std::filesystem::path &path) {
    _path = path;
    _rooms.clear();
    _objects.clear();
    _names.clear();
    const std::string file = path.filename().string();
    std::error_code ec;
    const uint64_t size = std::filesystem::file_size(path, ec);
    if (ec || size < kHeaderSize)
        return Error::fail(file + " is too small to be an art file");
    std::vector<uint8_t> h;
    if (Error err = readAt(path, 0, kHeaderSize, h))
        return err;

    // The rooms' blocks, then the objects', each a count and a number a
    // block: its start in the high 18 bits, its length in the low 14.
    size_t p = 0;
    for (std::vector<Block> *blocks : {&_rooms, &_objects}) {
        const uint32_t count = readLE32(&h[p]);
        if (p + 4 + uint64_t(count) * 4 > h.size())
            return Error::fail(file + ": its blocks' table runs past its header");
        for (uint32_t i = 0; i < count; i++) {
            const uint32_t v = readLE32(&h[p + 4 + i * 4]);
            Block block{v >> 14, v & 0x3fff};
            if (block.start < kHeaderSize / kArtBlock || uint64_t(block.start + block.length) * kArtBlock > size)
                return Error::fail(file + ": a block is outside the file");
            blocks->push_back(block);
        }
        p += 4 + size_t(count) * 4;
    }
    const uint32_t names = readLE32(&h[p]);
    if (p + 4 + uint64_t(names) * kNameSize > h.size())
        return Error::fail(file + ": its directory runs past its header");
    for (uint32_t i = 0; i < names; i++) {
        const uint8_t *e = &h[p + 4 + i * kNameSize];
        _names.push_back({readLE32(e), fixedString(e + 4, kNameSize - 4)});
    }
    return Error::success();
}

std::string ArtFile::nameOf(ArtKind kind, uint32_t index) const {
    for (const ArtName &n : _names)
        if (n.kind() == kind && n.index() == index)
            return n.name;
    return {};
}

const ArtName *ArtFile::find(const std::string &name) const {
    for (const ArtName &n : _names)
        if (text::equalsIgnoreCase(n.name, name))
            return &n;
    return nullptr;
}

int ArtFile::ownerOf(const ArtName &animation) const {
    const std::string tail = animation.name.substr(std::min<size_t>(animation.name.size(), 5)); // after ANIM_
    int best = -1;
    size_t bestLength = 0;
    for (uint32_t index : {animation.ownerLow(), animation.ownerLow() + 256}) {
        const std::string name = nameOf(ArtKind::kObject, index);
        if (name.size() <= 4)
            continue;
        const std::string stem = name.substr(4); // after OBJ_
        // The longest, for an object whose name begins another's.
        if (stem.size() > bestLength && text::equalsIgnoreCase(std::string_view(tail).substr(0, stem.size()), stem)) {
            best = int(index);
            bestLength = stem.size();
        }
    }
    return best;
}

std::string ArtFile::animationName(uint32_t object, uint32_t number) const {
    for (const ArtName &n : _names)
        if (n.kind() == ArtKind::kAnimation && n.number() == number && n.ownerLow() == (object & 0xff) &&
            ownerOf(n) == int(object))
            return n.name;
    return {};
}

Error ArtFile::readBlock(const Block &block, std::vector<uint8_t> &out) const {
    return readAt(_path, uint64_t(block.start) * kArtBlock, size_t(block.length) * kArtBlock, out);
}

Error ArtFile::readObject(size_t index, ArtObject &out) const {
    if (index >= _objects.size())
        return Error::fail("no object " + std::to_string(index));
    out = ArtObject{};
    if (Error err = readBlock(_objects[index], out.data))
        return err;
    const std::vector<uint8_t> &b = out.data;
    if (!inside(b, 0, 36))
        return Error::fail("object " + std::to_string(index) + "'s block is too small");
    // Its end, then four lists, each a count and where it is.
    std::vector<uint32_t> animations;
    std::vector<uint32_t> cels;
    std::vector<uint32_t> areas;
    if (Error err = list(b, readLE32(&b[4]), readLE32(&b[8]), animations))
        return err;
    if (Error err = list(b, readLE32(&b[12]), readLE32(&b[16]), cels))
        return err;
    if (Error err = list(b, readLE32(&b[20]), readLE32(&b[24]), areas))
        return err;
    if (Error err = list(b, readLE32(&b[28]), readLE32(&b[32]), out.frames))
        return err;

    for (uint32_t a : animations) {
        if (!inside(b, a, 8))
            return Error::fail("an animation is outside its block");
        ArtAnimation anim;
        const uint16_t steps = readLE16(&b[a + 4]);
        anim.flags = readLE16(&b[a + 6]);
        if (!inside(b, a + 8, uint64_t(steps) * 12))
            return Error::fail("an animation runs past its block");
        for (uint16_t s = 0; s < steps; s++) {
            const uint8_t *e = &b[a + 8 + s * 12];
            anim.steps.push_back({readLE32(e + 4) & 0xfffff, readLE32(e + 8)});
        }
        out.animations.push_back(std::move(anim));
    }
    for (uint32_t c : cels) {
        if (!inside(b, c, 8))
            return Error::fail("a picture's record is outside its block");
        ArtCel cel;
        cel.blank = readLE32(&b[c]) == 8;
        if (!cel.blank) {
            if (!inside(b, c, 16))
                return Error::fail("a picture's record is outside its block");
            cel.x = int16_t(readLE16(&b[c + 8]));
            cel.y = int16_t(readLE16(&b[c + 10]));
            cel.frame = readLE32(&b[c + 12]);
        }
        out.cels.push_back(cel);
    }
    for (uint32_t a : areas) {
        if (!inside(b, a, 16))
            return Error::fail("a hit area is outside its block");
        ArtArea area;
        const uint32_t points = readLE32(&b[a + 4]);
        area.left = int16_t(readLE16(&b[a + 8]));
        area.top = int16_t(readLE16(&b[a + 10]));
        area.width = int16_t(readLE16(&b[a + 12]));
        area.height = int16_t(readLE16(&b[a + 14]));
        if (!inside(b, a + 16, uint64_t(points) * 4))
            return Error::fail("a hit area runs past its block");
        for (uint32_t k = 0; k < points; k++)
            area.points.emplace_back(int16_t(readLE16(&b[a + 16 + k * 4])), int16_t(readLE16(&b[a + 18 + k * 4])));
        out.areas.push_back(std::move(area));
    }
    return Error::success();
}

Error ArtFile::readRoom(size_t index, ArtRoom &out) const {
    if (index >= _rooms.size())
        return Error::fail("no room " + std::to_string(index));
    out = ArtRoom{};
    if (Error err = readBlock(_rooms[index], out.data))
        return err;
    const std::vector<uint8_t> &b = out.data;
    if (!inside(b, 0, kRoomPlacements + 8))
        return Error::fail("room " + std::to_string(index) + "'s block is too small");
    out.width = readLE16(&b[kRoomSize]);
    out.height = readLE16(&b[kRoomSize + 2]);
    const uint32_t record = readLE32(&b[kRoomBackground]);
    if (!inside(b, record, 16))
        return Error::fail("room " + std::to_string(index) + "'s background is outside its block");
    out.background = readLE32(&b[record + 12]);
    const uint32_t count = readLE32(&b[kRoomPlacements]);
    const uint32_t at = readLE32(&b[kRoomPlacements + 4]);
    if (!inside(b, at, uint64_t(count) * kPlacementSize))
        return Error::fail("room " + std::to_string(index) + "'s objects run past its block");
    for (uint32_t i = 0; i < count; i++) {
        const uint8_t *e = &b[at + i * kPlacementSize];
        out.placements.push_back({fixedString(e, 64), fixedString(e + 64, 64), int16_t(readLE16(e + 132)),
                                  int16_t(readLE16(e + 134)), readLE32(e + 136)});
    }
    return Error::success();
}

} // namespace reluva::terraglyph
