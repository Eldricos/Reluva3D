// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Pictures among the XP-era calls (Win32Process::provideXpCalls):
// OLEAUT32's OleLoadPicture and its IPicture, and the ole32 stream over a
// block of global memory programs give it, as Microsoft documents them
// (each function's and interface's page; the interfaces' methods in the
// SDK's ocidl.h and objidl.h order). Pictures are decoded by
// image::decode: BMP, JPEG and GIF (its first frame), as OleLoadPicture
// takes, and PNG besides.

#include "emulation/x86/com.h"
#include "emulation/x86/com_values.h"
#include "emulation/x86/wide_text.h"
#include "emulation/x86/win32.h"
#include "image/image.h"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

const char *const kIUnknown = "{00000000-0000-0000-c000-000000000046}";
const char *const kIDispatch = "{00020400-0000-0000-c000-000000000046}";
const char *const kISequentialStream = "{0c733a30-2a1c-11ce-ade5-00aa0044773d}";
constexpr uint32_t kInvalidPicture = 0x800a01e1u;  // CTL_E_INVALIDPICTURE
constexpr uint32_t kInvalidFunction = 0x80030001u; // STG_E_INVALIDFUNCTION
constexpr uint32_t kSeekError = 0x80030019u;       // STG_E_SEEKERROR
constexpr uint32_t kHimetricPerInch = 2540;
constexpr uint32_t kScreenDpi = 96; // what GetDeviceCaps(LOGPIXELSX) gives here

// What a stream holds: shared by its clones, each with its own place.
struct StreamData {
    std::vector<uint8_t> bytes;
    uint32_t global = 0;          // the block it was made on, or made for it
    bool deleteOnRelease = false; // fDeleteOnRelease
};

uint32_t toHimetric(uint32_t pixels) {
    return uint32_t((uint64_t(pixels) * kHimetricPerInch + kScreenDpi / 2) / kScreenDpi);
}

} // namespace

void Win32Process::addXpPictureCalls() {
    struct Pictures {
        ComHost host;
        ComInterface stream{"IStream",
                            "{0000000c-0000-0000-c000-000000000046}",
                            {{"QueryInterface", 2},
                             {"AddRef", 0},
                             {"Release", 0},
                             {"Read", 3},
                             {"Write", 3},
                             {"Seek", 4},
                             {"SetSize", 2},
                             {"CopyTo", 5},
                             {"Commit", 1},
                             {"Revert", 0},
                             {"LockRegion", 5},
                             {"UnlockRegion", 5},
                             {"Stat", 2},
                             {"Clone", 1}}};
        ComInterface picture{"IPicture",
                             "{7bf80980-bf32-101a-8bbb-00aa00300cab}",
                             {{"QueryInterface", 2},
                              {"AddRef", 0},
                              {"Release", 0},
                              {"get_Handle", 1},
                              {"get_hPal", 1},
                              {"get_Type", 1},
                              {"get_Width", 1},
                              {"get_Height", 1},
                              {"Render", 10},
                              {"set_hPal", 1},
                              {"get_CurDC", 1},
                              {"SelectPicture", 3},
                              {"get_KeepOriginalFormat", 1},
                              {"put_KeepOriginalFormat", 1},
                              {"PictureChanged", 0},
                              {"SaveAsFile", 3},
                              {"get_Attributes", 1}}};
        ComInterface pictureDisp{"IPictureDisp",
                                 "{7bf80981-bf32-101a-8bbb-00aa00300cab}",
                                 {{"QueryInterface", 2},
                                  {"AddRef", 0},
                                  {"Release", 0},
                                  {"GetTypeInfoCount", 1},
                                  {"GetTypeInfo", 3},
                                  {"GetIDsOfNames", 5},
                                  {"Invoke", 8}}};
        // What goes once an object has: a picture's bitmap, a stream's block.
        std::vector<std::pair<std::weak_ptr<ComObject>, std::function<void()>>> owned;
        explicit Pictures(Win32Process &p) : host(p) {
            for (ComInterface *each : {&stream, &picture, &pictureDisp})
                host.define(*each);
        }
    };
    // Made the first time one is asked for: the interfaces' vtables take
    // memory and natives of the process's.
    auto made = std::make_shared<std::shared_ptr<Pictures>>();
    const auto pictures = [this, made]() -> Pictures & {
        if (*made)
            return **made;
        *made = std::make_shared<Pictures>(*this);
        Pictures &s = **made;
        s.host.released = [&s] {
            auto &owned = s.owned;
            for (auto it = owned.begin(); it != owned.end();) {
                if (it->first.expired()) {
                    const std::function<void()> letGo = std::move(it->second);
                    it = owned.erase(it);
                    letGo();
                } else {
                    ++it;
                }
            }
        };
        return s;
    };

    struct Stream : ComObject {
        Pictures &s;
        Win32Process &p;
        std::shared_ptr<StreamData> data;
        uint64_t place = 0;
        Stream(Pictures &pictures, Win32Process &process, std::shared_ptr<StreamData> d)
            : s(pictures), p(process), data(std::move(d)) {}
        const ComInterface *query(const std::string &iid) override {
            return iid == s.stream.iid || iid == kIUnknown || iid == kISequentialStream ? &s.stream : nullptr;
        }
        std::optional<uint32_t> invoke(const ComInterface &, int index, Cpu &c) override {
            std::vector<uint8_t> &bytes = data->bytes;
            switch (index) {
            case 3: { // Read(buffer, count, read *)
                const uint64_t n = place < bytes.size() ? std::min<uint64_t>(c.arg(2), bytes.size() - place) : 0;
                if (n && !c.valid(c.arg(1), uint32_t(n)))
                    return kEPointer;
                for (uint64_t i = 0; i < n; ++i)
                    c.write8(c.arg(1) + uint32_t(i), bytes[size_t(place + i)]);
                place += n;
                if (c.arg(3))
                    put32(c, c.arg(3), uint32_t(n));
                return n < c.arg(2) ? kSFalse : kSOk;
            }
            case 4: { // Write(buffer, count, written *)
                if (c.arg(2) && !c.valid(c.arg(1), c.arg(2)))
                    return kEPointer;
                if (place + c.arg(2) > bytes.size())
                    bytes.resize(size_t(place + c.arg(2)));
                for (uint32_t i = 0; i < c.arg(2); ++i)
                    bytes[size_t(place + i)] = c.read8(c.arg(1) + i);
                place += c.arg(2);
                if (c.arg(3))
                    put32(c, c.arg(3), c.arg(2));
                return kSOk;
            }
            case 5: { // Seek(move, its high half, origin, new place *)
                const int64_t move = int64_t(uint64_t(c.arg(2)) << 32 | c.arg(1));
                const int64_t from = c.arg(3) == 0 ? 0 : c.arg(3) == 1 ? int64_t(place) : int64_t(bytes.size());
                if (c.arg(3) > 2)
                    return kInvalidFunction;
                if (from + move < 0)
                    return kSeekError;
                place = uint64_t(from + move);
                if (c.arg(4))
                    put64(c, c.arg(4), int64_t(place));
                return kSOk;
            }
            case 6: // SetSize(size, its high half)
                if (c.arg(2) || c.arg(1) > 0x10000000u)
                    return kEOutOfMemory;
                bytes.resize(c.arg(1));
                return kSOk;
            case 7: { // CopyTo(stream, count, its high half, read *, written *)
                const uint64_t asked = uint64_t(c.arg(3)) << 32 | c.arg(2);
                const uint64_t n = place < bytes.size() ? std::min<uint64_t>(asked, bytes.size() - place) : 0;
                Scratch scratch(p);
                const uint32_t buffer = scratch.block(std::max<uint32_t>(uint32_t(n), 1));
                const uint32_t done = scratch.block(4);
                if (!buffer || !c.valid(c.arg(1), 4))
                    return kEPointer;
                for (uint64_t i = 0; i < n; ++i)
                    c.write8(buffer + uint32_t(i), bytes[size_t(place + i)]);
                place += n;
                const uint32_t vtable = c.read32(c.arg(1));
                const uint32_t r = p.callGuest(c.read32(vtable + 4 * 4), {c.arg(1), buffer, uint32_t(n), done});
                if (c.arg(4))
                    put64(c, c.arg(4), int64_t(n));
                if (c.arg(5))
                    put64(c, c.arg(5), c.read32(done));
                return r;
            }
            case 8: // Commit: it's all in memory
            case 9: // Revert
                return kSOk;
            case 10: // LockRegion, UnlockRegion: a memory stream has none
            case 11:
                return kInvalidFunction;
            case 12: { // Stat(STATSTG *, flags)
                const uint32_t out = c.arg(1);
                if (!c.valid(out, 72))
                    return kEPointer;
                for (uint32_t i = 0; i < 72; i += 4)
                    c.write32(out + i, 0);
                c.write32(out + 4, 2); // STGTY_STREAM
                put64(c, out + 8, int64_t(bytes.size()));
                c.write32(out + 40, 2); // STGM_READWRITE
                return kSOk;
            }
            case 13: { // Clone(stream *): the same bytes, a place of its own
                auto clone = std::make_shared<Stream>(s, p, data);
                clone->place = place;
                put32(c, c.arg(1), s.host.hand(clone, s.stream));
                return kSOk;
            }
            default:
                return std::nullopt;
            }
        }
    };

    struct Picture : ComObject {
        Pictures &s;
        Win32Process &p;
        uint32_t bitmap = 0;
        uint32_t width = 0; // in pixels
        uint32_t height = 0;
        uint32_t selectedInto = 0;
        uint32_t keepFormat = 0;
        Picture(Pictures &pictures, Win32Process &process) : s(pictures), p(process) {}
        const ComInterface *query(const std::string &iid) override {
            if (iid == s.picture.iid || iid == kIUnknown)
                return &s.picture;
            return iid == s.pictureDisp.iid || iid == kIDispatch ? &s.pictureDisp : nullptr;
        }
        std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override {
            if (&iface == &s.pictureDisp) // its properties by name: no type information
                return kENotImpl;
            const char *g = "GDI32.dll";
            switch (index) {
            case 3: // get_Handle
                put32(c, c.arg(1), bitmap);
                return kSOk;
            case 4: // get_hPal: none, the picture being of 32 bits
                put32(c, c.arg(1), 0);
                return kSOk;
            case 5: // get_Type: PICTYPE_BITMAP
                if (c.valid(c.arg(1), 2))
                    c.write16(c.arg(1), 1);
                return kSOk;
            case 6:
                put32(c, c.arg(1), toHimetric(width));
                return kSOk;
            case 7:
                put32(c, c.arg(1), toHimetric(height));
                return kSOk;
            case 8: { // Render(dc, x, y, cx, cy, xSrc, ySrc, cxSrc, cySrc, bounds)
                // The source is in HIMETRIC, from the bottom up: the whole
                // picture is (0, its height, its width, -its height).
                const int64_t w = toHimetric(width);
                const int64_t h = toHimetric(height);
                if (!w || !h)
                    return kEInvalidArg;
                const int32_t xs = int32_t(c.arg(6));
                const int32_t ys = int32_t(c.arg(7));
                const int32_t cxs = int32_t(c.arg(8));
                const int32_t cys = int32_t(c.arg(9));
                const auto across = [&](int64_t v) { return int32_t(v * width / w); };
                const auto down = [&](int64_t v) { return int32_t(v * height / h); };
                const int32_t sx = across(xs);
                const int32_t sy = down(h - ys);
                const uint32_t memory = p.callStandIn(g, "CreateCompatibleDC", {c.arg(1)});
                const uint32_t was = p.callStandIn(g, "SelectObject", {memory, bitmap});
                p.callStandIn(g, "StretchBlt",
                              {c.arg(1), c.arg(2), c.arg(3), c.arg(4), c.arg(5), memory, uint32_t(sx), uint32_t(sy),
                               uint32_t(across(cxs)), uint32_t(down(-int64_t(cys))), 0x00cc0020u}); // SRCCOPY
                p.callStandIn(g, "SelectObject", {memory, was});
                p.callStandIn(g, "DeleteDC", {memory});
                return kSOk;
            }
            case 9: // set_hPal: a picture of 32 bits has no use for one
                return kSOk;
            case 10:
                put32(c, c.arg(1), selectedInto);
                return kSOk;
            case 11: { // SelectPicture(dc, the dc it was in *, bitmap *)
                const uint32_t before = selectedInto;
                if (c.arg(1))
                    p.callStandIn(g, "SelectObject", {c.arg(1), bitmap});
                selectedInto = c.arg(1);
                if (c.arg(2))
                    put32(c, c.arg(2), before);
                if (c.arg(3))
                    put32(c, c.arg(3), bitmap);
                return kSOk;
            }
            case 12:
                put32(c, c.arg(1), keepFormat);
                return kSOk;
            case 13:
                keepFormat = c.arg(1);
                return kSOk;
            case 14: // PictureChanged
                return kSOk;
            case 15: // SaveAsFile: not there
                return kENotImpl;
            case 16: // get_Attributes: a bitmap is neither scalable nor transparent
                put32(c, c.arg(1), 0);
                return kSOk;
            default:
                return std::nullopt;
            }
        }
    };

    const char *o = "ole32.dll";
    // CreateStreamOnHGlobal(block, delete on release, stream *): the
    // block's bytes to begin with, or none for a new one.
    addWhenImported(o, "CreateStreamOnHGlobal", 3, [this, pictures](Cpu &c) {
        Pictures &s = pictures();
        if (!c.valid(c.arg(2), 4))
            return kEInvalidArg;
        auto data = std::make_shared<StreamData>();
        data->global = c.arg(0);
        data->deleteOnRelease = c.arg(1) != 0;
        if (const uint32_t block = c.arg(0)) {
            const uint32_t size = _arena->size(block);
            data->bytes.assign(c.memory().data() + block, c.memory().data() + block + size);
        }
        auto stream = std::make_shared<Stream>(s, *this, data);
        s.owned.emplace_back(stream, [this, data] {
            if (data.use_count() == 1 && data->deleteOnRelease && data->global && _arena->size(data->global))
                _arena->free(data->global);
        });
        c.write32(c.arg(2), s.host.hand(stream, s.stream));
        return kSOk;
    });
    // GetHGlobalFromStream(stream, block *): the bytes written to it are in
    // the block. Windows grows the block in place; here a block too small
    // for them is swapped for one that fits, with a new handle.
    addWhenImported(o, "GetHGlobalFromStream", 2, [this, made](Cpu &c) {
        auto stream = *made ? (*made)->host.shared<Stream>(c.arg(0)) : nullptr;
        if (!stream || !c.valid(c.arg(1), 4))
            return kEInvalidArg;
        StreamData &data = *stream->data;
        const uint32_t size = uint32_t(data.bytes.size());
        if (!data.global || _arena->size(data.global) < size) {
            const uint32_t block = _arena->alloc(std::max(size, 1u));
            if (!block)
                return kEOutOfMemory;
            if (data.global && data.deleteOnRelease)
                _arena->free(data.global);
            data.global = block;
        }
        for (uint32_t i = 0; i < size; ++i)
            c.write8(data.global + i, data.bytes[i]);
        c.write32(c.arg(1), data.global);
        return kSOk;
    });

    // A picture of the bytes: a DIB section of 32 bits, top row first.
    const auto makePicture = [this, pictures](Cpu &c, const std::vector<uint8_t> &bytes, uint32_t iid,
                                              uint32_t out) -> uint32_t {
        if (!c.valid(out, 4))
            return kEPointer;
        Pictures &s = pictures();
        c.write32(out, 0);
        const std::string wanted = ComHost::guid(c, iid);
        if (wanted != s.picture.iid && wanted != s.pictureDisp.iid && wanted != kIUnknown && wanted != kIDispatch)
            return kENoInterface;
        image::Image decoded;
        if (image::decode(bytes, decoded) || decoded.w <= 0 || decoded.h <= 0)
            return kInvalidPicture;
        Scratch scratch(*this);
        const uint32_t info = scratch.block(40);
        const uint32_t bits = scratch.block(4);
        c.write32(info, 40);
        c.write32(info + 4, uint32_t(decoded.w));
        c.write32(info + 8, uint32_t(-decoded.h));
        c.write16(info + 12, 1);
        c.write16(info + 14, 32);
        const uint32_t bitmap = callStandIn("GDI32.dll", "CreateDIBSection", {0, info, 0, bits, 0, 0});
        const uint32_t pixels = c.read32(bits);
        if (!bitmap || !pixels)
            return kEOutOfMemory;
        for (int y = 0; y < decoded.h; ++y)
            for (int x = 0; x < decoded.w; ++x) {
                const uint8_t *rgba = decoded.pixel(x, y);
                const uint32_t at = pixels + 4 * uint32_t(y * decoded.w + x);
                c.write32(at, uint32_t(rgba[2]) | uint32_t(rgba[1]) << 8 | uint32_t(rgba[0]) << 16);
            }
        auto picture = std::make_shared<Picture>(s, *this);
        picture->bitmap = bitmap;
        picture->width = uint32_t(decoded.w);
        picture->height = uint32_t(decoded.h);
        s.owned.emplace_back(picture, [this, bitmap] { callStandIn("GDI32.dll", "DeleteObject", {bitmap}); });
        const bool disp = wanted == s.pictureDisp.iid || wanted == kIDispatch;
        c.write32(out, s.host.hand(picture, disp ? s.pictureDisp : s.picture));
        return kSOk;
    };
    const char *a = "OLEAUT32.dll";
    // OleLoadPicture(stream, size, run mode, iid, picture *): the bytes read
    // through the stream's own Read, all of them when the size is 0.
    addWhenImported(
        a, "OleLoadPicture", 5,
        [this, makePicture](Cpu &c) {
            const uint32_t stream = c.arg(0);
            if (!stream || !c.valid(stream, 4) || !c.valid(c.read32(stream) + 12, 4))
                return kEPointer;
            const uint32_t read = c.read32(c.read32(stream) + 12);
            Scratch scratch(*this);
            constexpr uint32_t kChunk = 0x10000;
            const uint32_t buffer = scratch.block(kChunk);
            const uint32_t got = scratch.block(4);
            std::vector<uint8_t> bytes;
            const uint32_t wanted = c.arg(1);
            while (!wanted || bytes.size() < wanted) {
                const uint32_t n = wanted ? std::min<uint32_t>(kChunk, wanted - uint32_t(bytes.size())) : kChunk;
                c.write32(got, 0);
                const uint32_t r = callGuest(read, {stream, buffer, n, got});
                const uint32_t count = std::min(c.read32(got), n);
                bytes.insert(bytes.end(), c.memory().data() + buffer, c.memory().data() + buffer + count);
                if ((r & 0x80000000u) || count < n || bytes.size() > 0x8000000u)
                    break;
            }
            return makePicture(c, bytes, c.arg(3), c.arg(4));
        },
        418); // the ordinals of the OLEAUT32.dll win32_xp_oleaut.cpp names
    // OleLoadPicturePath(path, caller, reserved, colour, iid, picture *):
    // a file's path, or a file: URL; the web isn't reached.
    addWhenImported(
        a, "OleLoadPicturePath", 6,
        [this, makePicture](Cpu &c) {
            std::string path = wideString(c, c.arg(0), 1024);
            for (const char *prefix : {"file:///", "file://"})
                if (path.size() > std::string(prefix).size() &&
                    std::equal(prefix, prefix + std::string(prefix).size(), path.begin(),
                               [](char x, char y) { return x == (y >= 'A' && y <= 'Z' ? char(y + 32) : y); })) {
                    path = path.substr(std::string(prefix).size());
                    break;
                }
            std::replace(path.begin(), path.end(), '/', '\\');
            if (path.find("://") != std::string::npos)
                return 0x800c0005u; // INET_E_RESOURCE_NOT_FOUND
            std::ifstream in(hostPath(path, false), std::ios::binary);
            if (!in)
                return 0x800c0005u;
            const std::vector<uint8_t> bytes(std::istreambuf_iterator<char>(in), {});
            return makePicture(c, bytes, c.arg(4), c.arg(5));
        },
        424);
}

} // namespace reluva::x86
