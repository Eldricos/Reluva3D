// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/video_codecs.h"

#include "emulation/x86/win32.h"
#include "video/avi.h"
#include "video/frame_decoder.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr const char *kDll = "MSVFW32.dll";

// Messages, answers and flags, as vfw.h has them.
constexpr uint32_t kGetInfo = 0x5002;
constexpr uint32_t kGetFormat = 0x400a;
constexpr uint32_t kQuery = 0x400b;
constexpr uint32_t kBegin = 0x400c;
constexpr uint32_t kDecompress = 0x400d;
constexpr uint32_t kEnd = 0x400e;
constexpr uint32_t kGetPalette = 0x401e;
constexpr uint32_t kSetPalette = 0x401d;
constexpr uint32_t kExBegin = 0x403c;
constexpr uint32_t kExQuery = 0x403d;
constexpr uint32_t kExDecompress = 0x403e;
constexpr uint32_t kExEnd = 0x403f;
constexpr uint32_t kOk = 0;
constexpr uint32_t kUnsupported = uint32_t(-1);
constexpr uint32_t kBadFormat = uint32_t(-2);
constexpr uint32_t kBadHandle = uint32_t(-8);
constexpr uint32_t kError = uint32_t(-100);
constexpr uint32_t kHurryUp = 0x80000000;   // not to be shown: nothing's written
constexpr uint32_t kNullFrame = 0x10000000; // the last frame again
constexpr uint32_t kModeDecompress = 2;
constexpr uint32_t kModeFastDecompress = 3;
constexpr uint32_t kModeQuery = 4;

constexpr uint32_t kHeaderSize = 40; // a BITMAPINFOHEADER's
constexpr uint32_t kBitFields = 3;

struct Header {
    uint32_t size = 0;
    int width = 0;
    int height = 0; // less than 0: top down
    int bits = 0;
    uint32_t compression = 0;
    uint32_t bytes = 0; // the picture's
    uint32_t colors = 0;
};

bool readHeader(const Cpu &c, uint32_t at, Header &h) {
    if (!c.valid(at, kHeaderSize))
        return false;
    h.size = c.read32(at);
    h.width = int(c.read32(at + 4));
    h.height = int(c.read32(at + 8));
    h.bits = c.read16(at + 14);
    h.compression = c.read32(at + 16);
    h.bytes = c.read32(at + 20);
    h.colors = c.read32(at + 32);
    if (h.bits <= 8) {
        const uint32_t most = 1u << h.bits;
        h.colors = h.colors && h.colors < most ? h.colors : most;
    }
    return h.size >= kHeaderSize && h.size < 0x1000 && h.width > 0 && h.height != 0 && h.height != INT32_MIN;
}

// Of a row of whole DWORDs.
int64_t strideOf(int width, int bits) {
    return (int64_t(width) * bits + 31) / 32 * 4;
}

// One stream of frames being decompressed.
struct Codec : KernelObject {
    uint32_t handler = 0;
    std::unique_ptr<video::FrameDecoder> decoder;
    Header format; // what it was made for
    // Of 8 bits or fewer: the decoder's picture has indices for its blues.
    bool indexed = false;

    // Makes the decoder for frames of a format, unless it has it.
    bool prepare(const Header &h) {
        if (decoder && h.width == format.width && h.height == format.height && h.bits == format.bits &&
            h.compression == format.compression)
            return true;
        decoder = video::makeWindowsDecoder(h.compression, h.width, std::abs(h.height), h.bits, h.height < 0);
        format = h;
        indexed = h.bits <= 8;
        if (decoder && indexed) {
            video::MoviePalette numbers;
            for (uint32_t i = 0; i < numbers.size(); ++i)
                numbers[i] = i;
            decoder->setPalette(numbers);
        }
        return decoder != nullptr;
    }
    // Cinepak's pictures are in RGB, or greys, whatever its header says.
    bool hasIndices() const { return indexed && format.compression != avi::fourcc("cvid"); }
};

// The part of a picture to write, and where in the other.
struct Places {
    int toX = 0;
    int toY = 0;
    int toWidth = 0;
    int toHeight = 0;
    int fromX = 0;
    int fromY = 0;
    int fromWidth = 0;
    int fromHeight = 0;
};

// RGB555, or as its masks say.
struct Masks {
    uint32_t red = 0x7c00;
    uint32_t green = 0x03e0;
    uint32_t blue = 0x001f;
};

uint32_t packed(uint32_t rgb, const Masks &m) {
    const auto part = [](uint32_t value, uint32_t mask) {
        const uint32_t lowest = mask & (~mask + 1);
        return mask ? uint32_t(uint64_t(value) * (mask / lowest) / 255) * lowest : 0u;
    };
    return part(rgb >> 16 & 0xff, m.red) | part(rgb >> 8 & 0xff, m.green) | part(rgb & 0xff, m.blue);
}

} // namespace

struct VideoCodecs::State {
    explicit State(Win32Process &p) : process(p) {}

    Win32Process &process;
    // DrawDibOpen's: a stream each, and the memory its pictures go through.
    struct Drawn {
        Codec codec;
        uint32_t block = 0;
        uint32_t size = 0;
    };
    std::map<uint32_t, Drawn> drawn;

    static bool canDecode(uint32_t handler) {
        return video::makeWindowsDecoder(handler, 16, 16, 8) || video::makeWindowsDecoder(handler, 16, 16, 24);
    }
    uint32_t open(uint32_t type, uint32_t handler, uint32_t mode);
    uint32_t send(Cpu &c, Codec &codec, uint32_t message, uint32_t first, uint32_t second);
    static uint32_t query(const Cpu &c, Codec &codec, uint32_t input, uint32_t output);
    static uint32_t getFormat(Cpu &c, uint32_t input, uint32_t output);
    static uint32_t getInfo(Cpu &c, uint32_t handler, uint32_t out, uint32_t size);
    static uint32_t decompress(Cpu &c, Codec &codec, uint32_t flags, uint32_t input, uint32_t data, uint32_t output,
                               uint32_t pixels, const Places *places);
    uint32_t draw(Cpu &c, uint32_t before);
};

uint32_t VideoCodecs::State::open(uint32_t type, uint32_t handler, uint32_t mode) {
    // Its name may be in capitals.
    if ((type | 0x20202020) != avi::fourcc("vidc") ||
        (mode != kModeDecompress && mode != kModeFastDecompress && mode != kModeQuery) || !canDecode(handler))
        return 0;
    auto codec = std::make_shared<Codec>();
    codec->handler = handler;
    return process.addHandle(codec);
}

uint32_t VideoCodecs::State::query(const Cpu &c, Codec &codec, uint32_t input, uint32_t output) {
    Header in;
    if (!readHeader(c, input, in) || !codec.prepare(in))
        return kBadFormat;
    if (!output)
        return kOk;
    Header out;
    if (!readHeader(c, output, out))
        return kBadFormat;
    if (out.bits == 8)
        return codec.hasIndices() && out.compression == 0 ? kOk : kBadFormat;
    const bool plain = out.compression == 0 && (out.bits == 16 || out.bits == 24 || out.bits == 32);
    return plain || (out.compression == kBitFields && (out.bits == 16 || out.bits == 32)) ? kOk : kBadFormat;
}

// The format a stream's frames are best written in: their own 8 bits and
// colours, else 24 bits. With nowhere to write it, its size.
uint32_t VideoCodecs::State::getFormat(Cpu &c, uint32_t input, uint32_t output) {
    Header in;
    if (!readHeader(c, input, in))
        return kBadFormat;
    const bool indexed = in.bits <= 8 && in.compression != avi::fourcc("cvid");
    const uint32_t size = kHeaderSize + (indexed ? 256 * 4 : 0);
    if (!output)
        return size;
    if (!c.valid(output, size))
        return kBadFormat;
    const int bits = indexed ? 8 : 24;
    const int height = std::abs(in.height);
    for (uint32_t at = 0; at < size; at += 4)
        c.write32(output + at, 0);
    c.write32(output, kHeaderSize);
    c.write32(output + 4, uint32_t(in.width));
    c.write32(output + 8, uint32_t(height));
    c.write16(output + 12, 1);
    c.write16(output + 14, uint16_t(bits));
    c.write32(output + 20, uint32_t(strideOf(in.width, bits) * height));
    if (indexed) {
        c.write32(output + 32, 256);
        for (uint32_t i = 0; i < in.colors; ++i)
            c.write32(output + kHeaderSize + i * 4, c.read32(input + in.size + i * 4));
    }
    return kOk;
}

// ICINFO: its size, type, handler, flags, versions, and three names of 16,
// 128 and 128 wide characters.
uint32_t VideoCodecs::State::getInfo(Cpu &c, uint32_t handler, uint32_t out, uint32_t size) {
    constexpr uint32_t kSize = 568;
    if (size < kSize || !c.valid(out, kSize))
        return 0;
    for (uint32_t at = 0; at < kSize; at += 4)
        c.write32(out + at, 0);
    c.write32(out, kSize);
    c.write32(out + 4, avi::fourcc("vidc"));
    c.write32(out + 8, handler);
    c.write32(out + 12, 0x4); // VIDCF_TEMPORAL
    c.write32(out + 16, 0x10000);
    c.write32(out + 20, 0x104);
    const std::string name = "Reluva";
    for (uint32_t i = 0; i < name.size(); ++i) {
        c.write16(out + 24 + i * 2, uint8_t(name[i]));
        c.write16(out + 56 + i * 2, uint8_t(name[i]));
    }
    return kSize;
}

uint32_t VideoCodecs::State::decompress(Cpu &c, Codec &codec, uint32_t flags, uint32_t input, uint32_t data,
                                        uint32_t output, uint32_t pixels, const Places *places) {
    Header in;
    if (!readHeader(c, input, in) || !codec.prepare(in))
        return kBadFormat;
    if (!(flags & kNullFrame) && in.bytes) {
        if (!c.valid(data, in.bytes) || !codec.decoder->decode(c.memory().data() + data, in.bytes))
            return kError;
    }
    if (flags & kHurryUp)
        return kOk;
    Header out;
    if (query(c, codec, input, output) != kOk || !readHeader(c, output, out))
        return kBadFormat;
    const Surface &s = codec.decoder->surface();
    const int height = std::abs(out.height);
    const int64_t stride = strideOf(out.width, out.bits);
    if (stride * height > INT32_MAX || !c.valid(pixels, uint32_t(stride * height)))
        return kBadFormat;
    const Places at = places ? *places : Places{0, 0, out.width, height, 0, 0, s.w, s.h};
    if (at.toWidth <= 0 || at.toHeight <= 0 || at.fromWidth <= 0 || at.fromHeight <= 0)
        return kBadFormat;
    Masks masks;
    if (out.compression == kBitFields)
        masks = {c.read32(output + kHeaderSize), c.read32(output + kHeaderSize + 4),
                 c.read32(output + kHeaderSize + 8)};
    else if (out.bits != 16)
        masks = {0xff0000, 0xff00, 0xff};
    std::array<uint32_t, 256> colors{};
    if (codec.hasIndices())
        for (uint32_t i = 0; i < in.colors; ++i)
            colors[i] = c.read32(input + in.size + i * 4) & 0xffffff;

    const auto bytes = uint32_t(out.bits / 8);
    for (int64_t y = std::max<int64_t>(0, -int64_t(at.toY)); y < at.toHeight && y < int64_t(height) - at.toY; ++y) {
        const int64_t fromY = at.fromY + y * at.fromHeight / at.toHeight;
        const int64_t row = out.height > 0 ? height - 1 - (at.toY + y) : at.toY + y;
        if (fromY < 0 || fromY >= s.h)
            continue;
        const uint8_t *line = s.row(int(fromY));
        for (int64_t x = std::max<int64_t>(0, -int64_t(at.toX)); x < at.toWidth && x < int64_t(out.width) - at.toX;
             ++x) {
            const int64_t fromX = at.fromX + x * at.fromWidth / at.toWidth;
            if (fromX < 0 || fromX >= s.w)
                continue;
            const uint8_t *p = line + fromX * 4;
            const auto to = uint32_t(pixels + row * stride + (at.toX + x) * bytes);
            if (bytes == 1) {
                c.write8(to, p[2]);
                continue;
            }
            const uint32_t rgb = codec.hasIndices() ? colors[p[2]] : uint32_t(p[0]) << 16 | uint32_t(p[1]) << 8 | p[2];
            const uint32_t v = packed(rgb, masks);
            c.write16(to, uint16_t(v));
            if (bytes == 3)
                c.write8(to + 2, uint8_t(v >> 16));
            else if (bytes == 4)
                c.write16(to + 2, uint16_t(v >> 16));
        }
    }
    return kOk;
}

uint32_t VideoCodecs::State::send(Cpu &c, Codec &codec, uint32_t message, uint32_t first, uint32_t second) {
    // ICDECOMPRESS and ICDECOMPRESSEX: flags, a format and its data, a
    // format and its pixels; then the first's chunk, or the second's places.
    const auto field = [&](int i) { return c.read32(first + uint32_t(i) * 4); };
    switch (message) {
    case kGetInfo:
        return getInfo(c, codec.handler, first, second);
    case kGetFormat:
        return getFormat(c, first, second);
    case kQuery:
        return query(c, codec, first, second);
    case kBegin:
        // From the start of a movie, or another one.
        codec.decoder = nullptr;
        return query(c, codec, first, second);
    case kDecompress:
        if (!c.valid(first, 20))
            return kBadFormat;
        return decompress(c, codec, field(0), field(1), field(2), field(3), field(4), nullptr);
    case kGetPalette: {
        Header in;
        if (!readHeader(c, first, in) || in.bits > 8)
            return kBadFormat;
        return getFormat(c, first, second);
    }
    case kEnd:
    case kExEnd:
    case kSetPalette:
        return kOk;
    case kExQuery:
        return c.valid(first, 20) ? query(c, codec, field(1), field(3)) : kBadFormat;
    case kExBegin:
        if (!c.valid(first, 20))
            return kBadFormat;
        codec.decoder = nullptr;
        return query(c, codec, field(1), field(3));
    case kExDecompress: {
        if (!c.valid(first, 52))
            return kBadFormat;
        const Places places{int(field(5)), int(field(6)),  int(field(7)),  int(field(8)),
                            int(field(9)), int(field(10)), int(field(11)), int(field(12))};
        return decompress(c, codec, field(0), field(1), field(2), field(3), field(4), &places);
    }
    default:
        return kUnsupported;
    }
}

// DrawDibDraw(hdd, dc, x, y, width, height, header, bits, source x, y,
// width, height, flags): a compressed picture decompressed, then drawn as an
// uncompressed one is, by `before`.
uint32_t VideoCodecs::State::draw(Cpu &c, uint32_t before) {
    constexpr uint32_t kUpdate = 0x2;
    constexpr uint32_t kDontDraw = 0x10;
    std::vector<uint32_t> arguments(13);
    for (int i = 0; i < 13; ++i)
        arguments[size_t(i)] = c.arg(i);
    const auto pass = [&] {
        uint32_t result = 0;
        if (Error e = c.call(before, arguments, result))
            c.abort(e.message);
        return result;
    };
    Header in;
    const auto found = drawn.find(c.arg(0));
    if (found == drawn.end() || !readHeader(c, c.arg(6), in) || in.compression == 0 || in.compression == kBitFields)
        return pass();
    Drawn &d = found->second;
    if (!d.codec.prepare(in))
        return 0;
    const uint32_t flags = arguments[12];
    // The picture's format, then its pixels.
    constexpr uint32_t kFormatSize = kHeaderSize + 256 * 4;
    const int64_t size = kFormatSize + strideOf(in.width, 24) * std::abs(in.height);
    if (size > INT32_MAX)
        return 0;
    if (d.size < size) {
        if (d.block)
            process.memory().free(d.block);
        d.block = process.memory().alloc(uint32_t(size));
        d.size = d.block ? uint32_t(size) : 0;
        if (!d.block)
            return 0;
    }
    getFormat(c, arguments[6], d.block);
    uint32_t how = flags & kDontDraw ? kHurryUp : 0;
    if (flags & kUpdate || !arguments[7])
        how |= kNullFrame;
    if (decompress(c, d.codec, how, arguments[6], arguments[7], d.block, d.block + kFormatSize, nullptr) != kOk)
        return 0;
    if (flags & kDontDraw)
        return 1;
    arguments[6] = d.block;
    arguments[7] = d.block + kFormatSize;
    return pass();
}

VideoCodecs::VideoCodecs(Win32Process &process) : _s(std::make_unique<State>(process)) {
    State *s = _s.get();
    const auto add = [&process](const char *name, int arguments, std::function<uint32_t(Cpu &)> function) {
        process.provideStdcall(kDll, name, arguments, std::move(function));
    };
    const auto codec = [&process](uint32_t handle) { return process.object<Codec>(handle); };
    // ICOpen(type, handler, mode)
    add("ICOpen", 3, [s](Cpu &c) { return s->open(c.arg(0), c.arg(1), c.arg(2)); });
    // ICLocate(type, handler, format in, format out, mode): one that takes the formats.
    add("ICLocate", 5, [s, codec](Cpu &c) {
        Header in;
        if (!readHeader(c, c.arg(2), in))
            return 0u;
        const uint32_t mode = c.arg(4) & 0xffff; // a WORD
        uint32_t handle = s->open(c.arg(0), c.arg(1), mode);
        if (!handle)
            handle = s->open(c.arg(0), in.compression, mode);
        if (handle && State::query(c, *codec(handle), c.arg(2), c.arg(3)) != kOk) {
            s->process.closeHandle(handle);
            return 0u;
        }
        return handle;
    });
    add("ICClose", 1,
        [s, codec](Cpu &c) { return codec(c.arg(0)) && s->process.closeHandle(c.arg(0)) ? kOk : kBadHandle; });
    // ICInfo(type, handler, ICINFO): whether there's one, and what it is.
    add("ICInfo", 3, [](Cpu &c) {
        return (c.arg(0) | 0x20202020) == avi::fourcc("vidc") && State::canDecode(c.arg(1)) &&
                       State::getInfo(c, c.arg(1), c.arg(2), 568)
                   ? 1u
                   : 0u;
    });
    add("ICGetInfo", 3, [codec](Cpu &c) {
        const auto found = codec(c.arg(0));
        return found ? State::getInfo(c, found->handler, c.arg(1), c.arg(2)) : 0u;
    });
    add("ICSendMessage", 4, [s, codec](Cpu &c) {
        const auto found = codec(c.arg(0));
        return found ? s->send(c, *found, c.arg(1), c.arg(2), c.arg(3)) : kBadHandle;
    });
    // ICDecompress(codec, flags, format, data, format, pixels), cdecl.
    process.provideCdecl(kDll, "ICDecompress", [codec](Cpu &c) {
        const auto found = codec(c.arg(0));
        return found ? State::decompress(c, *found, c.arg(1), c.arg(2), c.arg(3), c.arg(4), c.arg(5), nullptr)
                     : kBadHandle;
    });
    // ICGetDisplayFormat(codec, format in, format out, bits, width, height):
    // the format best for the display; the codec, or 0.
    add("ICGetDisplayFormat", 6, [codec](Cpu &c) {
        const auto found = codec(c.arg(0));
        Header in;
        if (!found || !readHeader(c, c.arg(1), in) || !found->prepare(in) ||
            State::getFormat(c, c.arg(1), c.arg(2)) != kOk)
            return 0u;
        const uint32_t bits = c.arg(3);
        if ((bits == 16 || bits == 24 || bits == 32) && c.read16(c.arg(2) + 14) != 8) {
            c.write16(c.arg(2) + 14, uint16_t(bits));
            c.write32(c.arg(2) + 20, uint32_t(strideOf(in.width, int(bits)) * std::abs(in.height)));
        }
        return c.arg(0);
    });

    const uint32_t openBefore = process.provided(kDll, "DrawDibOpen");
    add("DrawDibOpen", 0, [s, openBefore](Cpu &c) {
        uint32_t handle = 0;
        if (Error e = c.call(openBefore, {}, handle))
            c.abort(e.message);
        if (handle)
            s->drawn.try_emplace(handle);
        return handle;
    });
    const uint32_t closeBefore = process.provided(kDll, "DrawDibClose");
    add("DrawDibClose", 1, [s, closeBefore](Cpu &c) {
        const uint32_t handle = c.arg(0);
        if (const auto found = s->drawn.find(handle); found != s->drawn.end()) {
            if (found->second.block)
                s->process.memory().free(found->second.block);
            s->drawn.erase(found);
        }
        uint32_t result = 0;
        if (Error e = c.call(closeBefore, {handle}, result))
            c.abort(e.message);
        return result;
    });
    add("DrawDibDraw", 13, [s, before = process.provided(kDll, "DrawDibDraw")](Cpu &c) { return s->draw(c, before); });
    // DrawDibBegin(hdd, dc, width, height, header, source width, height,
    // flags) and the calls round playing: there's nothing to get ready but
    // the decoder, made as the first picture comes.
    add("DrawDibBegin", 8, [s](Cpu &c) {
        Header in;
        const auto found = s->drawn.find(c.arg(0));
        if (found == s->drawn.end() || !readHeader(c, c.arg(4), in))
            return 0u;
        return in.compression == 0 || in.compression == kBitFields || found->second.codec.prepare(in) ? 1u : 0u;
    });
    for (const char *name : {"DrawDibEnd", "DrawDibStop"})
        add(name, 1, [s](Cpu &c) { return s->drawn.contains(c.arg(0)) ? 1u : 0u; });
    add("DrawDibStart", 2, [s](Cpu &c) { return s->drawn.contains(c.arg(0)) ? 1u : 0u; });
    // DrawDibRealize(hdd, dc, behind): the entries mapped.
    add("DrawDibRealize", 3, [realize = process.standIn("GDI32.dll", "RealizePalette")](Cpu &c) {
        uint32_t result = 0;
        if (Error e = c.call(realize, {c.arg(1)}, result))
            c.abort(e.message);
        return result;
    });
}

VideoCodecs::~VideoCodecs() = default;

} // namespace reluva::x86
