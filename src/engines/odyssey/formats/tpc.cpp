// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/formats/tpc.h"

#include "common/bytes.h"
#include "image/dxt.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <string>
#include <string_view>
#include <cstring>

namespace reluva::odyssey {

namespace {

constexpr size_t kHeaderBytes = 128;

bool powerOfTwo(int n) {
    return n > 0 && (n & (n - 1)) == 0;
}

size_t levelBytes(TPC::Format format, int w, int h) {
    switch (format) {
    case TPC::Format::kDXT1:
        return image::dxtBytes(image::DXTFormat::kDXT1, w, h);
    case TPC::Format::kDXT5:
        return image::dxtBytes(image::DXTFormat::kDXT5, w, h);
    case TPC::Format::kRGBA:
        return size_t(w) * size_t(h) * 4;
    case TPC::Format::kRGB:
        return size_t(w) * size_t(h) * 3;
    case TPC::Format::kGrey:
        return size_t(w) * size_t(h);
    }
    return 0;
}

// The levels of a layer from `at`, `count` of them halving to no less than 1.
std::vector<TPC::Level> chain(TPC::Format format, int w, int h, int count, size_t &at) {
    std::vector<TPC::Level> out;
    for (int i = 0; i < count; ++i) {
        const size_t size = levelBytes(format, w, h);
        out.push_back({w, h, at, size});
        at += size;
        w = std::max(1, w / 2);
        h = std::max(1, h / 2);
    }
    return out;
}

// The levels of a whole chain: to 1 on the longer side.
int wholeChain(int w, int h) {
    int n = 1;
    for (int side = std::max(w, h); side > 1; side /= 2)
        ++n;
    return n;
}

// Whether a byte can be a TXI's: printable ASCII, a tab, CR or LF
// (txi.md, Lines).
bool textByte(uint8_t c) {
    return (c >= 0x20 && c < 0x7f) || c == '\t' || c == '\r' || c == '\n';
}

bool textFrom(const std::vector<uint8_t> &bytes, size_t at) {
    return std::all_of(bytes.begin() + std::ptrdiff_t(at), bytes.end(), textByte);
}

// An animated sheet's frames, from the run of text bytes at the file's
// end. The pixels before it may end in bytes that look like text, joined
// to its first line, so the keywords are looked for anywhere in it.
std::array<int, 2> sheetFrames(const std::vector<uint8_t> &bytes) {
    size_t start = bytes.size();
    while (start > kHeaderBytes && textByte(bytes[start - 1]))
        --start;
    std::string tail(reinterpret_cast<const char *>(bytes.data() + start), bytes.size() - start);
    std::transform(tail.begin(), tail.end(), tail.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    if (tail.find("proceduretype cycle") == std::string::npos)
        return {1, 1};
    // The number after a keyword's last place, 1 without one.
    const auto count = [&](std::string_view key) {
        const size_t at = tail.rfind(key);
        if (at == std::string::npos)
            return 1;
        size_t i = at + key.size();
        while (i < tail.size() && (tail[i] == ' ' || tail[i] == '\t'))
            ++i;
        int n = 0;
        for (; i < tail.size() && tail[i] >= '0' && tail[i] <= '9' && n < 4096; ++i)
            n = n * 10 + (tail[i] - '0');
        return std::max(1, n);
    };
    return {count("numx"), count("numy")};
}
} // namespace

const char *TPC::name(Format format) {
    switch (format) {
    case Format::kDXT1:
        return "DXT1";
    case Format::kDXT5:
        return "DXT5";
    case Format::kRGBA:
        return "RGBA";
    case Format::kRGB:
        return "RGB";
    case Format::kGrey:
        return "grey";
    }
    return "?";
}

Error TPC::load(std::vector<uint8_t> bytes) {
    *this = {};
    if (bytes.size() < kHeaderBytes)
        return Error::fail("a TPC's header is 128 bytes; this has " + std::to_string(bytes.size()));
    const bool compressed = readLE32(bytes.data()) != 0;
    float mean = 0;
    std::memcpy(&mean, bytes.data() + 4, 4);
    const int w = readLE16(bytes.data() + 8);
    const int h = readLE16(bytes.data() + 10);
    const int encoding = bytes[12];
    const int levels = bytes[13];
    // The size field and the encoding together give the format (tpc.md).
    Format format{};
    if (compressed && encoding == 2)
        format = Format::kDXT1;
    else if (compressed && encoding == 4)
        format = Format::kDXT5;
    else if (!compressed && encoding == 4)
        format = Format::kRGBA;
    else if (!compressed && encoding == 2)
        format = Format::kRGB;
    else if (!compressed && encoding == 1)
        format = Format::kGrey;
    else
        return Error::fail("a TPC's encoding " + std::to_string(encoding) + (compressed ? ", compressed," : "") +
                           " isn't one the game's have");
    if (!powerOfTwo(w) || h <= 0 || levels < 1)
        return Error::fail("a TPC of " + std::to_string(w) + " x " + std::to_string(h) + " and " +
                           std::to_string(levels) + " levels isn't one the game's have");

    // Where the pixels end isn't in the header: a sheet of frames is known
    // only by its TXI, which follows them. Each layout is tried, and the
    // one taken whose pixels are followed by text alone to the end.
    _format = format;
    _alphaMean = mean;
    std::vector<std::vector<Level>> layers;
    size_t at = kHeaderBytes;
    if (h == 6 * w) {
        // Every cube map in the game is so, and nothing else is: six square
        // faces, each with its chain (tpc.md, Cube maps).
        for (int face = 0; face < 6; ++face)
            layers.push_back(chain(format, w, w, levels, at));
        _cube = true;
    } else {
        layers.push_back(chain(format, w, h, levels, at));
        const std::array<int, 2> frames = sheetFrames(bytes);
        if ((at > bytes.size() || !textFrom(bytes, at)) && frames[0] * frames[1] > 1 && w % frames[0] == 0 &&
            h % frames[1] == 0) {
            // An animated sheet: its frames one after another, each with its
            // whole chain though the header says one level (tpc.md).
            const int fw = w / frames[0];
            const int fh = h / frames[1];
            layers.clear();
            at = kHeaderBytes;
            for (int frame = 0; frame < frames[0] * frames[1]; ++frame)
                layers.push_back(chain(format, fw, fh, wholeChain(fw, fh), at));
        }
    }
    if (at > bytes.size())
        return Error::fail("a TPC's pixels need " + std::to_string(at) + " bytes; the file has " +
                           std::to_string(bytes.size()));
    // What follows is the TXI, in every texture of the game: anything else
    // means the layout is wrong.
    if (!textFrom(bytes, at))
        return Error::fail("a TPC's " + std::to_string(bytes.size() - at) + " bytes after its pixels aren't a TXI");
    _layers = std::move(layers);
    _text.assign(reinterpret_cast<const char *>(bytes.data() + at), bytes.size() - at);
    _txi = TXI(_text);
    _bytes = std::move(bytes);
    return {};
}

Error TPC::decode(size_t layer, size_t level, image::Image &out) const {
    out = {};
    if (layer >= _layers.size() || level >= _layers[layer].size())
        return Error::fail("the texture has no layer " + std::to_string(layer) + " level " + std::to_string(level));
    const Level &l = _layers[layer][level];
    const uint8_t *p = _bytes.data() + l.offset;
    if (_format == Format::kDXT1 || _format == Format::kDXT5) {
        const image::DXTFormat f = _format == Format::kDXT1 ? image::DXTFormat::kDXT1 : image::DXTFormat::kDXT5;
        if (Error err = image::decodeDXT(f, p, l.size, l.width, l.height, out))
            return err;
    } else {
        out.w = l.width;
        out.h = l.height;
        out.rgba.resize(size_t(l.width) * size_t(l.height) * 4);
        const size_t step = _format == Format::kRGBA ? 4 : _format == Format::kRGB ? 3 : 1;
        for (size_t i = 0; i < size_t(l.width) * size_t(l.height); ++i) {
            const uint8_t *in = p + i * step;
            uint8_t *px = out.rgba.data() + i * 4;
            px[0] = in[0];
            px[1] = step >= 3 ? in[1] : in[0];
            px[2] = step >= 3 ? in[2] : in[0];
            px[3] = step == 4 ? in[3] : 255;
        }
    }
    // The file's rows run from the bottom up (tpc.md, inferred).
    const size_t row = size_t(out.w) * 4;
    for (int y = 0; y < out.h / 2; ++y)
        std::swap_ranges(out.rgba.begin() + std::ptrdiff_t(y * row), out.rgba.begin() + std::ptrdiff_t((y + 1) * row),
                         out.rgba.begin() + std::ptrdiff_t((out.h - 1 - y) * row));
    return {};
}

} // namespace reluva::odyssey
