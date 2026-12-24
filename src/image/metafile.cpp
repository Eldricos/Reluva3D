// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Written from Microsoft's published description of the format, [MS-WMF],
// and its GDI documentation for what the records do.

#include "image/metafile.h"

#include "common/bytes.h"
#include "common/text.h"
#include "common/winhelp.h"
#include "graphics/font.h"
#include "graphics/shapes.h"
#include "graphics/windows_font.h"
#include "image/bmp.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace reluva::image {

namespace {

constexpr uint32_t kPlaceableKey = 0x9ac6cdd7;
constexpr size_t kPlaceableSize = 22;
constexpr size_t kHeaderSize = 18;
constexpr size_t kMaxSavedContexts = 256;

// The records' functions; the high byte is how many words of parameters
// the call has.
enum Function : uint16_t {
    kEnd = 0x0000,
    kSaveDC = 0x001e,
    kRealizePalette = 0x0035,
    kCreatePalette = 0x00f7,
    kSetBkMode = 0x0102,
    kSetMapMode = 0x0103,
    kSetROP2 = 0x0104,
    kSetRelabs = 0x0105,
    kSetPolyFillMode = 0x0106,
    kSetStretchBltMode = 0x0107,
    kRestoreDC = 0x0127,
    kSelectObject = 0x012d,
    kSetTextAlign = 0x012e,
    kDibCreatePatternBrush = 0x0142,
    kDeleteObject = 0x01f0,
    kCreatePatternBrush = 0x01f9,
    kSetBkColor = 0x0201,
    kSetTextColor = 0x0209,
    kSetWindowOrg = 0x020b,
    kSetWindowExt = 0x020c,
    kOffsetWindowOrg = 0x020f,
    kLineTo = 0x0213,
    kMoveTo = 0x0214,
    kSetMapperFlags = 0x0231,
    kSelectPalette = 0x0234,
    kCreatePenIndirect = 0x02fa,
    kCreateFontIndirect = 0x02fb,
    kCreateBrushIndirect = 0x02fc,
    kPolygon = 0x0324,
    kPolyline = 0x0325,
    kScaleWindowExt = 0x0410,
    kIntersectClipRect = 0x0416,
    kEllipse = 0x0418,
    kRectangle = 0x041b,
    kSetPixel = 0x041f,
    kTextOut = 0x0521,
    kPolyPolygon = 0x0538,
    kRoundRect = 0x061c,
    kPatBlt = 0x061d,
    kEscape = 0x0626,
    kCreateRegion = 0x06ff,
    kArc = 0x0817,
    kPie = 0x081a,
    kChord = 0x0830,
    kDibBitBlt = 0x0940,
    kExtTextOut = 0x0a32,
    kDibStretchBlt = 0x0b41,
    kSetDibToDev = 0x0d33,
    kStretchDib = 0x0f43,
};

constexpr uint32_t kSourceCopy = 0x00cc0020;

// One record's parameters: 16-bit words, mostly the call's in reverse.
struct Record {
    std::span<const uint8_t> bytes;

    size_t words() const { return bytes.size() / 2; }
    int word(size_t i) const { return i < words() ? int16_t(readLE16(bytes.data() + i * 2)) : 0; }
    uint16_t unsignedWord(size_t i) const { return uint16_t(word(i)); }
    uint32_t dword(size_t i) const { return uint32_t(unsignedWord(i)) | uint32_t(unsignedWord(i + 1)) << 16; }
    std::span<const uint8_t> from(size_t i) const { return bytes.subspan(std::min(i * 2, bytes.size())); }
};

struct Pen {
    shapes::PenStyle style = shapes::PenStyle::kSolid;
    int width = 0;
    uint32_t color = 0;
};

struct Brush {
    enum class Kind { kSolid, kNull, kHatched, kPattern };
    Kind kind = Kind::kSolid;
    uint32_t color = 0xffffff;
    std::array<uint8_t, 8> rows{};
    std::shared_ptr<const Bitmap> pattern;
};

struct Font {
    int height = 0;
    int width = 0;
    int weight = 400;
    std::string face;
};

using ColorTable = std::vector<uint32_t>;

// An object the player has no use for still takes a place in the table.
struct Unused {};

using Object = std::variant<std::monostate, Unused, Pen, Brush, Font, ColorTable>;

struct Context {
    Pen pen;
    Brush brush;
    Font font;
    ColorTable palette;
    uint32_t textColor = 0;
    uint32_t backColor = 0xffffff;
    bool opaque = true;
    bool winding = false;
    int rop2 = 13; // R2_COPYPEN
    int textAlign = 0;
    Point window;
    Point extent;
    Point at;
    Rect clip;
};

// The file's records, without its headers.
Error findRecords(std::span<const uint8_t> data, std::span<const uint8_t> &records, MetafileInfo &info) {
    info = MetafileInfo{};
    if (data.size() >= kPlaceableSize && readLE32(data.data()) == kPlaceableKey) {
        const Record r{data.subspan(6, 10)};
        info.bounds = {r.word(0), r.word(1), r.word(2), r.word(3)};
        info.unitsPerInch = r.unsignedWord(4);
        data = data.subspan(kPlaceableSize);
    }
    if (data.size() < kHeaderSize)
        return Error::fail("The metafile is too short for its header");
    const uint16_t type = readLE16(data.data());
    if ((type != 1 && type != 2) || readLE16(data.data() + 2) != kHeaderSize / 2)
        return Error::fail("Not a Windows metafile");
    records = data.subspan(kHeaderSize);
    return Error::success();
}

// Takes the next record off `records`; false at the end.
Error nextRecord(std::span<const uint8_t> &records, uint16_t &function, Record &record, bool &more) {
    more = false;
    if (records.size() < 6)
        return records.empty() ? Error::success() : Error::fail("The metafile is cut short");
    const uint32_t words = readLE32(records.data());
    if (words < 3 || words > records.size() / 2)
        return Error::fail("A record in the metafile has a bad size");
    function = readLE16(records.data() + 4);
    record.bytes = records.subspan(6, size_t(words) * 2 - 6);
    records = records.subspan(size_t(words) * 2);
    more = function != kEnd;
    return Error::success();
}

class Player {
public:
    Player(Image &target, const Rect &bounds, const MetafileOptions &options) : _target(target), _options(options) {
        _dc.clip = {0, 0, target.w, target.h};
        _dc.window = {bounds.left, bounds.top};
        _dc.extent = {bounds.width() ? bounds.width() : target.w, bounds.height() ? bounds.height() : target.h};
    }

    Error play(uint16_t function, const Record &r);

private:
    int mapX(int x) const { return map(int64_t(x) - _dc.window.x, _dc.extent.x, _target.w); }
    int mapY(int y) const { return map(int64_t(y) - _dc.window.y, _dc.extent.y, _target.h); }
    Point map(Point p) const { return {mapX(p.x), mapY(p.y)}; }
    static int map(int64_t v, int extent, int size) {
        if (!extent)
            return 0;
        // Rounded to the nearest, halves up, whichever way the axis runs.
        const int64_t top = (extent < 0 ? -v : v) * size * 2 + std::abs(extent);
        const int64_t bottom = int64_t(2) * std::abs(extent);
        const int64_t q = top / bottom - (top % bottom < 0 ? 1 : 0);
        return int(std::clamp<int64_t>(q, -shapes::kMaxCoordinate, shapes::kMaxCoordinate));
    }
    // A bottom, right, top, left in the record from word `i`, in pixels.
    Rect mappedRect(const Record &r, size_t i) const {
        Rect m{mapX(r.word(i + 3)), mapY(r.word(i + 2)), mapX(r.word(i + 1)), mapY(r.word(i))};
        if (m.left > m.right)
            std::swap(m.left, m.right);
        if (m.top > m.bottom)
            std::swap(m.top, m.bottom);
        return m;
    }
    std::vector<Point> mappedPoints(const Record &r, size_t first, size_t count) const {
        std::vector<Point> points;
        for (size_t i = 0; i < count && first + i * 2 + 1 < r.words(); ++i)
            points.push_back(map({r.word(first + i * 2), r.word(first + i * 2 + 1)}));
        return points;
    }

    void skip(uint16_t function) const {
        if (_options.skipped)
            _options.skipped->insert(function);
    }
    void add(Object object);
    void select(size_t index);

    uint32_t resolve(uint32_t ref) const;
    static uint32_t read(const uint8_t *p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16; }
    static uint32_t colorOf(const Palette &palette, int index) {
        uint8_t c[3];
        palette.getColor(index, c[0], c[1], c[2]);
        return read(c);
    }
    void write(int x, int y, uint32_t color);
    // The brush's colour at a pixel; false where it draws nothing.
    bool brushAt(int x, int y, uint32_t &color) const;

    void paintPen(const shapes::Region &region);
    void paintBrush(const shapes::Region &region, const shapes::Region *except);
    void outline(std::span<const Point> points, bool closed);
    void figure(std::span<const Point> points, std::span<const int> counts);
    void blit(const Bitmap *source, Rect to, Rect from, uint32_t rop, bool flipX, bool flipY);
    void blitRecord(uint16_t function, const Record &r);
    void text(Point at, std::string_view characters, std::span<const uint8_t> advances, const Rect *box, bool fillBox,
              bool clipToBox);
    void textRecord(const Record &r);

    Image &_target;
    const MetafileOptions &_options;
    Context _dc;
    std::vector<Context> _saved;
    std::vector<Object> _objects;
};

void Player::add(Object object) {
    for (Object &o : _objects)
        if (std::holds_alternative<std::monostate>(o)) {
            o = std::move(object);
            return;
        }
    _objects.push_back(std::move(object));
}

void Player::select(size_t index) {
    if (index >= _objects.size())
        return;
    const Object &o = _objects[index];
    if (const auto *pen = std::get_if<Pen>(&o))
        _dc.pen = *pen;
    else if (const auto *brush = std::get_if<Brush>(&o))
        _dc.brush = *brush;
    else if (const auto *font = std::get_if<Font>(&o))
        _dc.font = *font;
}

uint32_t Player::resolve(uint32_t ref) const {
    // A high byte of 1 makes it an index into the palette selected.
    if (ref >> 24 == 1)
        return (ref & 0xffff) < _dc.palette.size() ? _dc.palette[ref & 0xffff] : 0;
    return ref & 0xffffff;
}

void Player::write(int x, int y, uint32_t color) {
    uint8_t *p = _target.pixel(x, y);
    p[0] = uint8_t(color);
    p[1] = uint8_t(color >> 8);
    p[2] = uint8_t(color >> 16);
    p[3] = 255;
}

bool Player::brushAt(int x, int y, uint32_t &color) const {
    const Brush &b = _dc.brush;
    switch (b.kind) {
    case Brush::Kind::kNull:
        return false;
    case Brush::Kind::kSolid:
        color = resolve(b.color);
        return true;
    case Brush::Kind::kHatched:
        if (b.rows[size_t(y % 8)] & (0x80 >> (x % 8)))
            color = resolve(b.color);
        else if (_dc.opaque)
            color = resolve(_dc.backColor);
        else
            return false;
        return true;
    case Brush::Kind::kPattern: {
        const Surface &s = b.pattern->surface;
        const uint8_t *row = s.row(y % s.h);
        if (b.pattern->indexed()) {
            color = colorOf(b.pattern->palette, row[x % s.w]);
        } else {
            color = read(row + size_t(x % s.w) * 4);
        }
        return true;
    }
    }
    return false;
}

void Player::paintPen(const shapes::Region &region) {
    const uint8_t op = shapes::rasterOpOf(_dc.rop2);
    const uint32_t color = resolve(_dc.pen.color);
    region.emit([&](int y, int x0, int x1) {
        for (int x = x0; x < x1; ++x)
            write(x, y, shapes::rasterOp3(op, color, 0, read(_target.pixel(x, y))));
    });
}

void Player::paintBrush(const shapes::Region &region, const shapes::Region *except) {
    const uint8_t op = shapes::rasterOpOf(_dc.rop2);
    region.emit(
        [&](int y, int x0, int x1) {
            for (int x = x0; x < x1; ++x) {
                uint32_t color = 0;
                if (brushAt(x, y, color))
                    write(x, y, shapes::rasterOp3(op, color, 0, read(_target.pixel(x, y))));
            }
        },
        except);
}

void Player::outline(std::span<const Point> points, bool closed) {
    shapes::Region region(_dc.clip);
    const int width = std::abs(mapX(_dc.window.x + _dc.pen.width));
    shapes::stroke(points, closed, width, _dc.pen.style, region);
    paintPen(region);
}

void Player::figure(std::span<const Point> points, std::span<const int> counts) {
    shapes::Region border(_dc.clip);
    const int width = std::abs(mapX(_dc.window.x + _dc.pen.width));
    size_t start = 0;
    for (const int count : counts) {
        if (size_t(count) > points.size() - start)
            break;
        shapes::stroke(points.subspan(start, size_t(count)), true, width, _dc.pen.style, border);
        start += size_t(count);
    }
    shapes::Region inside(_dc.clip);
    shapes::fill(points, counts, _dc.winding, inside);
    paintBrush(inside, &border);
    paintPen(border);
}

void Player::blit(const Bitmap *source, Rect to, Rect from, uint32_t rop, bool flipX, bool flipY) {
    const auto op = uint8_t(rop >> 16);
    const int64_t w = to.width();
    const int64_t h = to.height();
    Rect visible = to;
    visible.clip(_dc.clip);
    for (int y = visible.top; y < visible.bottom; ++y) {
        const int64_t j = flipY ? h - 1 - (y - to.top) : y - to.top;
        const int64_t sy = from.top + j * from.height() / h;
        for (int x = visible.left; x < visible.right; ++x) {
            const int64_t i = flipX ? w - 1 - (x - to.left) : x - to.left;
            const int64_t sx = from.left + i * from.width() / w;
            uint32_t color = 0;
            if (source) {
                const Surface &s = source->surface;
                if (sx < 0 || sy < 0 || sx >= s.w || sy >= s.h)
                    continue;
                const uint8_t *row = s.row(int(sy));
                if (source->indexed()) {
                    color = colorOf(source->palette, row[sx]);
                } else {
                    color = read(row + size_t(sx) * 4);
                }
            }
            uint32_t pattern = 0;
            if (shapes::usesPattern(op) && !brushAt(x, y, pattern))
                continue;
            write(x, y, shapes::rasterOp3(op, pattern, color, read(_target.pixel(x, y))));
        }
    }
}

void Player::blitRecord(uint16_t function, const Record &r) {
    const uint32_t rop = function == kSetDibToDev ? kSourceCopy : r.dword(0);
    // Where the destination's height is, and the source's origin (y, then x)
    // and size, in words; the size is the destination's when not scaled.
    size_t to = 0;
    size_t origin = 0;
    size_t size = 0;
    size_t dib = 0;
    bool fromBottom = false; // the origin's y counts from the DIB's last row
    uint16_t usage = 0;
    // A DIB function without a DIB has one more word before its destination.
    const bool bare = (function == kDibBitBlt || function == kDibStretchBlt) && r.words() == size_t(function >> 8);
    switch (function) {
    case kPatBlt:
        to = 2;
        break;
    case kDibBitBlt:
        origin = 2;
        to = size = bare ? 5 : 4;
        dib = 8;
        break;
    case kDibStretchBlt:
        size = 2;
        origin = 4;
        to = bare ? 7 : 6;
        dib = 10;
        break;
    case kStretchDib:
        usage = r.unsignedWord(2);
        size = 3;
        origin = 5;
        to = 7;
        dib = 11;
        fromBottom = true;
        break;
    default: // kSetDibToDev
        usage = r.unsignedWord(0);
        origin = 3;
        to = size = 5;
        dib = 9;
        fromBottom = true;
        break;
    }
    const bool needsSource = shapes::usesSource(uint8_t(rop >> 16));
    const bool hasSource = dib && !bare;
    if (needsSource && (!hasSource || usage != 0)) {
        skip(function);
        return;
    }
    Bitmap bitmap;
    if (needsSource) {
        const auto bytes = r.from(dib);
        if (decodeDib(bytes.data(), bytes.size(), bitmap)) {
            skip(function);
            return;
        }
    }
    const int width = r.word(to + 1);
    const int height = r.word(to);
    int x0 = mapX(r.word(to + 3));
    int y0 = mapY(r.word(to + 2));
    int x1 = mapX(r.word(to + 3) + width);
    int y1 = mapY(r.word(to + 2) + height);
    bool flipX = x1 < x0;
    bool flipY = y1 < y0;
    if (flipX)
        std::swap(x0, x1);
    if (flipY)
        std::swap(y0, y1);
    Rect from;
    if (needsSource) {
        const int sw = r.word(size + 1);
        const int sh = r.word(size);
        flipX ^= sw < 0;
        flipY ^= sh < 0;
        // An axis that runs up leaves an unscaled bitmap the right way up.
        if (size == to) {
            flipX = false;
            flipY = false;
        }
        const int sx = r.word(origin + 1) + std::min(sw, 0);
        const int first = r.word(origin) + std::min(sh, 0);
        const int sy = fromBottom ? bitmap.surface.h - first - std::abs(sh) : first;
        from = {sx, sy, sx + std::abs(sw), sy + std::abs(sh)};
    }
    blit(needsSource ? &bitmap : nullptr, {x0, y0, x1, y1}, from, rop, flipX, flipY);
}

void Player::text(Point at, std::string_view characters, std::span<const uint8_t> advances, const Rect *box,
                  bool fillBox, bool clipToBox) {
    constexpr int kUpdatePosition = 1;
    constexpr int kRight = 2;
    constexpr int kCenter = 6;
    constexpr int kBottom = 8;
    constexpr int kBaseline = 24;
    if (_dc.textAlign & kUpdatePosition)
        at = _dc.at;

    const Font &f = _dc.font;
    const auto scaledY = [&](int v) { return std::abs(mapY(_dc.window.y + v)); };
    const auto scaledX = [&](int v) { return std::abs(mapX(_dc.window.x + v)); };
    const int asked = f.height ? std::max(1, scaledY(f.height)) : 16;
    const WindowsFont *font = nullptr;
    for (const WindowsFont &candidate : _options.fonts) {
        if (!text::equalsIgnoreCase(candidate.metrics().face, f.face))
            continue;
        if (!font || std::abs(candidate.metrics().height - asked) < std::abs(font->metrics().height - asked))
            font = &candidate;
    }

    // The built-in font's capitals are about 0.7 of an em; a cell (a positive
    // height) is about 1.2 of one.
    const int em = f.height > 0 ? std::max(1, asked * 5 / 6) : asked;
    font::RasterFont raster;
    raster.capHeight = std::max(1, em * 7 / 10);
    raster.advance = f.width ? std::max(1, scaledX(f.width)) : std::max(1, em / 2);
    raster.spacing = font::Spacing::kProportional;
    raster.weight = f.weight >= 600 ? font::Weight::kBold : font::Weight::kRegular;
    const auto scaleOf = [&](int v) { return font->isVector() ? v * asked / font->metrics().height : v; };
    const int cell = !font ? em * 6 / 5 : font->isVector() ? asked : font->metrics().height;
    const int ascent = font ? scaleOf(font->metrics().ascent) : em * 9 / 10;

    std::vector<int> widths;
    int total = 0;
    for (size_t i = 0; i < characters.size(); ++i) {
        const std::string_view one = characters.substr(i, 1);
        int width;
        if (i * 2 + 1 < advances.size())
            width = scaledX(int16_t(readLE16(advances.data() + i * 2)));
        else
            width = font ? scaleOf(font->width(one)) : raster.measure(text::windows1252ToUtf8(one));
        widths.push_back(width);
        total += width;
    }

    Point pen = map(at);
    if ((_dc.textAlign & kCenter) == kCenter)
        pen.x -= total / 2;
    else if (_dc.textAlign & kRight)
        pen.x -= total;
    if ((_dc.textAlign & kBaseline) == kBaseline)
        pen.y -= ascent;
    else if (_dc.textAlign & kBottom)
        pen.y -= cell;

    Rect clip = _dc.clip;
    if (box && clipToBox)
        clip.clip(*box);
    const auto paintBack = [&](Rect area) {
        area.clip(clip);
        for (int y = area.top; y < area.bottom; ++y)
            for (int x = area.left; x < area.right; ++x)
                write(x, y, resolve(_dc.backColor));
    };
    if (box && fillBox)
        paintBack(*box);
    if (_dc.opaque)
        paintBack({pen.x, pen.y, pen.x + total, pen.y + cell});

    // Text is drawn on a copy, the fonts drawing on surfaces; only what's
    // inside the clip comes back.
    Rect area{pen.x - cell, pen.y - cell, pen.x + total + cell, pen.y + 2 * cell};
    area.clip(clip);
    if (!area.isEmpty()) {
        const uint32_t ref = resolve(_dc.textColor);
        const Color color{uint8_t(ref), uint8_t(ref >> 8), uint8_t(ref >> 16)};
        Surface surface;
        surface.create(area.width(), area.height(), PixelFormat::kRGBA32);
        for (int y = 0; y < surface.h; ++y)
            std::copy_n(_target.pixel(area.left, area.top + y), size_t(surface.w) * 4, surface.row(y));
        int x = pen.x - area.left;
        for (size_t i = 0; i < characters.size(); ++i) {
            const std::string_view one = characters.substr(i, 1);
            if (font)
                font->draw(surface, x, pen.y - area.top, one, color, asked);
            else
                raster.draw(surface, x, pen.y - area.top + ascent - raster.capHeight, text::windows1252ToUtf8(one),
                            color, {0, 0, surface.w, surface.h});
            x += widths[i];
        }
        for (int y = 0; y < surface.h; ++y)
            std::copy_n(surface.row(y), size_t(surface.w) * 4, _target.pixel(area.left, area.top + y));
    }
    if ((_dc.textAlign & kUpdatePosition) && _target.w)
        _dc.at.x = at.x + int(int64_t(total) * _dc.extent.x / _target.w);
}

void Player::textRecord(const Record &r) {
    constexpr uint16_t kOpaque = 2;
    constexpr uint16_t kClipped = 4;
    const uint16_t options = r.unsignedWord(3);
    const bool hasBox = options & (kOpaque | kClipped);
    Rect box;
    if (hasBox)
        box = {mapX(r.word(4)), mapY(r.word(5)), mapX(r.word(6)), mapY(r.word(7))};
    const auto rest = r.from(hasBox ? 8 : 4);
    const size_t length = std::min<size_t>(r.unsignedWord(2), rest.size());
    const size_t padded = std::min(length + length % 2, rest.size());
    text({r.word(1), r.word(0)}, {reinterpret_cast<const char *>(rest.data()), length}, rest.subspan(padded),
         hasBox ? &box : nullptr, options & kOpaque, options & kClipped);
}

Error Player::play(uint16_t function, const Record &r) {
    // Fixed parameters are as many words as the function's high byte says;
    // those with data after them are checked where it's read. SelectPalette
    // has one, though its number says two.
    if (r.words() < size_t(function >> 8) && function != kSelectPalette && function != kTextOut &&
        function != kExtTextOut && function != kPolygon && function != kPolyline && function != kPolyPolygon &&
        function != kEscape)
        return Error::fail("A record in the metafile is too short");
    switch (function) {
    case kSaveDC:
        if (_saved.size() < kMaxSavedContexts)
            _saved.push_back(_dc);
        break;
    case kRestoreDC: {
        // Below 0: that many back; above: the one so numbered from 1.
        const int n = r.word(0);
        const int index = n < 0 ? int(_saved.size()) + n : n - 1;
        if (index >= 0 && size_t(index) < _saved.size()) {
            _dc = _saved[size_t(index)];
            _saved.resize(size_t(index));
        }
        break;
    }
    case kSetBkMode:
        _dc.opaque = r.word(0) != 1;
        break;
    case kSetROP2:
        _dc.rop2 = r.word(0);
        break;
    case kSetPolyFillMode:
        _dc.winding = r.word(0) == 2;
        break;
    case kSetTextAlign:
        _dc.textAlign = r.word(0);
        break;
    case kSetBkColor:
        _dc.backColor = r.dword(0);
        break;
    case kSetTextColor:
        _dc.textColor = r.dword(0);
        break;
    // The window always fills the picture, whatever the mode.
    case kSetMapMode:
    // These change nothing here.
    case kSetRelabs:
    case kSetStretchBltMode:
    case kSetMapperFlags:
    case kRealizePalette:
    case kEscape:
        break;

    case kSetWindowOrg:
        _dc.window = {r.word(1), r.word(0)};
        break;
    case kOffsetWindowOrg:
        _dc.window.x = std::clamp(_dc.window.x + r.word(1), -shapes::kMaxCoordinate, shapes::kMaxCoordinate);
        _dc.window.y = std::clamp(_dc.window.y + r.word(0), -shapes::kMaxCoordinate, shapes::kMaxCoordinate);
        break;
    case kSetWindowExt:
        if (r.word(0) && r.word(1))
            _dc.extent = {r.word(1), r.word(0)};
        break;
    case kScaleWindowExt: {
        if (!r.word(0) || !r.word(2))
            break;
        const int64_t x = int64_t(_dc.extent.x) * r.word(3) / r.word(2);
        const int64_t y = int64_t(_dc.extent.y) * r.word(1) / r.word(0);
        if (x && y && std::abs(x) <= shapes::kMaxCoordinate && std::abs(y) <= shapes::kMaxCoordinate)
            _dc.extent = {int(x), int(y)};
        break;
    }
    case kIntersectClipRect:
        _dc.clip.clip(mappedRect(r, 0));
        break;

    case kCreatePenIndirect: {
        Pen pen;
        const int style = r.word(0) & 0xf;
        pen.style = style <= int(shapes::PenStyle::kInsideFrame) ? shapes::PenStyle(style) : shapes::PenStyle::kSolid;
        pen.width = std::abs(r.word(1));
        pen.color = r.dword(3);
        add(pen);
        break;
    }
    case kCreateBrushIndirect: {
        Brush brush;
        brush.color = r.dword(1);
        const int style = r.word(0);
        if (style == 1) {
            brush.kind = Brush::Kind::kNull;
        } else if (style == 2) {
            brush.kind = Brush::Kind::kHatched;
            brush.rows = shapes::hatch(r.word(3));
        }
        add(brush);
        break;
    }
    case kDibCreatePatternBrush: {
        Bitmap bitmap;
        const auto dib = r.from(2);
        if (r.word(1) != 0 || decodeDib(dib.data(), dib.size(), bitmap)) {
            skip(function);
            add(Unused{});
            break;
        }
        Brush brush;
        brush.kind = Brush::Kind::kPattern;
        brush.pattern = std::make_shared<const Bitmap>(std::move(bitmap));
        add(brush);
        break;
    }
    case kCreateFontIndirect: {
        Font font;
        font.height = r.word(0);
        font.width = r.word(1);
        font.weight = r.word(4);
        const auto face = r.from(9);
        const auto *begin = reinterpret_cast<const char *>(face.data());
        font.face = text::windows1252ToUtf8(std::string(begin, std::find(begin, begin + face.size(), '\0')));
        if (r.word(2)) // turned text is drawn level
            skip(function);
        add(font);
        break;
    }
    case kCreatePalette: {
        ColorTable colors;
        for (size_t i = 0; i < r.unsignedWord(1) && 2 + i * 2 + 1 < r.words(); ++i)
            colors.push_back(r.dword(2 + i * 2) & 0xffffff);
        add(std::move(colors));
        break;
    }
    case kCreatePatternBrush:
    case kCreateRegion:
        skip(function);
        add(Unused{});
        break;
    case kSelectObject:
        select(r.unsignedWord(0));
        break;
    case kSelectPalette:
        if (const size_t i = r.unsignedWord(0); i < _objects.size())
            if (const auto *palette = std::get_if<ColorTable>(&_objects[i]))
                _dc.palette = *palette;
        break;
    case kDeleteObject:
        if (const size_t i = r.unsignedWord(0); i < _objects.size())
            _objects[i] = std::monostate{};
        break;

    case kMoveTo:
        _dc.at = {r.word(1), r.word(0)};
        break;
    case kLineTo: {
        const Point to{r.word(1), r.word(0)};
        const Point points[] = {map(_dc.at), map(to)};
        outline(points, false);
        _dc.at = to;
        break;
    }
    case kPolyline:
        outline(mappedPoints(r, 1, r.unsignedWord(0)), false);
        break;
    case kPolygon: {
        const auto points = mappedPoints(r, 1, r.unsignedWord(0));
        const int counts[] = {int(points.size())};
        figure(points, counts);
        break;
    }
    case kPolyPolygon: {
        const size_t polygons = r.unsignedWord(0);
        std::vector<int> counts;
        size_t total = 0;
        for (size_t i = 0; i < polygons && 1 + i < r.words(); ++i) {
            counts.push_back(r.unsignedWord(1 + i));
            total += r.unsignedWord(1 + i);
        }
        const auto points = mappedPoints(r, 1 + polygons, total);
        if (points.size() < total)
            return Error::fail("A record in the metafile is too short");
        figure(points, counts);
        break;
    }
    case kRectangle:
    case kEllipse:
    case kRoundRect: {
        const Rect b = mappedRect(r, function == kRoundRect ? 2 : 0);
        if (b.isEmpty())
            break;
        std::vector<Point> points;
        if (function == kRectangle)
            points = {{b.left, b.top}, {b.right - 1, b.top}, {b.right - 1, b.bottom - 1}, {b.left, b.bottom - 1}};
        else if (function == kEllipse)
            points = shapes::ellipse(b);
        else
            points = shapes::roundRect(b, mapX(_dc.window.x + r.word(1)), mapY(_dc.window.y + r.word(0)));
        const int counts[] = {int(points.size())};
        figure(points, counts);
        break;
    }
    case kArc:
    case kPie:
    case kChord: {
        const Rect b = mappedRect(r, 4);
        if (b.isEmpty())
            break;
        auto points = shapes::arc(b, map({r.word(3), r.word(2)}), map({r.word(1), r.word(0)}));
        if (function == kArc) {
            outline(points, false);
            break;
        }
        if (function == kPie)
            points.emplace_back((b.left + b.right - 1) / 2, (b.top + b.bottom - 1) / 2);
        const int counts[] = {int(points.size())};
        figure(points, counts);
        break;
    }
    case kSetPixel:
        if (const Point p = map({r.word(3), r.word(2)}); _dc.clip.contains(p))
            write(p.x, p.y, resolve(r.dword(0)));
        break;

    case kPatBlt:
    case kDibBitBlt:
    case kDibStretchBlt:
    case kSetDibToDev:
    case kStretchDib:
        blitRecord(function, r);
        break;

    case kTextOut: {
        const size_t length = r.unsignedWord(0);
        const size_t after = 1 + (length + 1) / 2;
        if (after + 2 > r.words())
            return Error::fail("A record in the metafile is too short");
        text({r.word(after + 1), r.word(after)}, {reinterpret_cast<const char *>(r.bytes.data()) + 2, length}, {},
             nullptr, false, false);
        break;
    }
    case kExtTextOut:
        textRecord(r);
        break;
    default:
        skip(function);
        break;
    }
    return Error::success();
}

} // namespace

Error readMetafileInfo(std::span<const uint8_t> data, MetafileInfo &out) {
    std::span<const uint8_t> records;
    if (Error err = findRecords(data, records, out))
        return err;
    if (out.bounds.width() && out.bounds.height())
        return Error::success();
    Point origin;
    for (;;) {
        uint16_t function = 0;
        Record r;
        bool more = false;
        if (nextRecord(records, function, r, more) || !more)
            return Error::success();
        if (function == kSetWindowOrg) {
            origin = {r.word(1), r.word(0)};
            // The origin may come after the size.
            if (out.bounds.width())
                out.bounds = {origin.x, origin.y, origin.x + out.bounds.width(), origin.y + out.bounds.height()};
        } else if (function == kSetWindowExt && !out.bounds.width() && r.word(0) && r.word(1)) {
            out.bounds = {origin.x, origin.y, origin.x + r.word(1), origin.y + r.word(0)};
        } else if (function >> 8 > 2 && out.bounds.width()) {
            return Error::success(); // drawing has begun
        }
    }
}

Error drawMetafile(std::span<const uint8_t> data, Image &target, const MetafileOptions &options) {
    MetafileInfo info;
    std::span<const uint8_t> records;
    if (Error err = findRecords(data, records, info))
        return err;
    if (target.w <= 0 || target.h <= 0 || target.rgba.size() < size_t(target.w) * size_t(target.h) * 4)
        return Error::fail("There's no picture to draw the metafile on");
    Player player(target, info.bounds, options);
    for (;;) {
        uint16_t function = 0;
        Record r;
        bool more = false;
        if (Error err = nextRecord(records, function, r, more))
            return err;
        if (!more)
            return Error::success();
        if (Error err = player.play(function, r))
            return err;
    }
}

Error drawHelpMetafile(std::span<const uint8_t> data, winhelp::Picture &picture) {
    Image image{picture.width, picture.height, std::move(picture.rgba)};
    const Error err = drawMetafile(data, image);
    picture.rgba = std::move(image.rgba);
    return err;
}

} // namespace reluva::image
