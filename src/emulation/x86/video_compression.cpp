// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The structures and numbers are vfw.h's (Windows SDK); what each function
// and message does is from Microsoft's documentation.

#include "emulation/x86/video_compression.h"

#include "emulation/x86/dib.h"
#include "emulation/x86/win32.h"
#include "video/avi.h"
#include "video/frame_decoder.h"

#include <algorithm>
#include <array>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

using avi::fourcc;

constexpr const char *kDll = "MSVFW32.dll";

// ICERR_*
constexpr uint32_t kOk = 0;
constexpr uint32_t kUnsupported = uint32_t(-1);
constexpr uint32_t kBadFormat = uint32_t(-2);
constexpr uint32_t kBadParam = uint32_t(-6);
constexpr uint32_t kBadHandle = uint32_t(-8);
constexpr uint32_t kError = uint32_t(-100);

// ICM_*, from DRV_USER (0x4000) on.
constexpr uint32_t kGetState = 0x5000;
constexpr uint32_t kSetState = 0x5001;
constexpr uint32_t kGetInfo = 0x5002;
constexpr uint32_t kDecompressGetFormat = 0x400a;
constexpr uint32_t kDecompressQuery = 0x400b;
constexpr uint32_t kDecompressBegin = 0x400c;
constexpr uint32_t kDecompress = 0x400d;
constexpr uint32_t kDecompressEnd = 0x400e;
constexpr uint32_t kDecompressSetPalette = 0x401d;
constexpr uint32_t kDecompressGetPalette = 0x401e;
constexpr uint32_t kDecompressExBegin = 0x403c;
constexpr uint32_t kDecompressExQuery = 0x403d;
constexpr uint32_t kDecompressEx = 0x403e;
constexpr uint32_t kDecompressExEnd = 0x403f;

// What a driver is told of its own life (DRV_*).
constexpr uint32_t kDriverLoad = 1;
constexpr uint32_t kDriverEnable = 2;
constexpr uint32_t kDriverOpen = 3;
constexpr uint32_t kDriverClose = 4;
constexpr uint32_t kDriverDisable = 5;
constexpr uint32_t kDriverFree = 6;

constexpr uint32_t kModeDecompress = 2;
constexpr uint32_t kModeQuery = 4;
constexpr uint32_t kHurryUp = 0x80000000u;  // ICDECOMPRESS_HURRYUP
constexpr uint32_t kNullFrame = 0x10000000; // ICDECOMPRESS_NULLFRAME
constexpr uint32_t kInstallFunction = 1;    // ICINSTALL_FUNCTION
constexpr uint32_t kInfoSize = 568;         // ICINFO
constexpr uint32_t kVersion = 0x104;        // ICVERSION

// DDF_*
constexpr uint32_t kDrawUpdate = 0x2;
constexpr uint32_t kDrawSame = 0x8;
constexpr uint32_t kDrawNot = 0x10;
constexpr uint32_t kDrawBuffered = 0x40;
constexpr uint32_t kDrawHurryUp = 0x800;

struct Codec {
    uint32_t handler;
    uint32_t alias; // what else its films' headers call it
    const char *name;
    const char *description;
};
constexpr Codec kCodecs[] = {
    {fourcc("cvid"), fourcc("cvid"), "Cinepak", "Reluva Cinepak Codec"},
    {fourcc("msvc"), fourcc("cram"), "MS-CRAM", "Reluva Microsoft Video 1 Codec"},
    {fourcc("mrle"), video::kRle8, "MS-RLE", "Reluva Microsoft RLE Codec"},
    {fourcc("iv50"), fourcc("iv50"), "Indeo 5", "Reluva Indeo Video 5 Codec"},
};

uint32_t lower(uint32_t code) {
    for (int shift = 0; shift < 32; shift += 8)
        if (const uint32_t ch = code >> shift & 0xff; ch >= 'A' && ch <= 'Z')
            code += 0x20u << shift;
    return code;
}

const Codec *codecOf(uint32_t code) {
    if (code == video::kRle4)
        code = video::kRle8;
    for (const Codec &codec : kCodecs)
        if (lower(code) == codec.handler || lower(code) == codec.alias)
            return &codec;
    return nullptr;
}

bool isVideo(uint32_t type) {
    return lower(type) == fourcc("vidc");
}

// What a decoder draws in: the size alone the same.
bool fits(const Dib &from, const Dib &to) {
    return to.writable() && from.width == to.width && from.height == to.height;
}

} // namespace

struct VideoCompression::State {
    Win32Process &process;

    // A program's own codec (ICInstall, ICOpenFunction): its DriverProc.
    struct Installed {
        uint32_t handler = 0;
        uint32_t function = 0;
    };
    std::vector<Installed> installed;

    struct Instance {
        const Codec *codec = nullptr; // one of ours, or
        uint32_t function = 0;        // a program's own,
        uint32_t driver = 0;          // and what it calls this instance
        bool loaded = false;          // by this instance: to be freed with it
        video::FrameFormat format;
        std::unique_ptr<video::FrameDecoder> decoder;
        std::optional<Dib> palette; // ICM_DECOMPRESS_SET_PALETTE's
    };
    std::map<uint32_t, Instance> instances;
    uint32_t nextInstance = 0x1c0001;

    struct Drawing {
        uint32_t palette = 0;
        uint32_t format = 0; // DrawDibBegin's, in the program's memory: still there with DDF_SAME_DRAW
        std::array<int, 4> to{};
        std::array<int, 4> from{};
        video::FrameFormat decoded;
        std::unique_ptr<video::FrameDecoder> decoder;
        uint32_t buffer = 0; // the last frame decoded, as a packed DIB of 32 bits
        uint32_t bufferSize = 0;
    };
    std::map<uint32_t, Drawing> drawings;
    uint32_t nextDrawing = 0x1d0001;

    explicit State(Win32Process &p) : process(p) {}

    uint32_t call(Cpu &c, uint32_t function, const std::vector<uint32_t> &arguments) const {
        uint32_t result = 0;
        if (Error error = c.call(function, arguments, result))
            c.abort(error.message);
        return result;
    }
    uint32_t gdi(Cpu &c, const char *name, const std::vector<uint32_t> &arguments) const {
        return call(c, process.standIn("GDI32.dll", name), arguments);
    }
    // A structure passed by its address for the length of a call.
    uint32_t withStructure(const std::vector<uint32_t> &words, const std::function<uint32_t(uint32_t)> &use) const {
        const uint32_t at = process.memory().alloc(4 * uint32_t(words.size()));
        if (!at)
            return uint32_t(-3); // ICERR_MEMORY
        for (uint32_t i = 0; i < words.size(); ++i)
            process.cpu().write32(at + 4 * i, words[i]);
        const uint32_t result = use(at);
        process.memory().free(at);
        return result;
    }

    // Codecs.

    uint32_t openOwn(Cpu &c, uint32_t handler, uint32_t function, uint32_t mode, bool load) {
        if (load && !call(c, function, {0, 0, kDriverLoad, 0, 0}))
            return 0;
        if (load)
            call(c, function, {0, 0, kDriverEnable, 0, 0});
        Instance made;
        made.function = function;
        made.loaded = load;
        const uint32_t handle = nextInstance++;
        // ICOPEN
        made.driver = withStructure({36, fourcc("vidc"), handler, kVersion, mode, 0, 0, 0, 0},
                                    [&](uint32_t at) { return call(c, function, {0, handle, kDriverOpen, 0, at}); });
        if (!made.driver) {
            if (load)
                unload(c, made);
            return 0;
        }
        instances[handle] = std::move(made);
        return handle;
    }
    void unload(Cpu &c, const Instance &own) const {
        call(c, own.function, {0, 0, kDriverDisable, 0, 0});
        call(c, own.function, {0, 0, kDriverFree, 0, 0});
    }
    uint32_t open(Cpu &c, uint32_t type, uint32_t handler, uint32_t mode) {
        if (!isVideo(type))
            return 0;
        for (const Installed &own : std::vector<Installed>(installed))
            if (lower(own.handler) == lower(handler))
                return openOwn(c, handler, own.function, mode, false);
        const Codec *codec = codecOf(handler);
        if (!codec || mode < kModeDecompress || mode > kModeQuery)
            return 0;
        const uint32_t handle = nextInstance++;
        instances[handle].codec = codec;
        return handle;
    }
    bool close(Cpu &c, uint32_t handle) {
        const auto it = instances.find(handle);
        if (it == instances.end())
            return false;
        const Instance gone = std::move(it->second);
        instances.erase(it);
        if (gone.function) {
            call(c, gone.function, {gone.driver, handle, kDriverClose, 0, 0});
            if (gone.loaded)
                unload(c, gone);
        }
        return true;
    }
    // The codec for a format, by the handler wanted if it can be.
    uint32_t locate(Cpu &c, uint32_t type, uint32_t handler, uint32_t in, uint32_t out, uint32_t mode) {
        const std::optional<Dib> format = Dib::read(c, in);
        if (!format || !isVideo(type))
            return 0;
        std::vector<uint32_t> tried{handler, format->compression};
        for (const Installed &own : installed)
            tried.push_back(own.handler);
        for (const uint32_t each : tried) {
            const uint32_t handle = each ? open(c, type, each, mode) : 0;
            if (handle && send(c, handle, kDecompressQuery, in, out) == kOk)
                return handle;
            close(c, handle);
        }
        return 0;
    }

    uint32_t send(Cpu &c, uint32_t handle, uint32_t message, uint32_t p1, uint32_t p2) {
        const auto it = instances.find(handle);
        if (it == instances.end())
            return kBadHandle;
        if (it->second.function)
            return call(c, it->second.function, {it->second.driver, handle, message, p1, p2});
        return answer(c, it->second, message, p1, p2);
    }

    static uint32_t putInfo(Cpu &c, const Codec &codec, uint32_t at, uint32_t size) {
        std::vector<uint8_t> info;
        const auto put32 = [&](uint32_t v) {
            for (int i = 0; i < 4; ++i)
                info.push_back(uint8_t(v >> (8 * i)));
        };
        const auto putText = [&](const std::string &text, size_t room) {
            for (size_t i = 0; i < room; ++i) {
                info.push_back(uint8_t(i < text.size() ? text[i] : 0));
                info.push_back(0);
            }
        };
        put32(kInfoSize);
        put32(fourcc("vidc"));
        put32(codec.handler);
        put32(0x4); // VIDCF_TEMPORAL
        put32(1);
        put32(kVersion);
        putText(codec.name, 16);
        putText(codec.description, 128);
        putText("", 128);
        const uint32_t n = std::min(size, kInfoSize);
        if (!c.valid(at, n))
            return 0;
        std::copy_n(info.begin(), n, c.memory().data() + at);
        return n;
    }

    // As a Dib is decoded, in the palette the program has set.
    static Dib outputOf(const Instance &from, const Dib &in, int bits = 0) {
        Dib out = in.decoded(bits);
        if (out.bits == 8 && from.palette)
            out.palette = from.palette->palette;
        return out;
    }
    static bool takes(const Instance &instance, const Dib &in) {
        return codecOf(in.compression) == instance.codec &&
               video::makeWindowsDecoder(in.frameFormat(instance.codec->handler));
    }
    // Ready for frames of `in`; one that is already goes on, so that a
    // program may begin again in the middle of a film.
    static bool begin(Instance &instance, const Dib &in) {
        const video::FrameFormat format = in.frameFormat(instance.codec->handler);
        if (instance.decoder && instance.format == format)
            return true;
        instance.decoder = codecOf(in.compression) == instance.codec ? video::makeWindowsDecoder(format) : nullptr;
        instance.format = format;
        return instance.decoder != nullptr;
    }

    // Our codecs' answers.
    uint32_t answer(Cpu &c, Instance &instance, uint32_t message, uint32_t p1, uint32_t p2) const {
        switch (message) {
        case kGetState:
        case kSetState:
            return 0; // they have none
        case kGetInfo:
            return putInfo(c, *instance.codec, p1, p2);
        case kDecompressGetFormat:
        case kDecompressGetPalette: {
            const std::optional<Dib> in = Dib::read(c, p1);
            if (!in || !takes(instance, *in))
                return kBadFormat;
            const Dib out = outputOf(instance, *in, message == kDecompressGetPalette ? 8 : 0);
            if (!p2)
                return message == kDecompressGetPalette ? 4 * out.colors : out.headerSize();
            if (!c.valid(p2, out.headerSize()))
                return kBadParam;
            out.write(c, p2);
            return kOk;
        }
        case kDecompressSetPalette:
            instance.palette = Dib::read(c, p1);
            if (instance.palette && instance.palette->bits != 8)
                instance.palette.reset();
            return !p1 || instance.palette ? kOk : kUnsupported;
        case kDecompressQuery:
        case kDecompressBegin: {
            const std::optional<Dib> in = Dib::read(c, p1);
            const std::optional<Dib> out = Dib::read(c, p2);
            if (!in || !takes(instance, *in) || (p2 && (!out || !fits(*in, *out))))
                return kBadFormat;
            return message == kDecompressQuery || begin(instance, *in) ? kOk : kBadFormat;
        }
        case kDecompress: { // ICDECOMPRESS: flags, format, data, format, pixels, chunk id
            if (!c.valid(p1, 24))
                return kBadParam;
            const std::optional<Dib> out = Dib::read(c, c.read32(p1 + 12));
            const std::optional<Dib> in = Dib::read(c, c.read32(p1 + 4));
            if (!in || (out && !fits(*in, *out)))
                return kBadFormat;
            const Dib::Rect whole{0, 0, in->width, in->height};
            return decompress(c, instance, *in, {c.read32(p1), c.read32(p1 + 8), c.read32(p1 + 16)}, out, whole, whole);
        }
        case kDecompressExQuery:
        case kDecompressExBegin:
        case kDecompressEx: { // ICDECOMPRESSEX: the same, then where to and where from
            if (!c.valid(p1, 52))
                return kBadParam;
            const std::optional<Dib> in = Dib::read(c, c.read32(p1 + 4));
            const std::optional<Dib> out = Dib::read(c, c.read32(p1 + 12));
            if (!in || !takes(instance, *in) || (c.read32(p1 + 12) && (!out || !out->writable())))
                return kBadFormat;
            if (message == kDecompressExQuery)
                return kOk;
            if (message == kDecompressExBegin)
                return begin(instance, *in) ? kOk : kBadFormat;
            Dib::Rect to{};
            Dib::Rect from{};
            for (uint32_t i = 0; i < 4; ++i) {
                to[i] = int32_t(c.read32(p1 + 20 + 4 * i));
                from[i] = int32_t(c.read32(p1 + 36 + 4 * i));
            }
            return decompress(c, instance, *in, {c.read32(p1), c.read32(p1 + 8), c.read32(p1 + 16)}, out, from, to);
        }
        case kDecompressEnd:
        case kDecompressExEnd:
            return kOk;
        default:
            return kUnsupported;
        }
    }
    struct Frame {
        uint32_t flags;
        uint32_t data;
        uint32_t pixels; // where to
    };
    static uint32_t decompress(Cpu &c, Instance &instance, const Dib &in, const Frame &frame,
                               const std::optional<Dib> &out, const Dib::Rect &from, const Dib::Rect &to) {
        if (!begin(instance, in))
            return kBadFormat;
        const uint32_t size = frame.flags & kNullFrame ? 0 : in.sizeImage;
        if (size && !c.valid(frame.data, size))
            return kBadParam;
        const bool whole = instance.decoder->decode(size ? c.bytes() + frame.data : nullptr, uint32_t(size));
        // One that's only needed for those after it isn't shown.
        if (!(frame.flags & kHurryUp) && (!out || !show(c, instance, in, *out, frame.pixels, from, to)))
            return kBadParam;
        return whole ? kOk : kError;
    }
    static bool show(Cpu &c, Instance &instance, const Dib &in, const Dib &out, uint32_t pixels, const Dib::Rect &from,
                     const Dib::Rect &to) {
        video::FrameDecoder &decoder = *instance.decoder;
        // A film's own colour numbers stay, when they are the picture's or
        // its table was left empty. Cinepak's frames have none.
        const bool numbers = in.bits <= 8 && out.bits == 8 && instance.codec->handler != fourcc("cvid") &&
                             (out.palette == in.palette || out.palette == video::MoviePalette{});
        if (!numbers)
            return out.writePixels(c, pixels, decoder.surface(), from, to);
        video::MoviePalette counted{};
        for (uint32_t i = 0; i < counted.size(); ++i)
            counted[i] = i;
        decoder.setPalette(counted);
        const bool written = out.writePixels(c, pixels, decoder.surface(), from, to, true);
        decoder.setPalette(in.palette);
        return written;
    }

    uint32_t imageDecompress(Cpu &c, uint32_t handle, uint32_t in, uint32_t bits, uint32_t out) {
        const uint32_t own = handle ? 0 : locate(c, fourcc("vidc"), 0, in, out, kModeDecompress);
        const uint32_t used = handle ? handle : own;
        const uint32_t size = out ? 0 : send(c, used, kDecompressGetFormat, in, 0);
        const std::optional<Dib> given = Dib::read(c, out);
        uint32_t made = 0;
        if (used && (given || int32_t(size) > 0)) {
            // The format first, to know the picture's size by.
            const uint32_t header = process.memory().alloc(given ? given->headerSize() : size);
            if (header && given)
                given->write(c, header);
            if (header && (given || send(c, used, kDecompressGetFormat, in, header) == kOk))
                if (const std::optional<Dib> format = Dib::read(c, header); format && format->writable())
                    made = decompressed(c, used, in, bits, *format);
            process.memory().free(header);
        }
        close(c, own);
        return made;
    }
    // A packed DIB of `format` with the frame in it, or 0.
    uint32_t decompressed(Cpu &c, uint32_t handle, uint32_t in, uint32_t bits, const Dib &format) {
        const uint32_t dib = call(c, process.standIn("KERNEL32.dll", "GlobalAlloc"),
                                  {0x2 /* GMEM_MOVEABLE */, format.headerSize() + format.imageSize()});
        if (!dib)
            return 0;
        format.write(c, dib);
        uint32_t result = send(c, handle, kDecompressBegin, in, dib);
        if (result == kOk)
            result = withStructure({0, in, bits, dib, dib + format.headerSize(), 0},
                                   [&](uint32_t at) { return send(c, handle, kDecompress, at, 24); });
        send(c, handle, kDecompressEnd, 0, 0);
        if (result == kOk)
            return dib;
        call(c, process.standIn("KERNEL32.dll", "GlobalFree"), {dib});
        return 0;
    }
    // (instance, in, out, bits, dx, dy)
    uint32_t displayFormat(Cpu &c) {
        uint32_t handle = c.arg(0);
        const std::optional<Dib> in = Dib::read(c, c.arg(1));
        if (!in)
            return 0;
        if (!handle)
            handle = locate(c, fourcc("vidc"), 0, c.arg(1), 0, kModeDecompress);
        const auto it = instances.find(handle);
        if (it == instances.end())
            return 0;
        const Dib out = outputOf(it->second, *in, c.arg(3) ? int(c.arg(3)) : process.screenBits);
        if (c.valid(c.arg(2), out.headerSize())) {
            out.write(c, c.arg(2));
            if (send(c, handle, kDecompressQuery, c.arg(1), c.arg(2)) == kOk ||
                send(c, handle, kDecompressGetFormat, c.arg(1), c.arg(2)) == kOk)
                return handle;
        }
        if (!c.arg(0))
            close(c, handle);
        return 0;
    }
    // (type, a codec's code or its number, ICINFO*)
    uint32_t info(Cpu &c, uint32_t type, uint32_t which, uint32_t out) {
        if (type && !isVideo(type))
            return 0;
        if (which < std::size(kCodecs))
            return putInfo(c, kCodecs[which], out, kInfoSize) ? 1 : 0;
        const uint32_t own = which - uint32_t(std::size(kCodecs));
        const uint32_t handle =
            open(c, fourcc("vidc"), own < installed.size() ? installed[own].handler : which, kModeQuery);
        const uint32_t size = handle ? send(c, handle, kGetInfo, out, kInfoSize) : 0;
        close(c, handle);
        return size ? 1 : 0;
    }

    void provideCodecs() {
        const auto provide = [this](const char *name, int args, std::function<uint32_t(Cpu &)> fn) {
            process.provideStdcall(kDll, name, args, std::move(fn));
        };
        const auto withoutCompressing = [&provide](const char *name, int args) {
            provide(name, args, [](Cpu &) { return 0u; });
        };
        provide("VideoForWindowsVersion", 0, [](Cpu &) { return 0x04000000u; });
        provide("ICOpen", 3, [this](Cpu &c) { return open(c, c.arg(0), c.arg(1), c.arg(2)); });
        provide("ICOpenFunction", 4, [this](Cpu &c) {
            return isVideo(c.arg(0)) && c.arg(3) ? openOwn(c, c.arg(1), c.arg(3), c.arg(2), true) : 0u;
        });
        provide("ICLocate", 5,
                [this](Cpu &c) { return locate(c, c.arg(0), c.arg(1), c.arg(2), c.arg(3), c.arg(4) & 0xffff); });
        provide("ICClose", 1, [this](Cpu &c) { return close(c, c.arg(0)) ? kOk : kBadHandle; });
        provide("ICSendMessage", 4, [this](Cpu &c) { return send(c, c.arg(0), c.arg(1), c.arg(2), c.arg(3)); });
        provide("ICGetInfo", 3, [this](Cpu &c) {
            return instances.count(c.arg(0)) ? send(c, c.arg(0), kGetInfo, c.arg(1), c.arg(2)) : 0u;
        });
        provide("ICInfo", 3, [this](Cpu &c) { return info(c, c.arg(0), c.arg(1), c.arg(2)); });
        // (type, handler, a DriverProc, its description, flags): not the
        // other ways, a driver's file or handle.
        provide("ICInstall", 5, [this](Cpu &c) {
            const uint32_t function = c.arg(2);
            if (!isVideo(c.arg(0)) || (c.arg(4) & 0x7fff) != kInstallFunction || !function)
                return 0u;
            if (!call(c, function, {0, 0, kDriverLoad, 0, 0}))
                return 0u;
            call(c, function, {0, 0, kDriverEnable, 0, 0});
            installed.push_back({c.arg(1), function});
            return 1u;
        });
        provide("ICRemove", 3, [this](Cpu &c) {
            const auto it = std::find_if(installed.begin(), installed.end(),
                                         [&](const Installed &each) { return lower(each.handler) == lower(c.arg(1)); });
            if (it == installed.end())
                return 0u;
            Instance gone;
            gone.function = it->function;
            installed.erase(it);
            unload(c, gone);
            return 1u;
        });
        // cdecl, unlike the rest: (instance, flags, format, data, format, pixels)
        process.provideCdecl(kDll, "ICDecompress", [this](Cpu &c) {
            const uint32_t handle = c.arg(0);
            return withStructure({c.arg(1), c.arg(2), c.arg(3), c.arg(4), c.arg(5), 0},
                                 [&](uint32_t at) { return send(c, handle, kDecompress, at, 24); });
        });
        for (const char *name : {"ICCompress", "ICDrawBegin", "ICDraw"})
            process.provideCdecl(kDll, name, [](Cpu &) { return uint32_t(kUnsupported); });
        provide("ICGetDisplayFormat", 6, [this](Cpu &c) { return displayFormat(c); });
        provide("ICImageDecompress", 5,
                [this](Cpu &c) { return imageDecompress(c, c.arg(0), c.arg(2), c.arg(3), c.arg(4)); });
        withoutCompressing("ICImageCompress", 7);
        withoutCompressing("ICCompressorChoose", 6);
        withoutCompressing("ICSeqCompressFrameStart", 2);
        withoutCompressing("ICSeqCompressFrame", 5);
        withoutCompressing("ICSeqCompressFrameEnd", 1);
        withoutCompressing("ICCompressorFree", 1);
    }

    // DrawDib.

    Drawing *drawing(uint32_t handle) {
        const auto it = drawings.find(handle);
        return it == drawings.end() ? nullptr : &it->second;
    }
    void end(Drawing &d) const {
        if (d.buffer)
            process.memory().free(d.buffer);
        d.buffer = d.bufferSize = 0;
        d.decoder.reset();
        d.format = 0;
    }
    // A frame decoded into the buffer; false if it can't be.
    bool decode(Cpu &c, Drawing &d, const Dib &in, uint32_t data) const {
        const video::FrameFormat format = in.frameFormat(0);
        if (!d.decoder || !(d.decoded == format)) {
            d.decoder = video::makeWindowsDecoder(format);
            d.decoded = format;
        }
        const uint32_t size = in.compression == 0 || in.compression == 3 ? in.imageSize() : in.sizeImage;
        if (!d.decoder || (size && !c.valid(data, size)))
            return false;
        d.decoder->decode(size ? c.bytes() + data : nullptr,
                          uint32_t(size)); // a damaged one shows as far as it goes
        const Dib out = Dib::uncompressed(in.width, in.height, 32);
        const uint32_t needed = out.headerSize() + out.imageSize();
        if (d.bufferSize != needed) {
            if (d.buffer)
                process.memory().free(d.buffer);
            d.buffer = process.memory().alloc(needed);
            d.bufferSize = d.buffer ? needed : 0;
        }
        if (!d.buffer)
            return false;
        out.write(c, d.buffer);
        const Dib::Rect whole{0, 0, in.width, in.height};
        return out.writePixels(c, d.buffer + out.headerSize(), d.decoder->surface(), whole, whole);
    }
    // Shows a part, measured from the top left, of an uncompressed picture.
    bool show(Cpu &c, uint32_t dc, const Drawing &d, uint32_t info, const Dib &format, uint32_t pixels) const {
        const int y = format.topDown ? d.from[1] : format.height - d.from[1] - d.from[3];
        return gdi(c, "StretchDIBits",
                   {dc, uint32_t(d.to[0]), uint32_t(d.to[1]), uint32_t(d.to[2]), uint32_t(d.to[3]), uint32_t(d.from[0]),
                    uint32_t(y), uint32_t(d.from[2]), uint32_t(d.from[3]), pixels, info, 0 /* DIB_RGB_COLORS */,
                    0xcc0020 /* SRCCOPY */}) != 0;
    }
    bool showBuffer(Cpu &c, uint32_t dc, const Drawing &d) const {
        const std::optional<Dib> format = Dib::read(c, d.buffer);
        return format && show(c, dc, d, d.buffer, *format, d.buffer + format->headerSize());
    }
    // (drawing, dc, x, y, width, height, format, bits, source x, y, width,
    // height, flags); a width or height of -1 is the bitmap's.
    bool draw(Cpu &c) {
        Drawing *d = drawing(c.arg(0));
        if (!d)
            return false;
        const uint32_t dc = c.arg(1);
        const uint32_t flags = c.arg(12);
        d->to[0] = int32_t(c.arg(2));
        d->to[1] = int32_t(c.arg(3));
        if (flags & kDrawUpdate)
            return showBuffer(c, dc, *d);
        const bool same = (flags & kDrawSame) && d->format;
        const uint32_t info = same && !c.arg(6) ? d->format : c.arg(6);
        const std::optional<Dib> in = Dib::read(c, info);
        if (!in)
            return false;
        // With no bits given, they follow the header and its colours, as in what AVIStreamGetFrame returns.
        const uint32_t bits = c.arg(7) ? c.arg(7) : info + in->headerSize();
        d->from[0] = int32_t(c.arg(8));
        d->from[1] = int32_t(c.arg(9));
        if (!same)
            measure(*d, info, *in, {int32_t(c.arg(4)), int32_t(c.arg(5)), int32_t(c.arg(10)), int32_t(c.arg(11))});
        if (in->writable() && !(flags & (kDrawNot | kDrawBuffered)))
            return (flags & kDrawHurryUp) || show(c, dc, *d, info, *in, bits);
        if (!decode(c, *d, *in, bits))
            return false;
        return (flags & (kDrawNot | kDrawHurryUp)) || showBuffer(c, dc, *d);
    }
    // The sizes: to, then from.
    static void measure(Drawing &d, uint32_t info, const Dib &in, const std::array<int, 4> &sizes) {
        d.format = info;
        d.from[2] = sizes[2] == -1 ? in.width : sizes[2];
        d.from[3] = sizes[3] == -1 ? in.height : sizes[3];
        d.to[2] = sizes[0] == -1 ? d.from[2] : sizes[0];
        d.to[3] = sizes[1] == -1 ? d.from[3] : sizes[1];
    }

    void provideDrawing() {
        const auto provide = [this](const char *name, int args, std::function<uint32_t(Cpu &)> fn) {
            process.provideStdcall(kDll, name, args, std::move(fn));
        };
        provide("DrawDibOpen", 0, [this](Cpu &) {
            const uint32_t handle = nextDrawing++;
            drawings[handle] = {};
            return handle;
        });
        provide("DrawDibClose", 1, [this](Cpu &c) {
            Drawing *d = drawing(c.arg(0));
            if (!d)
                return 0u;
            end(*d);
            drawings.erase(c.arg(0));
            return 1u;
        });
        // (drawing, dc, width, height, format, source width, height, flags)
        provide("DrawDibBegin", 8, [this](Cpu &c) {
            Drawing *d = drawing(c.arg(0));
            const std::optional<Dib> in = Dib::read(c, c.arg(4));
            if (!d || !in || !(in->writable() || video::makeWindowsDecoder(in->frameFormat(0))))
                return 0u;
            measure(*d, c.arg(4), *in, {int32_t(c.arg(2)), int32_t(c.arg(3)), int32_t(c.arg(5)), int32_t(c.arg(6))});
            return 1u;
        });
        provide("DrawDibDraw", 13, [this](Cpu &c) { return draw(c) ? 1u : 0u; });
        provide("DrawDibEnd", 1, [this](Cpu &c) {
            Drawing *d = drawing(c.arg(0));
            if (d)
                end(*d);
            return d ? 1u : 0u;
        });
        provide("DrawDibGetBuffer", 4, [this](Cpu &c) { // (drawing, BITMAPINFO*, its size, 0)
            const Drawing *d = drawing(c.arg(0));
            const std::optional<Dib> format = d ? Dib::read(c, d->buffer) : std::nullopt;
            if (!format)
                return 0u;
            if (c.arg(2) >= format->headerSize() && c.valid(c.arg(1), format->headerSize()))
                format->write(c, c.arg(1));
            return d->buffer + format->headerSize();
        });
        provide("DrawDibSetPalette", 2, [this](Cpu &c) {
            Drawing *d = drawing(c.arg(0));
            if (d)
                d->palette = c.arg(1);
            return d ? 1u : 0u;
        });
        provide("DrawDibGetPalette", 1, [this](Cpu &c) {
            const Drawing *d = drawing(c.arg(0));
            if (!d)
                return 0u;
            return d->palette ? d->palette : gdi(c, "GetStockObject", {15 /* DEFAULT_PALETTE */});
        });
        provide("DrawDibChangePalette", 4, [this](Cpu &c) { // (drawing, first, count, PALETTEENTRYs)
            const Drawing *d = drawing(c.arg(0));
            return d && d->palette ? gdi(c, "AnimatePalette", {d->palette, c.arg(1), c.arg(2), c.arg(3)}) : 0u;
        });
        provide("DrawDibRealize", 3, [this](Cpu &c) { // (drawing, dc, whether in the background)
            const Drawing *d = drawing(c.arg(0));
            if (!d || !d->palette)
                return 0u;
            gdi(c, "SelectPalette", {c.arg(1), d->palette, c.arg(2)});
            return gdi(c, "RealizePalette", {c.arg(1)});
        });
        provide("DrawDibStart", 2, [this](Cpu &c) { return drawing(c.arg(0)) ? 1u : 0u; });
        provide("DrawDibStop", 1, [this](Cpu &c) { return drawing(c.arg(0)) ? 1u : 0u; });
        provide("DrawDibTime", 2, [this](Cpu &c) { // (drawing, DRAWDIBTIME*): too quick to count
            if (!drawing(c.arg(0)) || !c.valid(c.arg(1), 28))
                return 0u;
            for (uint32_t i = 0; i < 28; i += 4)
                c.write32(c.arg(1) + i, 0);
            return 1u;
        });
        provide("DrawDibProfileDisplay", 1, [](Cpu &c) {
            const std::optional<Dib> in = Dib::read(c, c.arg(0));
            return in && in->writable() ? 0x1fu : 0u; // it draws, stretches, and as fast as anything (PD_*)
        });
    }
};

VideoCompression::~VideoCompression() = default;

VideoCompression::VideoCompression(Win32Process &process) : _s(std::make_unique<State>(process)) {
    _s->provideCodecs();
    _s->provideDrawing();
}

} // namespace reluva::x86
