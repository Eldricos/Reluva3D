// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "video/svq1.h"

#include "common/bytes.h"
#include "video/svq1_tables.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <iterator>

namespace reluva::svq1 {

namespace {

enum FrameType { kIntraFrame, kInterFrame, kDroppableFrame };
enum BlockType { kOneVector, kFourVectors, kIntraBlock, kSkipped };

constexpr int kBlock = 16;
constexpr int kTopLevel = 5;

struct Size {
    int width;
    int height;
};
constexpr Size kLevels[kTopLevel + 1] = {{4, 2}, {4, 4}, {8, 4}, {8, 8}, {16, 8}, {16, 16}};
// The picture sizes a frame may name by number; 7 is one it spells out.
constexpr Size kPictureSizes[7] = {{160, 120}, {128, 96}, {176, 144}, {352, 288}, {704, 576}, {240, 180}, {320, 240}};
constexpr uint32_t kOtherSize = 7;

const int8_t *const kIntraVectors[4] = {kIntraVectors0, kIntraVectors1, kIntraVectors2, kIntraVectors3};
const int8_t *const kInterVectors[4] = {kInterVectors0, kInterVectors1, kInterVectors2, kInterVectors3};

int wholeBlocks(int size) {
    return (size + kBlock - 1) / kBlock * kBlock;
}

/** Bits, the highest of each byte first. Past the end they are 0, and ended() says so. */
class BitReader {
public:
    BitReader(const uint8_t *data, size_t size) : _data(data), _bits(size * 8) {}

    uint32_t bit() {
        const size_t at = _at++;
        return at < _bits ? (_data[at >> 3] >> (7 - (at & 7))) & 1 : 0;
    }
    uint32_t bits(int n) {
        uint32_t v = 0;
        while (n-- > 0)
            v = v << 1 | bit();
        return v;
    }
    bool ended() const { return _at > _bits; }

private:
    const uint8_t *_data;
    size_t _bits;
    size_t _at = 0;
};

/** A table's codes as a tree, walked a bit at a time. */
class CodeTree {
public:
    CodeTree(const Code *codes, int count, int first) : _nodes(1) {
        for (int i = 0; i < count; ++i) {
            size_t at = 0;
            for (int b = codes[i].length - 1; b >= 0; --b) {
                const int side = (codes[i].bits >> b) & 1;
                if (!_nodes[at].next[side]) {
                    _nodes[at].next[side] = uint16_t(_nodes.size());
                    _nodes.emplace_back();
                }
                at = _nodes[at].next[side];
            }
            _nodes[at].value = int16_t(first + i);
        }
    }

    /** The next value; false on bits no code starts with. */
    bool read(BitReader &in, int &value) const {
        size_t at = 0;
        do {
            at = _nodes[at].next[in.bit()];
            if (!at)
                return false;
        } while (_nodes[at].next[0] || _nodes[at].next[1]);
        value = _nodes[at].value;
        return true;
    }

private:
    struct Node {
        uint16_t next[2] = {0, 0};
        int16_t value = 0;
    };
    std::vector<Node> _nodes;
};

struct Trees {
    CodeTree interMean{kInterMeanCodes, 512, -256};
    CodeTree intraMean{kIntraMeanCodes, 256, 0};
    CodeTree motion{kMotionCodes, 64, -32};
    CodeTree block{kBlockCodes, 4, 0};
    std::vector<CodeTree> intraStages;
    std::vector<CodeTree> interStages;

    Trees() {
        for (int level = 0; level <= kTopLevel; ++level) {
            intraStages.emplace_back(kIntraStageCodes[level], 8, -1);
            interStages.emplace_back(kInterStageCodes[level], 8, -1);
        }
    }
};

const Trees &trees() {
    static const Trees kTrees;
    return kTrees;
}

struct Motion {
    int x = 0;
    int y = 0;
};

int median(int a, int b, int c) {
    return std::max(std::min(a, b), std::min(std::max(a, b), c));
}

/** Decodes one plane, over a copy of the reference's when there is one. */
class PlaneDecoder {
public:
    PlaneDecoder(BitReader &in, uint8_t *pixels, const uint8_t *reference, int width, int height)
        : _in(in), _pixels(pixels), _reference(reference), _width(width), _height(height) {}

    bool intraFrame() {
        for (int y = 0; y < _height; y += kBlock)
            for (int x = 0; x < _width; x += kBlock)
                if (!vectors(x, y, true))
                    return false;
        return true;
    }

    bool interFrame() {
        // The vectors of the 8x8 blocks: the row above, and the two being read.
        const size_t across = size_t(_width) / 8;
        _rows.assign(3, std::vector<Motion>(across + 1));
        for (int y = 0; y < _height; y += kBlock) {
            for (int x = 0; x < _width; x += kBlock)
                if (!interBlock(x, y))
                    return false;
            _rows[0] = _rows[2];
        }
        return true;
    }

private:
    struct Part {
        int x;
        int y;
        int level;
    };

    bool interBlock(int x, int y) {
        int type = kSkipped;
        if (!trees().block.read(_in, type))
            return false;
        if (type == kSkipped || type == kIntraBlock) {
            setMotion(x, {}, kBlock / 8);
            if (type == kIntraBlock)
                return vectors(x, y, true);
            for (int row = 0; row < kBlock; ++row)
                std::memcpy(at(x, y + row), _reference + size_t(y + row) * size_t(_width) + x, kBlock);
            return true;
        }
        const size_t c = size_t(x) / 8;
        const Motion left = c ? _rows[1][c - 1] : Motion{};
        const Motion leftBelow = c ? _rows[2][c - 1] : Motion{};
        const bool first = y == 0;
        const Motion above = first ? Motion{} : _rows[0][c];
        const Motion aboveNext = first ? Motion{} : _rows[0][c + 1];
        const Motion aboveRight = first || x + kBlock >= _width ? Motion{} : _rows[0][c + 2];
        Motion m;
        if (type == kOneVector) {
            if (!motion(left, above, aboveRight, first, m))
                return false;
            setMotion(x, m, 2);
            move(x, y, kBlock, m);
            return vectors(x, y, false);
        }
        Motion &m1 = _rows[1][c];
        Motion &m2 = _rows[1][c + 1];
        Motion &m3 = _rows[2][c];
        Motion &m4 = _rows[2][c + 1];
        if (!motion(left, above, aboveRight, first, m1) || !motion(m1, aboveNext, aboveRight, first, m2) ||
            !motion(leftBelow, m1, m2, false, m3) || !motion(m3, m1, m2, false, m4))
            return false;
        move(x, y, 8, m1);
        move(x + 8, y, 8, m2);
        move(x, y + 8, 8, m3);
        move(x + 8, y + 8, 8, m4);
        return vectors(x, y, false);
    }

    uint8_t *at(int x, int y) { return _pixels + size_t(y) * size_t(_width) + x; }

    void setMotion(int x, Motion m, int count) {
        for (int i = 0; i < count; ++i) {
            _rows[1][size_t(x / 8 + i)] = m;
            _rows[2][size_t(x / 8 + i)] = m;
        }
    }

    // A vector's parts wrap round to stay within -32 to 31 (0x66837fa0).
    static int wrapped(int v) { return ((v + 32) & 63) - 32; }

    /** The next vector, predicted from its neighbours; on the first row from the left one alone. */
    bool motion(Motion left, Motion above, Motion right, bool leftOnly, Motion &out) {
        int dx = 0;
        int dy = 0;
        if (!trees().motion.read(_in, dx) || !trees().motion.read(_in, dy))
            return false;
        const Motion guess =
            leftOnly ? left : Motion{median(left.x, above.x, right.x), median(left.y, above.y, right.y)};
        out = {wrapped(guess.x + dx), wrapped(guess.y + dy)};
        return true;
    }

    /** Copies a square from the reference, moved by a vector of half pixels. */
    void move(int x, int y, int size, Motion m) {
        const int fromX = x + (m.x >> 1);
        const int fromY = y + (m.y >> 1);
        const int halfX = m.x & 1;
        const int halfY = m.y & 1;
        // Outside the plane its edge goes on.
        const auto from = [&](int px, int py) {
            return int(_reference[size_t(std::clamp(py, 0, _height - 1)) * size_t(_width) +
                                  size_t(std::clamp(px, 0, _width - 1))]);
        };
        for (int row = 0; row < size; ++row) {
            uint8_t *out = at(x, y + row);
            for (int i = 0; i < size; ++i) {
                const int px = fromX + i;
                const int py = fromY + row;
                if (halfX && halfY)
                    out[i] =
                        uint8_t((from(px, py) + from(px + 1, py) + from(px, py + 1) + from(px + 1, py + 1) + 2) >> 2);
                else if (halfX || halfY)
                    out[i] = uint8_t((from(px, py) + from(px + halfX, py + halfY) + 1) >> 1);
                else
                    out[i] = uint8_t(from(px, py));
            }
        }
    }

    /** Reads what's drawn in, or over, a 16x16 block. */
    bool vectors(int x, int y, bool intra) {
        // All of a level's parts come before any of the next one's.
        std::array<Part, 64> queue;
        size_t end = 0;
        queue[end++] = {x, y, kTopLevel};
        size_t next = 0;
        while (next < end) {
            const Part part = queue[next++];
            if (part.level > 0 && _in.bit()) {
                const Size half = kLevels[part.level - 1];
                const bool sideBySide = half.width < kLevels[part.level].width;
                queue[end++] = {part.x, part.y, part.level - 1};
                queue[end++] = {part.x + (sideBySide ? half.width : 0), part.y + (sideBySide ? 0 : half.height),
                                part.level - 1};
                continue;
            }
            if (!drawPart(part, intra))
                return false;
        }
        return !_in.ended();
    }

    bool drawPart(const Part &part, bool intra) {
        const Size size = kLevels[part.level];
        int stages = 0;
        if (!(intra ? trees().intraStages : trees().interStages)[size_t(part.level)].read(_in, stages))
            return false;
        if (stages < 0) {
            if (intra)
                for (int row = 0; row < size.height; ++row)
                    std::memset(at(part.x, part.y + row), 0, size_t(size.width));
            return true;
        }
        if (stages > 0 && part.level > 3)
            return false;
        int mean = 0;
        if (!(intra ? trees().intraMean : trees().interMean).read(_in, mean))
            return false;
        const int area = size.width * size.height;
        int sum[64];
        if (stages > 0) {
            std::fill_n(sum, area, mean);
            const int8_t *book = (intra ? kIntraVectors : kInterVectors)[part.level];
            for (int stage = 0; stage < stages; ++stage) {
                const int8_t *vector = book + (stage * 16 + int(_in.bits(4))) * area;
                for (int i = 0; i < area; ++i)
                    sum[i] += vector[i];
            }
        }
        for (int row = 0; row < size.height; ++row) {
            uint8_t *out = at(part.x, part.y + row);
            for (int i = 0; i < size.width; ++i) {
                const int add = stages > 0 ? sum[row * size.width + i] : mean;
                out[i] = uint8_t(std::clamp(intra ? add : out[i] + add, 0, 255));
            }
        }
        return true;
    }

    BitReader &_in;
    uint8_t *_pixels;
    const uint8_t *_reference;
    int _width;
    int _height;
    std::vector<std::vector<Motion>> _rows;
};

} // namespace

Decoder::Decoder(int width, int height) : _width(width), _height(height) {
    _picture.create(width, height, PixelFormat::kRGBA32);
    for (size_t i = 3; i < _picture.pixels.size(); i += 4)
        _picture.pixels[i] = 255;
}

bool Decoder::decode(const uint8_t *data, uint32_t size) {
    if (size == 0)
        return true;
    if (size < 4)
        return false;
    // A frame's code: whether what follows it is scrambled.
    constexpr uint32_t kPlain = 0x20;
    const uint32_t code = readBE32(data) >> 10;
    if ((code & 0x60) == 0)
        return false;
    std::vector<uint8_t> plain;
    if (code != kPlain) {
        // Its first four words have their halves swapped and are crossed with the
        // four after, backwards (0x668372f0).
        constexpr uint32_t kScrambled = 4 + 8 * 4;
        if (size < kScrambled)
            return false;
        plain.assign(data, data + size);
        for (uint32_t i = 0; i < 4; ++i) {
            const uint32_t word = readBE32(&plain[4 + i * 4]);
            writeBE32(&plain[4 + i * 4], (word << 16 | word >> 16) ^ readBE32(&plain[4 + (7 - i) * 4]));
        }
        data = plain.data();
    }
    BitReader in(data, size);
    in.bits(22 + 8); // the code, and a number for the frame
    const uint32_t type = in.bits(2);
    if (type > kDroppableFrame)
        return false;

    Frame frame;
    if (type == kIntraFrame) {
        if (code == 0x50 || code == 0x60)
            in.bits(16); // a checksum
        if ((code ^ 0x10) >= 0x50) {
            // A text, its first byte how long it is.
            for (uint32_t left = in.bits(8); left > 0; --left)
                in.bits(8);
        }
        in.bits(2 + 2 + 1);
        const uint32_t named = in.bits(3);
        if (named == kOtherSize) {
            frame.width = int(in.bits(12));
            frame.height = int(in.bits(12));
        } else {
            frame.width = kPictureSizes[named].width;
            frame.height = kPictureSizes[named].height;
        }
        if (frame.width == 0 || frame.height == 0)
            return false;
    } else {
        if (!_hasReference)
            return false;
        frame.width = _reference.width;
        frame.height = _reference.height;
    }
    if (in.bit()) {
        in.bits(2); // which checksums there are
        if (in.bits(2) != 0)
            return false;
    }
    if (in.bit()) {
        in.bits(1 + 4 + 1 + 2);
        while (in.bit() && !in.ended())
            in.bits(8);
    }

    for (int i = 0; i < 3; ++i) {
        Plane &plane = frame.planes[i];
        plane.width = wholeBlocks(i ? (frame.width + 3) / 4 : frame.width);
        plane.height = wholeBlocks(i ? (frame.height + 3) / 4 : frame.height);
        plane.pixels.resize(size_t(plane.width) * size_t(plane.height));
        const uint8_t *reference = type == kIntraFrame ? nullptr : _reference.planes[i].pixels.data();
        PlaneDecoder decoder(in, plane.pixels.data(), reference, plane.width, plane.height);
        if (!(type == kIntraFrame ? decoder.intraFrame() : decoder.interFrame()))
            return false;
    }
    if (type != kDroppableFrame) {
        _reference = frame;
        _hasReference = true;
    }
    _shown = std::move(frame);
    convert();
    return true;
}

std::vector<uint8_t> Decoder::plane(int which) const {
    const Plane &plane = _shown.planes[which];
    const int width = which ? (_shown.width + 3) / 4 : _shown.width;
    const int height = which ? (_shown.height + 3) / 4 : _shown.height;
    std::vector<uint8_t> out;
    out.reserve(size_t(width) * size_t(height));
    for (int y = 0; y < height; ++y) {
        const auto row = plane.pixels.begin() + ptrdiff_t(y) * plane.width;
        out.insert(out.end(), row, row + width);
    }
    return out;
}

void Decoder::convert() {
    const int width = std::min(_width, _shown.width);
    const int height = std::min(_height, _shown.height);
    const Plane &luma = _shown.planes[0];
    const Plane &blue = _shown.planes[1];
    const Plane &red = _shown.planes[2];
    const auto part = [](int v) { return uint8_t(std::clamp((v + 32768) >> 16, 0, 255)); };
    for (int y = 0; y < height; ++y) {
        const uint8_t *l = &luma.pixels[size_t(y) * size_t(luma.width)];
        const uint8_t *u = &blue.pixels[size_t(y / 4) * size_t(blue.width)];
        const uint8_t *v = &red.pixels[size_t(y / 4) * size_t(red.width)];
        uint8_t *out = _picture.row(y);
        for (int x = 0; x < width; ++x, out += 4) {
            // ITU-R BT.601, luma 16 to 235, in 16.16 fixed point.
            const int light = (l[x] - 16) * 76309;
            const int cb = u[x / 4] - 128;
            const int cr = v[x / 4] - 128;
            out[0] = part(light + 104597 * cr);
            out[1] = part(light - 25675 * cb - 53279 * cr);
            out[2] = part(light + 132201 * cb);
        }
    }
}

} // namespace reluva::svq1
