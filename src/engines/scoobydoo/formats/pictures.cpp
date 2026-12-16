// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The pictures' table, and their pixels: packed or not, with a palette or
// not, as runs or as whole rows
// (docs/engines/scoobydoo/games/jinx/formats/mmfw.md, The pictures).

#include "engines/scoobydoo/formats/pictures.h"

#include <cstddef>

namespace reluva::scoobydoo {

namespace {

constexpr uint16_t kTableVersion = 12; // checked at 0x413e70
constexpr size_t kPaletteBytes = 256 * 4;

// The packed stream's bytes, failing past its end.
class PackedReader {
public:
    explicit PackedReader(const std::vector<uint8_t> &data) : _data(data) {}

    bool ok() const { return _ok; }
    size_t pos() const { return _pos; }

    uint8_t byte() {
        if (_pos >= _data.size()) {
            _ok = false;
            return 0;
        }
        return _data[_pos++];
    }
    // The byte two back: its low 2 bits say how many literals follow a copy.
    uint8_t before() const { return _pos >= 2 ? _data[_pos - 2] : 0; }
    // A length of 0 goes on in the bytes after it: 255 for each 0, then
    // `base` and the first that isn't.
    uint32_t longLength(uint32_t base) {
        uint32_t n = 0;
        while (_ok && _pos < _data.size() && _data[_pos] == 0) {
            n += 255;
            _pos++;
        }
        return n + base + byte();
    }
    void literals(std::vector<uint8_t> &out, uint32_t n) {
        if (_pos + n > _data.size()) {
            _ok = false;
            return;
        }
        out.insert(out.end(), _data.begin() + std::ptrdiff_t(_pos), _data.begin() + std::ptrdiff_t(_pos + n));
        _pos += n;
    }

private:
    const std::vector<uint8_t> &_data;
    size_t _pos = 0;
    bool _ok = true;
};

// Byte by byte, as a copy may overlap what it's making.
bool copyBack(std::vector<uint8_t> &out, uint32_t distance, uint32_t n) {
    if (distance == 0 || distance > out.size())
        return false;
    const size_t from = out.size() - distance;
    for (uint32_t i = 0; i < n; ++i)
        out.push_back(out[from + i]);
    return true;
}

uint16_t be16(const std::vector<uint8_t> &d, size_t at) {
    return uint16_t(d[at] << 8 | d[at + 1]);
}

} // namespace

Error unpackPicture(const std::vector<uint8_t> &packed, size_t size, std::vector<uint8_t> &out) {
    out.clear();
    out.reserve(size);
    PackedReader in(packed);
    // What the next code byte means depends on what came before it: after a
    // long literal run a small code is a short copy from far back, and
    // after a copy its trailing literals are in the code two bytes back.
    enum class Next { kLiterals, kAfterLiterals, kCopy, kTrailing };
    Next next = Next::kLiterals;
    uint32_t code = 0;
    const auto fail = [&](const char *why) {
        out.clear();
        return Error::fail(std::string("The picture's packed bytes ") + why);
    };

    if (!packed.empty() && packed[0] > 17) {
        const uint32_t n = uint32_t(in.byte()) - 17;
        in.literals(out, n);
        if (n < 4) {
            code = in.byte();
            next = Next::kCopy;
        } else {
            next = Next::kAfterLiterals;
        }
    }
    while (in.ok()) {
        if (next == Next::kLiterals) {
            code = in.byte();
            if (code >= 16) {
                next = Next::kCopy;
                continue;
            }
            const uint32_t n = code == 0 ? in.longLength(15) : code;
            in.literals(out, n + 3);
            next = Next::kAfterLiterals;
            continue;
        }
        if (next == Next::kAfterLiterals) {
            code = in.byte();
            if (code >= 16) {
                next = Next::kCopy;
                continue;
            }
            const uint32_t distance = 1 + 0x800 + (code >> 2) + (uint32_t(in.byte()) << 2);
            if (!copyBack(out, distance, 3))
                return fail("reach back before their start");
            next = Next::kTrailing;
            continue;
        }
        if (next == Next::kTrailing) {
            const uint32_t n = in.before() & 3;
            if (n == 0) {
                next = Next::kLiterals;
                continue;
            }
            in.literals(out, n);
            code = in.byte();
            next = Next::kCopy;
            continue;
        }
        // A copy: its length and distance packed by the code's size.
        uint32_t distance = 0;
        uint32_t n = 0;
        if (code >= 64) {
            distance = 1 + ((code >> 2) & 7) + (uint32_t(in.byte()) << 3);
            n = (code >> 5) + 1;
        } else if (code >= 32) {
            n = (code & 31) == 0 ? in.longLength(31) : code & 31;
            const uint32_t low = in.byte();
            distance = 1 + (low >> 2) + (uint32_t(in.byte()) << 6);
            n += 2;
        } else if (code >= 16) {
            n = (code & 7) == 0 ? in.longLength(7) : code & 7;
            const uint32_t low = in.byte();
            distance = ((code & 8) << 11) + (low >> 2) + (uint32_t(in.byte()) << 6);
            // A copy from no distance at all ends the stream.
            if (distance == 0)
                break;
            distance += 0x4000;
            n += 2;
        } else {
            distance = 1 + (code >> 2) + (uint32_t(in.byte()) << 2);
            n = 2;
        }
        if (!in.ok())
            break;
        if (!copyBack(out, distance, n))
            return fail("reach back before their start");
        next = Next::kTrailing;
    }
    if (!in.ok())
        return fail("run out");
    if (out.size() != size)
        return fail(("come to " + std::to_string(out.size()) + " bytes, not " + std::to_string(size)).c_str());
    return {};
}

Error decodePicture(const PictureInfo &info, const std::vector<uint8_t> &bytes, image::Image &out) {
    const int w = info.width;
    const int h = info.height;
    out.w = w;
    out.h = h;
    out.rgba.assign(size_t(w) * size_t(h) * 4, 0);
    const bool palette = info.flags & kPicturePalette;
    const size_t start = palette ? kPaletteBytes : 0;
    const size_t unit = palette ? 1 : 4;
    const auto bad = [&](const std::string &why) {
        out.rgba.clear();
        return Error::fail("The picture's " + why);
    };
    if (bytes.size() < start)
        return bad("palette is cut short");
    const auto put = [&](int x, int y, size_t at) {
        const uint8_t *c = palette ? bytes.data() + size_t(bytes[at]) * 4 : bytes.data() + at;
        uint8_t *p = out.pixel(x, y);
        p[0] = c[1];
        p[1] = c[2];
        p[2] = c[3];
        p[3] = uint8_t(255 - c[0]);
    };

    if (!(info.flags & kPictureRuns)) {
        // Each row is padded to 4 bytes.
        const size_t stride = (size_t(w) * unit + 3) & ~size_t(3);
        if (bytes.size() != start + stride * size_t(h))
            return bad("rows don't fit its size");
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                put(x, y, start + size_t(y) * stride + size_t(x) * unit);
        return {};
    }

    // 2h+1 offsets from the table's start: each row's runs, then each
    // row's pixels; the runs' end is the pixels' start.
    const size_t tableEnd = start + (2 * size_t(h) + 1) * 2;
    if (bytes.size() < tableEnd)
        return bad("row table is cut short");
    for (int y = 0; y < h; ++y) {
        size_t run = start + be16(bytes, start + 2 * size_t(y));
        const size_t runEnd = start + be16(bytes, start + 2 * size_t(y + 1));
        size_t pixel = start + be16(bytes, start + 2 * size_t(h + y));
        const size_t pixelEnd = start + be16(bytes, start + 2 * size_t(h + y + 1));
        if (runEnd > bytes.size() || pixelEnd > bytes.size() || run > runEnd || pixel > pixelEnd)
            return bad("row " + std::to_string(y) + " is outside it");
        int x = 0;
        bool draw = false;
        // The last row's runs may end in padding, which aligns the pixels
        // after them to 4 bytes: the row ends when it's full.
        while (run < runEnd && x < w) {
            const int n = bytes[run++];
            if (x + n > w)
                return bad("row " + std::to_string(y) + " runs past its width");
            if (draw) {
                if (pixel + size_t(n) * unit > pixelEnd)
                    return bad("row " + std::to_string(y) + " runs out of pixels");
                for (int i = 0; i < n; ++i, pixel += unit)
                    put(x + i, y, pixel);
            }
            x += n;
            draw = !draw;
        }
        if (x != w || pixel != pixelEnd)
            return bad("row " + std::to_string(y) + " doesn't come to its width");
    }
    return {};
}

Error PictureFile::open(const std::filesystem::path &path) {
    _pictures.clear();
    if (Error e = _file.open(path))
        return e;
    if (_file.kind() != ResourceKind::kPictures)
        return Error::fail(path.string() + " isn't a pictures file");
    std::vector<uint8_t> table;
    if (Error e = _file.readTables(table))
        return e;
    const size_t n = _file.entries().size();
    // A field at a time for every picture: two bytes, the sizes, the
    // unpacked sizes and a byte.
    const size_t need = 2 + n * (1 + 1 + 4 + 4 + 1);
    if (table.size() < need || be16(table, 0) != kTableVersion)
        return Error::fail(path.string() + "'s pictures' table is cut short or of another version");
    _pictures.resize(n);
    size_t at = 2;
    for (PictureInfo &p : _pictures)
        p.kind = table[at++];
    for (PictureInfo &p : _pictures)
        p.flags = table[at++];
    for (PictureInfo &p : _pictures) {
        p.height = be16(table, at);
        p.width = be16(table, at + 2);
        at += 4;
    }
    for (PictureInfo &p : _pictures) {
        p.unpackedSize = uint32_t(be16(table, at)) << 16 | be16(table, at + 2);
        at += 4;
    }
    for (PictureInfo &p : _pictures)
        p.hasPalette = table[at++];
    return {};
}

Error PictureFile::read(size_t index, image::Image &out) const {
    if (index >= _pictures.size())
        return Error::fail("No picture " + std::to_string(index));
    const PictureInfo &info = _pictures[index];
    std::vector<uint8_t> bytes;
    if (Error e = _file.read(index, bytes))
        return e;
    if (info.unpackedSize) {
        std::vector<uint8_t> unpacked;
        if (Error e = unpackPicture(bytes, info.unpackedSize, unpacked))
            return e;
        bytes.swap(unpacked);
    }
    if (Error e = decodePicture(info, bytes, out))
        return Error::fail(_file.entries()[index].name + ": " + e.message);
    return {};
}

} // namespace reluva::scoobydoo
