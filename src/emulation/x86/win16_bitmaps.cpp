// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// GDI's bitmaps: made, loaded and filled from DIBs, and copied between
// contexts.

#include "emulation/x86/win16_gdi.h"

#include "common/bytes.h"
#include "common/ne.h"
#include "emulation/x86/win16_types.h"
#include "image/bmp.h"

#include <algorithm>
#include <cstdlib>
#include <numeric>
#include <utility>

namespace reluva::x86 {

namespace {

constexpr const char *kGdi = "GDI";
constexpr uint8_t kCopySource = 0xcc; // SRCCOPY's operation
constexpr int kLargest = 0x7fff;
constexpr uint32_t kHeaderSize = 40;

uint32_t dibStride(int width, int depth) {
    return uint32_t(width * depth + 31) / 32 * 4;
}

// The pixel at a column of a row with less than a byte or a byte each.
uint8_t pixelOf(const uint8_t *row, int column, int depth) {
    const int shift = 8 - depth - column * depth % 8;
    return uint8_t(row[size_t(column) * size_t(depth) / 8] >> shift & ((1 << depth) - 1));
}

} // namespace

// Making them.

uint16_t Win16Gdi::makeBitmap(int width, int height, bool mono) {
    if (width < 0 || height < 0)
        return 0;
    Bitmap b;
    // Of no size, it's one pixel of two colours.
    b.mono = mono || !width || !height;
    b.pixels.create(width && height ? width : 1, width && height ? height : 1, PixelFormat::kCLUT8);
    return addObject(std::move(b));
}

// From the program's memory as the display has them: rows of whole words, the top one first.
void Win16Gdi::copyBits(Bitmap &to, FarPointer bits) const {
    const int depth = to.mono ? 1 : 8;
    std::vector<uint8_t> row(size_t(to.pixels.w * depth + 15) / 16 * 2);
    for (int y = 0; y < to.pixels.h; ++y) {
        if (!readHuge(bits, uint32_t(size_t(y) * row.size()), row))
            return;
        for (int x = 0; x < to.pixels.w; ++x)
            to.pixels.row(y)[x] = pixelOf(row.data(), x, depth);
    }
}

// One of a program's resources. One of two colours, black and white, stays
// so; any other gets the nearest of Windows' own.
uint16_t Win16Gdi::loadBitmap(uint16_t instance, FarPointer name) {
    if (!instance) {
        _process.cpu().abort("Windows' own bitmap " + std::to_string(uint16_t(name)) + " isn't supported");
        return 0;
    }
    const std::vector<uint8_t> data = _process.resource(instance, kResourceBitmap, name);
    image::Bitmap file;
    if (data.empty() || image::decodeDib(data.data(), data.size(), file))
        return 0;
    if (!file.indexed()) {
        _process.cpu().abort("A bitmap of more than 256 colours isn't supported");
        return 0;
    }
    std::array<uint8_t, 256> slots{};
    std::array<uint32_t, 256> colors{};
    const std::array<Color, 256> table = file.palette.colors();
    for (size_t i = 0; i < slots.size(); ++i) {
        colors[i] = uint32_t(table[i].r | table[i].g << 8 | table[i].b << 16);
        slots[i] = ownSlot(colors[i]);
    }
    const uint32_t both = colors[0] | colors[1];
    Bitmap b;
    b.mono = file.paletteColors == 2 && both == 0xffffff && !(colors[0] & colors[1]);
    if (b.mono)
        slots = {uint8_t(colors[0] != 0), uint8_t(colors[1] != 0)};
    b.pixels = std::move(file.surface);
    for (uint8_t &p : b.pixels.pixels)
        p = slots[p];
    return addObject(std::move(b));
}

// DIBs.

// Memory from a far pointer that goes on through the selectors after it.
bool Win16Gdi::readHuge(FarPointer from, uint32_t offset, std::span<uint8_t> out) const {
    constexpr uint32_t kSelectorStep = 8;
    uint32_t at = (from & 0xffff) + offset;
    while (!out.empty()) {
        const auto selector = uint16_t((from >> 16) + (at >> 16) * kSelectorStep);
        const uint32_t size = std::min<uint32_t>(0x10000 - (at & 0xffff), uint32_t(out.size()));
        const uint8_t *bytes = _process.cpu().at(farPointer(selector, uint16_t(at)), size);
        if (!bytes)
            return false;
        std::copy_n(bytes, size, out.begin());
        out = out.subspan(size);
        at += size;
    }
    return true;
}

// Its header; false for one that isn't supported, which ends the run.
bool Win16Gdi::readDib(Dib &out, FarPointer info, FarPointer bits, bool indices) {
    Cpu16 &cpu = _process.cpu();
    if (cpu.read32(info) != kHeaderSize)
        return false;
    out.info = info;
    out.bits = bits;
    out.width = int32_t(cpu.read32(info + 4));
    out.height = int32_t(cpu.read32(info + 8));
    out.depth = cpu.read16(info + 14);
    out.indices = indices;
    const uint32_t compression = cpu.read32(info + 16);
    const uint32_t used = cpu.read32(info + 32);
    const bool known = out.depth == 1 || out.depth == 4 || out.depth == 8;
    if (out.width <= 0 || out.width > kLargest || out.height <= 0 || out.height > kLargest || !known || compression) {
        cpu.abort("A DIB of " + std::to_string(out.depth) + " bits, compression " + std::to_string(compression) +
                  ", isn't supported");
        return false;
    }
    out.colors = used && used < (1u << out.depth) ? used : size_t(1) << out.depth;
    return true;
}

// What stands for each of its colours where a context, or a bitmap, has
// them: 256, so that no pixel is past them.
std::vector<uint8_t> Win16Gdi::slotsOf(const DeviceContext &dc, const Dib &dib, bool mono) {
    std::vector<uint8_t> slots(256);
    const FarPointer table = dib.info + kHeaderSize;
    for (size_t i = 0; i < dib.colors; ++i) {
        uint32_t color = 0;
        if (dib.indices) {
            color = 0x01000000u | _process.cpu().read16(table + uint32_t(i * 2));
        } else {
            const uint32_t quad = _process.cpu().read32(table + uint32_t(i * 4)); // blue first
            color = 0x02000000u | (quad >> 16 & 0xff) | (quad & 0xff00) | (quad & 0xff) << 16;
        }
        slots[i] = slotOf(dc, color, mono);
    }
    return slots;
}

// One of the rows at its bits, the first of them 0, as slots.
bool Win16Gdi::dibRow(const Dib &dib, int row, const std::vector<uint8_t> &slots, std::vector<uint8_t> &out) const {
    const uint32_t stride = dibStride(dib.width, dib.depth);
    std::vector<uint8_t> packed(stride);
    if (!readHuge(dib.bits, uint32_t(row) * stride, packed))
        return false;
    out.resize(size_t(dib.width));
    for (int x = 0; x < dib.width; ++x)
        out[size_t(x)] = slots[pixelOf(packed.data(), x, dib.depth)];
    return true;
}

// SetDIBitsToDevice: rows from the bottom one up, those from `firstRow` at the pointer.
uint32_t Win16Gdi::setDibitsToDevice(const Win16Process::Arguments &a) {
    DeviceContext *dc = context(a.word(0));
    Dib dib;
    if (!dc || !readDib(dib, a.dword(10), a.dword(9), a.word(11) != 0))
        return 0;
    const Point to = toTarget(*dc, Point(signedWord(a.word(1)), signedWord(a.word(2))));
    const int fromX = signedWord(a.word(5));
    const int fromY = signedWord(a.word(6)); // from the bottom row
    const int firstRow = a.word(7);
    const int rows = std::min<int>(a.word(8), dib.height - firstRow);
    const Rect whole(to.x, to.y, to.x + a.word(3), to.y + a.word(4));
    const std::vector<uint8_t> slots = slotsOf(*dc, dib, isMono(*dc));
    Area clip = clipOf(*dc);
    clip.clip(whole);
    Surface &target = targetOf(*dc);
    std::vector<uint8_t> row;
    for (int i = 0; i < rows; ++i) {
        const int y = whole.bottom - 1 - (firstRow + i - fromY);
        const Rect line(to.x - fromX, y, to.x - fromX + dib.width, y + 1);
        if (!clip.intersects(line))
            continue;
        if (!dibRow(dib, i, slots, row))
            break;
        for (Rect piece : clip.rects()) {
            piece.clip(line);
            if (!piece.isEmpty())
                std::copy_n(row.begin() + (piece.left - line.left), piece.width(), target.row(y) + piece.left);
        }
    }
    drawn(*dc);
    return uint32_t(std::max(rows, 0));
}

// The rows go in the bitmap from its bottom up.
uint32_t Win16Gdi::setDibits(const DeviceContext &dc, Bitmap &to, const Dib &dib, int firstRow, int rows) {
    const std::vector<uint8_t> slots = slotsOf(dc, dib, to.mono);
    std::vector<uint8_t> row;
    for (int i = 0; i < rows; ++i) {
        const int y = to.pixels.h - 1 - (firstRow + i);
        if (y < 0 || y >= to.pixels.h)
            continue;
        if (!dibRow(dib, i, slots, row))
            return uint32_t(i);
        std::copy_n(row.begin(), std::min(dib.width, to.pixels.w), to.pixels.row(y));
    }
    return uint32_t(rows);
}

uint32_t Win16Gdi::stretchDibits(const Win16Process::Arguments &a) {
    DeviceContext *dc = context(a.word(0));
    Dib dib;
    if (!dc || !readDib(dib, a.dword(10), a.dword(9), a.word(11) != 0))
        return 0;
    const auto number = [&a](size_t i) { return signedWord(a.word(i)); };
    const Point to = toTarget(*dc, Point(number(1), number(2)));
    // The part's place is from the bottom row, as the rows are stored.
    const int top = dib.height - number(6) - number(8);
    const Rect part(number(5), top, number(5) + number(7), top + number(8));
    const int first = std::min(part.top, part.bottom + 1); // it may be turned over
    const int last = std::max(part.top, part.bottom - 1);
    Surface whole;
    whole.create(dib.width, dib.height, PixelFormat::kCLUT8);
    const std::vector<uint8_t> slots = slotsOf(*dc, dib, isMono(*dc));
    std::vector<uint8_t> row;
    for (int y = std::max(0, first); y <= std::min(dib.height - 1, last); ++y) {
        if (!dibRow(dib, dib.height - 1 - y, slots, row))
            return 0;
        std::ranges::copy(row, whole.row(y));
    }
    put(*dc, Rect(to.x, to.y, to.x + number(3), to.y + number(4)), whole, part, uint8_t(a.dword(12) >> 16));
    return uint32_t(dib.height);
}

// Copying.

// Puts part of some pixels on a context's, stretched to fill `where`, by a
// raster operation. Either may be turned round, its right left of its left or
// its bottom above its top, and then goes that way from the first row or
// column given, that one included: SimFarm's pictures (4:0x21a2) fit so. Both
// are in pixels; what's outside `from` isn't drawn.
void Win16Gdi::put(DeviceContext &to, const Rect &where, const Surface &from, const Rect &part, uint8_t op) {
    const int width = std::abs(where.width());
    const int height = std::abs(where.height());
    if (!width || !height || !part.width() || !part.height())
        return;
    const Point corner(std::min(where.left, where.right + 1), std::min(where.top, where.bottom + 1));
    Area clip = clipOf(to);
    clip.clip(Rect(corner.x, corner.y, corner.x + width, corner.y + height));
    // Where in `from` each column and row comes from.
    const auto sources = [](int count, int first, int size, bool turned) {
        std::vector<int> out(static_cast<size_t>(count));
        for (int i = 0; i < count; ++i)
            out[size_t(turned ? count - 1 - i : i)] = first + int(int64_t(i) * size / count);
        return out;
    };
    const std::vector<int> columns = sources(width, part.left, part.width(), where.width() < 0);
    const std::vector<int> rows = sources(height, part.top, part.height(), where.height() < 0);
    const Ink ink = inkOf(to, to.state.brush);
    if (shapes::usesPattern(op) && ink.none)
        return;
    const uint8_t mask = isMono(to) ? 1 : 0xff;
    const bool plain = op == kCopySource && where.width() == part.width() && part.left >= 0 && part.right <= from.w;
    Surface &target = targetOf(to);
    for (const Rect &piece : clip.rects())
        for (int y = piece.top; y < piece.bottom; ++y) {
            const int fromY = rows[size_t(y - corner.y)];
            if (fromY < 0 || fromY >= from.h)
                continue;
            const uint8_t *source = from.row(fromY);
            uint8_t *row = target.row(y);
            if (plain) {
                std::copy_n(source + part.left + (piece.left - corner.x), piece.width(), row + piece.left);
                continue;
            }
            for (int x = piece.left; x < piece.right; ++x) {
                const int fromX = columns[size_t(x - corner.x)];
                if (fromX >= 0 && fromX < from.w)
                    row[x] = uint8_t(shapes::rasterOp3(op, ink.at(x, y), source[fromX], row[x]) & mask);
            }
        }
    drawn(to);
}

// From one context to another; from a copy where the two may overlap, or
// where one has two colours and the other many.
void Win16Gdi::blit(DeviceContext &to, const Rect &where, const DeviceContext &from, const Rect &part, uint8_t op) {
    const Surface &source = targetOf(from);
    if (&source != &targetOf(to) && isMono(from) == isMono(to)) {
        put(to, where, source, part, op);
        return;
    }
    Rect there = part;
    there.clip(Rect(0, 0, source.w, source.h));
    if (there.isEmpty())
        return;
    // Between two colours and many, the contexts' own two stand for them:
    // the target's as it's coloured, the source's background as it's not.
    std::array<uint8_t, 256> as{};
    std::iota(as.begin(), as.end(), uint8_t(0));
    if (isMono(from) && !isMono(to)) {
        as[0] = slotOf(to, to.state.textColor);
        as[1] = slotOf(to, to.state.backColor);
    } else if (!isMono(from) && isMono(to)) {
        const uint8_t back = slotOf(from, from.state.backColor);
        for (size_t i = 0; i < as.size(); ++i)
            as[i] = i == back;
    }
    Surface copy;
    copy.create(there.width(), there.height(), PixelFormat::kCLUT8);
    for (int y = 0; y < copy.h; ++y)
        std::transform(source.row(there.top + y) + there.left, source.row(there.top + y) + there.right, copy.row(y),
                       [&as](uint8_t v) { return as[v]; });
    put(to, where, copy,
        Rect(part.left - there.left, part.top - there.top, part.right - there.left, part.bottom - there.top), op);
}

void Win16Gdi::provideBitmaps() {
    using Arguments = Win16Process::Arguments;
    _process.provide(kGdi, 48, "CreateBitmap", {2, 2, 2, 2, 4}, [this](const Arguments &a) -> uint32_t {
        const int depth = a.word(2) * a.word(3);
        if (depth != 1 && (a.word(2) != 1 || a.word(3) != 8)) {
            _process.cpu().abort("A bitmap of " + std::to_string(a.word(2)) + " planes of " +
                                 std::to_string(a.word(3)) + " bits isn't supported");
            return 0;
        }
        const uint16_t handle = makeBitmap(signedWord(a.word(0)), signedWord(a.word(1)), depth == 1);
        if (handle && a.dword(4))
            copyBits(*object<Bitmap>(handle), a.dword(4));
        return handle;
    });
    _process.provide(kGdi, 51, "CreateCompatibleBitmap", {2, 2, 2}, [this](const Arguments &a) -> uint32_t {
        const DeviceContext *dc = context(a.word(0));
        return dc ? makeBitmap(signedWord(a.word(1)), signedWord(a.word(2)), isMono(*dc)) : 0;
    });
    // Its size from one header, and with CBM_INIT its pixels from the other.
    _process.provide(kGdi, 442, "CreateDIBitmap", {2, 4, 4, 4, 4, 2}, [this](const Arguments &a) -> uint32_t {
        constexpr uint32_t kInitialize = 4;
        const DeviceContext *dc = context(a.word(0));
        const FarPointer header = a.dword(1);
        if (!dc || _process.cpu().read32(header) != kHeaderSize)
            return 0;
        const auto width = int32_t(_process.cpu().read32(header + 4));
        const auto height = int32_t(_process.cpu().read32(header + 8));
        if (width > kLargest || height > kLargest)
            return 0;
        const uint16_t handle = makeBitmap(width, height, isMono(*dc));
        Dib dib;
        if (handle && a.dword(2) & kInitialize && readDib(dib, a.dword(4), a.dword(3), a.word(5) != 0))
            setDibits(*dc, *object<Bitmap>(handle), dib, 0, dib.height);
        return handle;
    });
    _process.provide("USER", 175, "LoadBitmap", {2, 4},
                     [this](const Arguments &a) -> uint32_t { return loadBitmap(a.word(0), a.dword(1)); });
    _process.provide(kGdi, 440, "SetDIBits", {2, 2, 2, 2, 4, 4, 2}, [this](const Arguments &a) -> uint32_t {
        const DeviceContext *dc = context(a.word(0));
        Bitmap *to = object<Bitmap>(a.word(1));
        Dib dib;
        if (!dc || !to || !readDib(dib, a.dword(5), a.dword(4), a.word(6) != 0))
            return 0;
        return setDibits(*dc, *to, dib, a.word(2), std::min<int>(a.word(3), dib.height - a.word(2)));
    });
    _process.provide(kGdi, 443, "SetDIBitsToDevice", {2, 2, 2, 2, 2, 2, 2, 2, 2, 4, 4, 2},
                     [this](const Arguments &a) { return setDibitsToDevice(a); });
    _process.provide(kGdi, 439, "StretchDIBits", {2, 2, 2, 2, 2, 2, 2, 2, 2, 4, 4, 2, 4},
                     [this](const Arguments &a) { return stretchDibits(a); });
    _process.provide(kGdi, 34, "BitBlt", {2, 2, 2, 2, 2, 2, 2, 2, 4}, [this](const Arguments &a) -> uint32_t {
        DeviceContext *to = context(a.word(0));
        const auto op = uint8_t(a.dword(8) >> 16);
        if (!to)
            return 0;
        const auto number = [&a](size_t i) { return signedWord(a.word(i)); };
        const Rect where(number(1), number(2), number(1) + number(3), number(2) + number(4));
        if (!shapes::usesSource(op)) {
            combine(*to, where, to->state.brush, op);
            return 1;
        }
        const DeviceContext *from = context(a.word(5));
        if (!from)
            return 0;
        const Rect part(number(6), number(7), number(6) + number(3), number(7) + number(4));
        const Rect source = toTarget(*from, part);
        blit(*to, toTarget(*to, where), *from, source, op);
        // A plain copy leaves what's past a bitmap's edge white, as the picture of
        // the map in SimFarm's help shows: its `?` is copied a row too tall.
        if (const Surface &pixels = targetOf(*from); op == kCopySource && &pixels != &_screen) {
            Area past(source);
            past.subtract(Rect(0, 0, pixels.w, pixels.h));
            for (Rect r : past.rects()) {
                r.translate(where.left - source.left, where.top - source.top);
                fill(*to, r, 0xffffff);
            }
        }
        return 1;
    });
}

} // namespace reluva::x86
