// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/render/story_page.h"

#include "common/bytes.h"
#include "common/inflate.h"
#include "engines/tilepuzzle/formats/game_files.h"
#include "engines/tilepuzzle/render/art.h"
#include "engines/tilepuzzle/render/text.h"
#include "image/image.h"

#include <algorithm>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace reluva::tilepuzzle {

namespace {

constexpr int kWidth = 320;
constexpr int kHeight = 200;
constexpr int kColumns = 48;
constexpr int kLeft = (kWidth - kColumns * 6) / 2; // the font's letters are 6 wide
constexpr size_t kRowsUnderPicture = 6;
constexpr size_t kRowsAlone = 14;
constexpr int kTextTop = 128; // under a picture
constexpr int kPictureRoom = kTextTop - 4;
constexpr std::uintmax_t kLargestFile = std::uintmax_t(1) << 20;
constexpr size_t kMostUnpacked = size_t(1) << 20; // 16 bits a channel come to half of that

// A chunk of a PNG file: its length, kind, bytes, and a checksum the decoder doesn't look at.
void addChunk(std::vector<uint8_t> &png, std::string_view kind, std::span<const uint8_t> bytes) {
    const auto size = uint32_t(bytes.size());
    for (int shift = 24; shift >= 0; shift -= 8)
        png.push_back(uint8_t(size >> shift));
    png.insert(png.end(), kind.begin(), kind.end());
    png.insert(png.end(), bytes.begin(), bytes.end());
    png.insert(png.end(), 4, 0);
}

// Unpacks the rows of a PNG file and leaves out all but what they need, so that decoding it takes
// no longer than its size allows: a small file can hold gigabytes, or a million blocks of nothing.
bool simplify(std::vector<uint8_t> &png) {
    std::vector<uint8_t> plain(png.begin(), png.begin() + 8);
    std::vector<uint8_t> packed;
    for (size_t at = 8; at + 12 <= png.size();) {
        const size_t length = readBE32(png.data() + at);
        const std::string_view kind(reinterpret_cast<const char *>(png.data()) + at + 4, 4);
        if (length > png.size() - at - 12 || kind == "IEND")
            break;
        const std::span<const uint8_t> bytes(png.data() + at + 8, length);
        if (kind == "IDAT")
            packed.insert(packed.end(), bytes.begin(), bytes.end());
        else if (kind == "IHDR" || kind == "PLTE" || kind == "tRNS")
            addChunk(plain, kind, bytes);
        at += length + 12;
    }
    std::vector<uint8_t> rows;
    size_t used = 0;
    if (packed.size() < 2 || inflateStream(packed.data() + 2, packed.size() - 2, rows, used, kMostUnpacked))
        return false;
    // Packed again as a zlib stream has what isn't: in blocks of up to 65535 bytes, each after its length twice.
    std::vector<uint8_t> stored = {0x78, 0x01};
    bool last = false;
    for (size_t at = 0; !last;) {
        const size_t size = std::min<size_t>(rows.size() - at, 0xffff);
        last = at + size == rows.size();
        for (const size_t v : {size_t(last), size, size >> 8, ~size, ~size >> 8})
            stored.push_back(uint8_t(v));
        stored.insert(stored.end(), rows.begin() + std::ptrdiff_t(at), rows.begin() + std::ptrdiff_t(at + size));
        at += size;
    }
    stored.insert(stored.end(), 4, 0);
    addChunk(plain, "IDAT", stored);
    addChunk(plain, "IEND", {});
    png = std::move(plain);
    return true;
}

} // namespace

Error loadPicture(const std::filesystem::path &file, Surface &out) {
    std::vector<uint8_t> data;
    if (Error err = readGameFile(file, kLargestFile, data))
        return err;
    constexpr uint8_t kPng[] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    constexpr uint8_t kHeader[] = {'I', 'H', 'D', 'R'}; // the first of its chunks, after its length
    if (data.size() < 24 || !std::equal(std::begin(kPng), std::end(kPng), data.begin()) ||
        !std::equal(std::begin(kHeader), std::end(kHeader), data.begin() + 12))
        return Error::fail("it isn't a PNG picture");
    // The first two numbers of its header.
    const uint32_t w = readBE32(data.data() + 16);
    const uint32_t h = readBE32(data.data() + 20);
    if (w > uint32_t(kWidth) || h > uint32_t(kHeight))
        return Error::fail("it's " + std::to_string(w) + " x " + std::to_string(h) + ", and 320 x 200 is the most");
    if (!simplify(data))
        return Error::fail("it's damaged");
    image::Image img;
    if (Error err = image::decode(data, img))
        return err;
    if (uint32_t(img.w) != w || uint32_t(img.h) != h)
        return Error::fail("it isn't the size it says");
    out.create(img.w, img.h, PixelFormat::kCLUT8);
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w; ++x) {
            const uint8_t *p = img.pixel(x, y);
            out.row(y)[x] = p[3] < 128 ? ega::kBlack : nearestColor(p[0], p[1], p[2]);
        }
    return Error::success();
}

std::vector<StoryRow> storyRows(const StoryPage &page) {
    std::vector<StoryRow> rows;
    for (size_t i = 0; i < page.lines.size(); ++i)
        for (const auto &[begin, end] : text::wrappedAt(page.lines[i], kColumns))
            rows.push_back({i, begin, end});
    return rows;
}

size_t storyRoom(bool picture) {
    return picture ? kRowsUnderPicture : kRowsAlone;
}

Point drawStory(Surface &out, const StoryPage &page, const std::vector<StoryRow> &rows, size_t first,
                const Surface *picture) {
    draw::fill(out, ega::kBlack);
    const size_t shown = std::min(rows.size() - first, storyRoom(picture != nullptr));
    const int height = int(shown) * text::kLineHeight;
    Point at{kLeft, (kHeight - height) / 2};
    if (picture != nullptr) {
        at.y = kTextTop;
        const bool above = !rows.empty() && picture->h <= kPictureRoom;
        const int top = ((above ? kPictureRoom : kHeight) - picture->h) / 2;
        for (int y = 0; y < picture->h; ++y)
            std::copy_n(picture->row(y), picture->w, out.row(top + y) + (kWidth - picture->w) / 2);
        // One too tall to have text under it has it over its foot.
        if (!rows.empty() && !above)
            text::panel(out, {kLeft - 10, at.y - 8, kWidth - kLeft + 10, at.y + height + 6}, ega::kBlack, ega::kGrey);
    }
    for (size_t i = 0; i < shown; ++i) {
        const StoryRow &row = rows[first + i];
        text::draw(out, at.x, at.y + int(i) * text::kLineHeight,
                   std::string_view(page.lines[row.line]).substr(row.begin, row.end - row.begin), ega::kWhite);
    }
    return at;
}

} // namespace reluva::tilepuzzle
