// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/hasbroclassic/formats/pictures.h"

#include "common/bytes.h"

namespace reluva::hasbroclassic {

namespace {

constexpr size_t kPaletteHeader = 8;
constexpr size_t kPaletteSize = kPaletteHeader + 768;
constexpr uint16_t kPaletteMagic = 0xb123;

constexpr size_t kFileHeader = 0x20;
constexpr size_t kTableEntry = 8;
constexpr size_t kPictureHeader = 0x18;
constexpr int kScreenW = 800;
constexpr int kScreenH = 600;

constexpr uint8_t kSkip = 0x80; // more than this: a run of pixels, a colour each

Error bad(size_t picture, const char *why) {
    return Error::fail("picture " + std::to_string(picture) + " " + why);
}

} // namespace

Error readPalette(std::span<const uint8_t> data, Palette &out) {
    if (data.size() < kPaletteSize || readLE16(data.data() + 4) != kPaletteMagic)
        return Error::fail("this isn't the game's palette");
    for (size_t i = 0; i < out.size(); ++i) {
        const uint8_t *p = data.data() + kPaletteHeader + i * 3;
        out[i] = {p[0], p[1], p[2]};
    }
    return Error::success();
}

Error PictureFile::open(std::vector<uint8_t> data) {
    _data.clear();
    _pictures.clear();
    _rows.clear();
    if (data.size() < kFileHeader)
        return Error::fail("the file is too short for pictures");
    const size_t count = readLE32(data.data());
    const size_t table = readLE32(data.data() + 4);
    const size_t start = readLE32(data.data() + 0x0c);
    if (table > data.size() || count > (data.size() - table) / kTableEntry || start > data.size())
        return Error::fail("the file's table of pictures runs past its end");
    std::vector<PictureInfo> pictures;
    std::vector<Rows> rows;
    for (size_t i = 0; i < count; ++i) {
        const size_t offset = readLE32(data.data() + table + i * kTableEntry);
        const size_t size = readLE32(data.data() + table + i * kTableEntry + 4);
        if (offset > data.size() - start || size > data.size() - start - offset || size < kPictureHeader)
            return bad(i, "isn't within the file");
        const uint8_t *p = data.data() + start + offset;
        const PictureInfo info{readLE16(p), readLE16(p + 2), readLE16(p + 4), readLE16(p + 6)};
        if (info.w > kScreenW || info.h > kScreenH)
            return bad(i, "is larger than the screen");
        pictures.push_back(info);
        rows.push_back({start + offset + kPictureHeader, size - kPictureHeader});
    }
    _data = std::move(data);
    _pictures = std::move(pictures);
    _rows = std::move(rows);
    return Error::success();
}

Error PictureFile::decode(size_t index, const Palette &palette, image::Image &out) const {
    out = {};
    if (index >= _pictures.size())
        return bad(index, "isn't in the file");
    const PictureInfo &info = _pictures[index];
    image::Image img;
    img.w = info.w;
    img.h = info.h;
    img.rgba.assign(size_t(info.w) * size_t(info.h) * 4, 0);
    const uint8_t *p = _data.data() + _rows[index].offset;
    const uint8_t *const end = p + _rows[index].size;
    for (int y = 0; y < info.h; ++y) {
        int x = 0;
        while (true) {
            if (p == end)
                return bad(index, "ends before its last row does");
            const uint8_t run = *p++;
            if (run == 0)
                break;
            const bool skips = run == kSkip;
            const bool each = run > kSkip;
            const int length = skips ? (p == end ? 0 : *p) : each ? run - kSkip : run;
            if (end - p < (each ? length : 1))
                return bad(index, "ends within a run");
            // A picture of no width holds one pixel all the same: an empty one.
            if (info.w > 0 && x + length > info.w)
                return bad(index, "has a row longer than its width");
            for (int i = 0; !skips && info.w > 0 && i < length; ++i) {
                const Color c = palette[each ? p[i] : *p];
                uint8_t *to = img.pixel(x + i, y);
                to[0] = c.r;
                to[1] = c.g;
                to[2] = c.b;
                to[3] = 255;
            }
            x += length;
            p += each ? length : 1;
        }
    }
    out = std::move(img);
    return Error::success();
}

} // namespace reluva::hasbroclassic
