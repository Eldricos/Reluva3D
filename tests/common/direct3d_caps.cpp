// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Every answer DirectDraw and Direct3D give about the card, as a program
// asks for them, recorded byte for byte (docs/common/x86/directx.md, The
// card): what's said of its caps, formats, memory and name. The record is
// the generic card's, so a card profile can't change it unasked; 3dfx's
// cards are checked by what their specifications say, and their video
// filter on what the program shows.
//
//   reluva-tests common.unit.direct3d_caps [--update]

#include "emulation/x86/directx/directx.h"
#include "emulation/x86/graphics_card.h"
#include "emulation/x86/media_libraries.h"
#include "graphics/glide/video_filter.h"
#include "tests/common/com_program.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

const char *const kHal = "{84e63de0-46aa-11cf-816f-0000c020156e}";
const char *const kTnLHal = "{f5049e78-4861-11d2-a407-00a0c90629a8}";
const char *const kRgb = "{a4665c60-2673-11cf-a31a-00aa00b93356}";

struct Asker : test::ComProgram {
    x86::MediaLibraries media{process, x86::MediaLibraries::Machine{}};
    test::Record rec;
    uint32_t out = memory(4);
    uint32_t dd = 0;

    explicit Asker(const char *card = nullptr) {
        x86::DirectX &dx = media.directX();
        dx.useCard(card ? x86::findGraphicsCard(card) : nullptr);
        dx.drawThreads = x86::DirectX::DrawThreads::kOne;
        dx.modes = {{640, 480, 16}, {640, 480, 32}};
        uint32_t r = 1;
        CHECK(!cpu.call(process.provided("DDRAW.dll", "DirectDrawCreateEx"),
                        {0, out, guid("{15e65ec0-3b9c-11d2-b92f-00609797ea5b}"), 0}, r) &&
              r == 0);
        dd = cpu.read32(out);
        CHECK(call(dd, "SetCooperativeLevel", {0, 0x11}) == 0);
        CHECK(call(dd, "SetDisplayMode", {640, 480, 16, 0, 0}) == 0);
    }

    std::string hash(uint32_t p, uint32_t size) { return test::Hash().bytes(cpu.memory().data() + p, size).hex(); }
    uint32_t made(uint32_t pointer, const std::string &name, std::vector<uint32_t> args, size_t outAt) {
        cpu.write32(out, 0);
        args.insert(args.begin() + long(outAt), out);
        CHECK(call(pointer, name, args) == 0);
        return cpu.read32(out);
    }
    uint32_t as(uint32_t pointer, const char *iid) { return made(pointer, "QueryInterface", {guid(iid)}, 1); }
    // A structure of `size` bytes with its size in its first word.
    uint32_t sized(uint32_t size) {
        const uint32_t p = memory(size);
        cpu.write32(p, size);
        return p;
    }
    // A callback of `args` arguments named `name`, answering 1 (go on).
    uint32_t callback(const std::string &name, int args, std::function<void(x86::Cpu &)> told) {
        process.provideStdcall("test", name, args, [told = std::move(told)](x86::Cpu &c) {
            told(c);
            return 1u;
        });
        return process.provided("test", name);
    }
    // A surface; of `bits` RGB, else the display's format.
    uint32_t surface(uint32_t caps, uint32_t width, uint32_t height, uint32_t bits = 0) {
        const uint32_t desc = sized(124);
        cpu.write32(desc + 4, bits ? 0x1007 : 0x7); // CAPS, HEIGHT, WIDTH, PIXELFORMAT
        cpu.write32(desc + 8, height);
        cpu.write32(desc + 12, width);
        if (bits) {
            const uint32_t format[8] = {32,
                                        0x40,
                                        0,
                                        bits,
                                        bits == 16 ? 0xf800u : 0xff0000u,
                                        bits == 16 ? 0x07e0u : 0xff00u,
                                        bits == 16 ? 0x001fu : 0xffu,
                                        0};
            for (uint32_t i = 0; i < 8; ++i)
                cpu.write32(desc + 72 + 4 * i, format[i]);
        }
        cpu.write32(desc + 104, caps);
        return made(dd, "CreateSurface", {desc, 0}, 1);
    }
    uint32_t direct3D8() {
        media.directX().provideDirect3D8();
        uint32_t d3d = 0;
        CHECK(!cpu.call(process.provided("D3D8.dll", "Direct3DCreate8"), {120}, d3d) && d3d);
        return d3d;
    }
    // A D3DPRESENT_PARAMETERS full screen in 640 x 480 of `format`, with an automatic `depth`.
    uint32_t presentation(uint32_t format, uint32_t depth) {
        const uint32_t params = memory(52);
        const uint32_t v[13] = {640, 480, format, 0, 0, 1, 0, 0, 1, depth, 1, 0, 0};
        for (uint32_t i = 0; i < 13; ++i)
            cpu.write32(params + 4 * i, v[i]);
        return params;
    }
};

// DirectDraw's own: DDCAPS at each size, the memory, the FourCCs and the name.
void askDirectDraw(Asker &a) {
    for (const uint32_t size : {380u, 316u, 252u}) {
        const uint32_t hal = a.sized(size);
        const uint32_t hel = a.sized(size);
        CHECK(a.call(a.dd, "GetCaps", {hal, hel}) == 0);
        a.rec.add("ddraw.caps" + std::to_string(size) + ".hardware", a.hash(hal, size));
        a.rec.add("ddraw.caps" + std::to_string(size) + ".emulation", a.hash(hel, size));
    }
    const uint32_t caps = a.memory(16);
    const uint32_t total = a.memory(4);
    const uint32_t free = a.memory(4);
    for (const uint32_t kind : {0x4000u, 0x1000u, 0x4000u | 0x8000u}) { // VIDEOMEMORY, TEXTURE, LOCALVIDMEM
        a.cpu.write32(caps, kind);
        CHECK(a.call(a.dd, "GetAvailableVidMem", {caps, total, free}) == 0);
        a.rec.add("ddraw.memory." + std::to_string(kind),
                  std::to_string(a.cpu.read32(total)) + " " + std::to_string(a.cpu.read32(free)));
    }
    const uint32_t count = a.memory(4);
    const uint32_t codes = a.memory(64);
    a.cpu.write32(count, 16);
    CHECK(a.call(a.dd, "GetFourCCCodes", {count, codes}) == 0);
    a.rec.add("ddraw.fourccs", a.hash(codes, 4 * a.cpu.read32(count)));
    const uint32_t id = a.memory(1072);
    CHECK(a.call(a.dd, "GetDeviceIdentifier", {id, 0}) == 0);
    a.rec.add("ddraw7.identifier", a.hash(id, 1072));
    const uint32_t dd4 = a.as(a.dd, "{9c59509a-39bd-11d1-8c4a-00c04fd930c5}");
    CHECK(a.call(dd4, "GetDeviceIdentifier", {id, 0}) == 0);
    a.rec.add("ddraw4.identifier", a.hash(id, 1064));
}

// Direct3D 1, 2 and 3's devices, as their EnumDevices lists them, and the
// caps and texture formats of a device made of each.
void askLegacy(Asker &a) {
    const struct {
        const char *name;
        const char *iid;
        uint32_t size;
    } versions[] = {{"d3d1", "{3bba0080-2421-11cf-a31a-00aa00b93356}", 172},
                    {"d3d2", "{6aae1ec1-662a-11d0-889d-00aa00bbb76a}", 204},
                    {"d3d3", "{bb223240-e72b-11d0-a9b4-00aa00c0993e}", 252}};
    for (const auto &v : versions) {
        const uint32_t d3d = a.as(a.dd, v.iid);
        int n = 0;
        const std::string prefix = std::string(v.name) + ".devices.";
        const uint32_t listed = a.callback(std::string(v.name) + "Devices", 6, [&](x86::Cpu &c) {
            const std::string at = prefix + std::to_string(n++);
            a.rec.add(at + ".guid", a.hash(c.arg(0), 16));
            a.rec.add(at + ".names", c.string(c.arg(1)) + " / " + c.string(c.arg(2)));
            a.rec.add(at + ".hardware", a.hash(c.arg(3), c.read32(c.arg(3))));
            a.rec.add(at + ".software", a.hash(c.arg(4), c.read32(c.arg(4))));
        });
        CHECK(a.call(d3d, "EnumDevices", {listed, 0}) == 0);
        a.rec.add(prefix + "count", n);
    }
    // Direct3D 2's and 3's devices on a 565 back buffer.
    const uint32_t target = a.surface(0x2040, 64, 48);
    for (const auto &v : versions) {
        if (v.size == 172)
            continue; // Direct3D 1's device is a surface's QueryInterface
        const uint32_t d3d = a.as(a.dd, v.iid);
        const bool third = v.size == 252;
        const uint32_t device = third ? a.made(d3d, "CreateDevice", {a.guid(kHal), target, 0}, 2)
                                      : a.made(d3d, "CreateDevice", {a.guid(kHal), target}, 2);
        const uint32_t hal = a.sized(v.size);
        const uint32_t hel = a.sized(v.size);
        CHECK(a.call(device, "GetCaps", {hal, hel}) == 0);
        a.rec.add(std::string(v.name) + ".caps.hardware", a.hash(hal, v.size));
        a.rec.add(std::string(v.name) + ".caps.software", a.hash(hel, v.size));
        test::Hash formats;
        int n = 0;
        // Direct3D 2's give a DDSURFACEDESC, 3's a DDPIXELFORMAT.
        const uint32_t size = third ? 32 : 108;
        const uint32_t listed = a.callback(std::string(v.name) + "Formats", 2, [&](x86::Cpu &c) {
            formats.bytes(c.memory().data() + c.arg(0), size);
            ++n;
        });
        CHECK(a.call(device, "EnumTextureFormats", {listed, 0}) == 0);
        a.rec.add(std::string(v.name) + ".textures", std::to_string(n) + " " + formats.hex());
    }
}

// Direct3D 7's devices, their depth formats, and a device's caps and formats.
void askDirect3D7(Asker &a) {
    const uint32_t d3d = a.as(a.dd, "{f5049e77-4861-11d2-a407-00a0c90629a8}");
    int n = 0;
    const uint32_t listed = a.callback("d3d7Devices", 4, [&](x86::Cpu &c) {
        const std::string at = "d3d7.devices." + std::to_string(n++);
        a.rec.add(at + ".names", c.string(c.arg(0)) + " / " + c.string(c.arg(1)));
        a.rec.add(at + ".desc", a.hash(c.arg(2), 236));
    });
    CHECK(a.call(d3d, "EnumDevices", {listed, 0}) == 0);
    a.rec.add("d3d7.devices.count", n);
    for (const char *iid : {kHal, kTnLHal, kRgb}) {
        test::Hash depths;
        int m = 0;
        const uint32_t told = a.callback(std::string("d3d7Depths") + iid, 2, [&](x86::Cpu &c) {
            depths.bytes(c.memory().data() + c.arg(0), 32);
            ++m;
        });
        CHECK(a.call(d3d, "EnumZBufferFormats", {a.guid(iid), told, 0}) == 0);
        a.rec.add(std::string("d3d7.depths.") + iid, std::to_string(m) + " " + depths.hex());
    }
    const uint32_t target = a.surface(0x2040, 64, 48);
    const uint32_t device = a.made(d3d, "CreateDevice", {a.guid(kHal), target}, 2);
    const uint32_t desc = a.memory(236);
    CHECK(a.call(device, "GetCaps", {desc}) == 0);
    a.rec.add("d3d7.caps", a.hash(desc, 236));
    test::Hash formats;
    int m = 0;
    const uint32_t told = a.callback("d3d7Formats", 2, [&](x86::Cpu &c) {
        formats.bytes(c.memory().data() + c.arg(0), 32);
        ++m;
    });
    CHECK(a.call(device, "EnumTextureFormats", {told, 0}) == 0);
    a.rec.add("d3d7.textures", std::to_string(m) + " " + formats.hex());
}

// Direct3D 8's adapter: its name, caps, the formats it takes, and a
// device's caps and texture memory.
void askDirect3D8(Asker &a) {
    const uint32_t d3d = a.direct3D8();
    const uint32_t id = a.memory(1068);
    CHECK(a.call(d3d, "GetAdapterIdentifier", {0, 0, id}) == 0);
    a.rec.add("d3d8.identifier", a.hash(id, 1068));
    const uint32_t caps = a.memory(212);
    for (const uint32_t type : {1u, 2u, 3u}) { // HAL, REF, SW
        std::memset(a.cpu.memory().data() + caps, 0, 212);
        const uint32_t r = a.call(d3d, "GetDeviceCaps", {0, type, caps});
        a.rec.add("d3d8.caps." + std::to_string(type), std::to_string(r) + " " + a.hash(caps, 212));
    }
    // Every format of D3DFORMAT a game might ask about, by use and resource.
    const uint32_t formats[] = {
        20,         21,         22,         23, 24, 25, 26, 27, 28, 29,         30,         40,         41,
        50,         51,         52,         60, 61, 62, 63, 64, 65, 0x59565955, 0x32595559, 0x31545844, 0x32545844,
        0x33545844, 0x34545844, 0x35545844, 70, 71, 73, 75, 77, 79, 80,         100,        101,        102};
    for (const uint32_t display : {22u, 23u}) {
        test::Hash answers;
        for (const uint32_t usage : {0u, 1u, 2u}) // plain, RENDERTARGET, DEPTHSTENCIL
            for (const uint32_t resource : {1u, 3u, 4u, 5u, 6u, 7u})
                for (const uint32_t f : formats)
                    answers.i32(int32_t(a.call(d3d, "CheckDeviceFormat", {0, 1, display, usage, resource, f})));
        a.rec.add("d3d8.formats." + std::to_string(display), answers.hex());
        test::Hash types;
        for (const uint32_t target : {21u, 22u, 23u, 24u, 25u})
            for (const uint32_t windowed : {0u, 1u})
                types.i32(int32_t(a.call(d3d, "CheckDeviceType", {0, 1, display, target, windowed})));
        a.rec.add("d3d8.types." + std::to_string(display), types.hex());
    }
    test::Hash depths;
    for (const uint32_t target : {22u, 23u})
        for (const uint32_t f : {70u, 71u, 73u, 75u, 77u, 79u, 80u})
            depths.i32(int32_t(a.call(d3d, "CheckDepthStencilMatch", {0, 1, 22, target, f})));
    a.rec.add("d3d8.depths", depths.hex());
    test::Hash samples;
    for (uint32_t type = 0; type <= 16; ++type)
        samples.i32(int32_t(a.call(d3d, "CheckDeviceMultiSampleType", {0, 1, 22, 0, type})));
    a.rec.add("d3d8.multisample", samples.hex());
    // A full screen device in 640 x 480 x 32 with a D24S8 buffer.
    const uint32_t device = a.made(d3d, "CreateDevice", {0, 1, 0, 0x20, a.presentation(22, 75)}, 5);
    CHECK(a.call(device, "GetDeviceCaps", {caps}) == 0);
    a.rec.add("d3d8.device.caps", a.hash(caps, 212));
    a.rec.add("d3d8.device.memory", a.call(device, "GetAvailableTextureMem", {}));
}

void testGeneric() {
    Asker a;
    askDirectDraw(a);
    askLegacy(a);
    askDirect3D7(a);
    askDirect3D8(a);
    a.rec.check(RELUVA_SOURCE_DIR "/tests/common/data/direct3d-caps-record.txt", "common.unit.direct3d_caps",
                "tests/common/direct3d_caps.cpp");
}

// 3dfx's: what their specifications give (docs/common/x86/directx.md#the-card),
// through DirectDraw, Direct3D 7 and Direct3D 8; the software devices
// stay Microsoft's.
void testVoodoo(const char *id, uint32_t device, uint32_t textures) {
    Asker a(id);
    // Its name and PCI ids, and 16 MB.
    const uint32_t ident = a.memory(1072);
    CHECK(a.call(a.dd, "GetDeviceIdentifier", {ident, 0}) == 0);
    const std::string name = a.cpu.string(ident + 512);
    CHECK(name.rfind("3dfx Voodoo", 0) == 0);
    CHECK(a.cpu.read32(ident + 1032) == 0x121a && a.cpu.read32(ident + 1036) == device);
    const uint32_t caps = a.memory(16);
    const uint32_t total = a.memory(4);
    a.cpu.write32(caps, 0x4000);
    CHECK(a.call(a.dd, "GetAvailableVidMem", {caps, total, 0}) == 0 && a.cpu.read32(total) == 16u << 20);
    const uint32_t hal = a.sized(380);
    const uint32_t hel = a.sized(380);
    CHECK(a.call(a.dd, "GetCaps", {hal, hel}) == 0);
    CHECK(a.cpu.read32(hal + 56) == 0x400 && a.cpu.read32(hal + 76) == 0 && a.cpu.read32(hal + 60) == 16u << 20);
    // Direct3D 7's HAL: 256 a side, at 8 to 1, its texture units, 16 bits
    // only, no stencil, powers of two; RGB Emulation as it was.
    const uint32_t d3d = a.as(a.dd, "{f5049e77-4861-11d2-a407-00a0c90629a8}");
    std::vector<uint32_t> told;
    const uint32_t listed = a.callback(std::string(id) + "Devices", 4, [&](x86::Cpu &c) {
        const uint32_t p = c.arg(2);
        told.push_back(c.read32(p + 132));
        if (c.read32(p) & 0x80000) { // HWRASTERIZATION
            CHECK(c.read32(p + 136) == 256 && c.read32(p + 144) == 8);
            CHECK(c.read16(p + 184) == textures && c.read16(p + 186) == textures);
            CHECK(c.read32(p + 116) == 0x400 && c.read32(p + 120) == 0x400 && c.read32(p + 172) == 0);
            CHECK(c.read32(p + 60 + 32) & 0x2); // the triangles' POW2
        }
    });
    CHECK(a.call(d3d, "EnumDevices", {listed, 0}) == 0);
    CHECK(told == (std::vector<uint32_t>{2048, 256}));
    int depths = 0;
    const uint32_t counted = a.callback(std::string(id) + "Depths", 2, [&](x86::Cpu &c) {
        CHECK(c.read32(c.arg(0) + 12) == 16);
        ++depths;
    });
    CHECK(a.call(d3d, "EnumZBufferFormats", {a.guid(kHal), counted, 0}) == 0 && depths == 1);
    // A 32-bit target isn't drawn into by the card, but is in software.
    const uint32_t deep = a.surface(0x2040, 64, 48, 32);
    CHECK(a.call(d3d, "CreateDevice", {a.guid(kHal), deep, a.out}) == 0x88760091u); // DDERR_INVALIDPIXELFORMAT
    CHECK(a.call(d3d, "CreateDevice", {a.guid(kRgb), deep, a.out}) == 0);
    const uint32_t made = a.made(d3d, "CreateDevice", {a.guid(kHal), a.surface(0x2040, 64, 48)}, 2);
    std::vector<uint32_t> formats;
    const uint32_t each = a.callback(std::string(id) + "Formats", 2, [&](x86::Cpu &c) {
        const uint32_t p = c.arg(0);
        CHECK(!(c.read32(p + 4) & 0x4)); // no FourCC
        formats.push_back(c.read32(p + 12));
    });
    CHECK(a.call(made, "EnumTextureFormats", {each, 0}) == 0);
    // 565, 1555, 4444, P8, L8, A4L4, A8L8: none of 32 bits or compressed.
    CHECK(formats == (std::vector<uint32_t>{16, 16, 16, 8, 8, 8, 16}));
    // Direct3D 8: the same card, its 16 bits and its textures.
    const uint32_t d8 = a.direct3D8();
    const uint32_t id8 = a.memory(1068);
    CHECK(a.call(d8, "GetAdapterIdentifier", {0, 0, id8}) == 0 && a.cpu.string(id8 + 512) == name);
    CHECK(a.cpu.read32(id8 + 1032) == 0x121a && a.cpu.read32(id8 + 1036) == device);
    const uint32_t c8 = a.memory(212);
    CHECK(a.call(d8, "GetDeviceCaps", {0, 1, c8}) == 0);
    CHECK(!(a.cpu.read32(c8 + 4 * 7) & 0x10000));              // no HWTRANSFORMANDLIGHT
    CHECK((a.cpu.read32(c8 + 4 * 15) & (0x2 | 0x800)) == 0x2); // POW2, no CUBEMAP
    CHECK(a.cpu.read32(c8 + 4 * 22) == 256 && a.cpu.read32(c8 + 4 * 26) == 8);
    CHECK(a.cpu.read32(c8 + 4 * 34) == 0); // no stencil
    CHECK(a.cpu.read32(c8 + 4 * 37) == textures && a.cpu.read32(c8 + 4 * 38) == textures);
    CHECK(a.cpu.read32(c8 + 4 * 49) == 0 && a.cpu.read32(c8 + 4 * 51) == 0); // no shaders
    auto check = [&](uint32_t display, uint32_t usage, uint32_t resource, uint32_t format) {
        return a.call(d8, "CheckDeviceFormat", {0, 1, display, usage, resource, format}) == 0;
    };
    CHECK(a.call(d8, "CheckDeviceType", {0, 1, 23, 23, 0}) == 0);
    CHECK(a.call(d8, "CheckDeviceType", {0, 1, 22, 22, 0}) != 0);
    CHECK(check(23, 0, 3, 23) && check(23, 0, 3, 28) && check(23, 0, 3, 41) && check(23, 1, 1, 23));
    CHECK(!check(23, 0, 3, 21) && !check(23, 0, 3, 0x31545844) && !check(23, 0, 5, 23) && !check(22, 0, 3, 23));
    CHECK(check(23, 2, 1, 80) && !check(23, 2, 1, 75) && !check(23, 1, 1, 22));
    CHECK(a.call(d8, "CheckDepthStencilMatch", {0, 1, 23, 23, 80}) == 0);
    CHECK(a.call(d8, "CheckDepthStencilMatch", {0, 1, 23, 23, 75}) != 0);
    // Software vertex processing alone, into 5-6-5 with 16 bits of depth.
    CHECK(a.call(d8, "CreateDevice", {0, 1, 0, 0x40, a.presentation(23, 80), a.out}) != 0);
    CHECK(a.call(d8, "CreateDevice", {0, 1, 0, 0x20, a.presentation(22, 75), a.out}) != 0);
    const uint32_t dev8 = a.made(d8, "CreateDevice", {0, 1, 0, 0x20, a.presentation(23, 80)}, 5);
    CHECK(a.call(dev8, "CreateTexture", {512, 512, 1, 0, 23, 1, a.out}) != 0);
    CHECK(a.call(dev8, "CreateTexture", {256, 256, 1, 0, 21, 1, a.out}) != 0);
    CHECK(a.call(dev8, "CreateTexture", {256, 32, 1, 0, 23, 1, a.out}) == 0);
    CHECK(a.call(dev8, "CreateCubeTexture", {64, 1, 0, 23, 1, a.out}) != 0);
}

// A 16-bit primary written through Lock, as a game's Direct3D drew it: a
// grey dithered as Direct3D's 16-bit targets are (ditherAt) on the left, black and white on the
// right. Shown through the card's filter only with the player's say and a
// card that has one, as glide::videoFilter gives it, the grey smoother and
// the edge kept.
void testVideoFilter() {
    constexpr int kOrder[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    constexpr uint32_t kWidth = 640;
    constexpr uint32_t kHeight = 480;
    std::vector<uint16_t> drawn(size_t(kWidth) * kHeight);
    for (uint32_t y = 0; y < kHeight; ++y)
        for (uint32_t x = 0; x < kWidth; ++x) {
            const double t = (kOrder[y & 3][x & 3] + 0.5) / 16;
            const auto level = [&](double max) { return uint32_t(132.0 / 255 * max + t); };
            drawn[size_t(y) * kWidth + x] = x < 320   ? uint16_t(level(31) << 11 | level(63) << 5 | level(31))
                                            : x < 480 ? uint16_t(0)
                                                      : uint16_t(0xffff);
        }
    const auto shown = [&](const char *card, bool filter, bool dither) {
        Asker a(card);
        x86::DirectX &dx = a.media.directX();
        dx.useCard(dx.card, filter);
        dx.dither = dither;
        const uint32_t primary = a.surface(0x200, 0, 0); // DDSCAPS_PRIMARYSURFACE
        const uint32_t desc = a.sized(124);
        CHECK(a.call(primary, "Lock", {0, desc, 1, 0}) == 0);
        const uint32_t pitch = a.cpu.read32(desc + 16);
        const uint32_t bits = a.cpu.read32(desc + 36);
        for (uint32_t y = 0; y < kHeight; ++y)
            for (uint32_t x = 0; x < kWidth; ++x)
                a.cpu.write16(bits + y * pitch + x * 2, drawn[size_t(y) * kWidth + x]);
        CHECK(a.call(primary, "Unlock", {0}) == 0);
        const x86::DirectX::Frame &f = dx.frame();
        CHECK(f.width == int(kWidth) && f.height == int(kHeight));
        CHECK(f.looked); // 16 bits have their card's look, filtered or not
        return f.pixels;
    };
    const auto expected = [&](int ditherMode) {
        glide::Pipeline::GammaTables identity{};
        for (auto &table : identity)
            for (size_t i = 0; i < table.size(); ++i)
                table[i] = uint8_t(i);
        Surface out;
        glide::videoFilter(drawn.data(), int(kWidth), int(kHeight), ditherMode, glide::kVideoFilterDelta, identity,
                           out);
        std::vector<uint32_t> p(size_t(kWidth) * kHeight);
        for (uint32_t y = 0; y < kHeight; ++y)
            for (uint32_t x = 0; x < kWidth; ++x) {
                const uint8_t *c = out.row(int(y)) + size_t(x) * 4;
                p[size_t(y) * kWidth + x] = 0xff000000u | uint32_t(c[0]) << 16 | uint32_t(c[1]) << 8 | c[2];
            }
        return p;
    };
    const std::vector<uint32_t> plain = shown("voodoo3", false, true);
    CHECK(shown(nullptr, true, true) == plain); // the generic card has no filter
    CHECK(shown("voodoo3", true, true) == expected(glide::kDither4x4));
    CHECK(shown("banshee", true, true) == expected(glide::kDither4x4));
    // Where the game's dither wasn't let through, none is taken out.
    const std::vector<uint32_t> filtered = shown("voodoo3", true, false);
    CHECK(filtered == expected(glide::kDitherDisable) && filtered != plain);
    // The grey's green, inside it: spread over fewer levels, its mean kept
    // within a level; the edge's pixels each side not averaged across it,
    // though the dither taken out moves them by a few levels.
    const std::vector<uint32_t> smooth = shown("voodoo3", true, true);
    const auto spread = [&](const std::vector<uint32_t> &p, double &mean) {
        uint32_t low = 255;
        uint32_t high = 0;
        double sum = 0;
        int n = 0;
        for (uint32_t y = 8; y < 64; ++y)
            for (uint32_t x = 8; x < 64; ++x, ++n) {
                const uint32_t g = p[size_t(y) * kWidth + x] >> 8 & 0xff;
                low = std::min(low, g), high = std::max(high, g), sum += g;
            }
        mean = sum / n;
        return high - low;
    };
    double before = 0;
    double after = 0;
    const uint32_t wide = spread(plain, before);
    const uint32_t narrow = spread(smooth, after);
    CHECK(narrow < wide && std::abs(after - before) <= 1);
    for (uint32_t y = 0; y < kHeight; ++y) {
        CHECK((smooth[size_t(y) * kWidth + 479] >> 8 & 0xff) < 8);
        CHECK((smooth[size_t(y) * kWidth + 480] >> 8 & 0xff) > 247);
    }
    // A 32-bit primary has no card's look of its own, for the presenter's
    // to add; what a card's own video output shows has.
    Asker a("voodoo3");
    x86::DirectX &dx = a.media.directX();
    CHECK(a.call(a.dd, "SetDisplayMode", {640, 480, 32, 0, 0}) == 0);
    const uint32_t primary = a.surface(0x200, 0, 0);
    const uint32_t desc = a.sized(124);
    CHECK(a.call(primary, "Lock", {0, desc, 1, 0}) == 0);
    CHECK(a.call(primary, "Unlock", {0}) == 0);
    CHECK(dx.frame().width == 640 && !dx.frame().looked);
    const std::vector<uint32_t> black(16, 0);
    dx.showScreen(black.data(), 4, 4);
    CHECK(dx.frame().looked);
}

} // namespace

static const test::Suite kSuite("common.unit.direct3d_caps",
                                {
                                    {"generic", [](const std::filesystem::path &) { testGeneric(); }},
                                    {"voodoo3", [](const std::filesystem::path &) { testVoodoo("voodoo3", 5, 2); }},
                                    {"banshee", [](const std::filesystem::path &) { testVoodoo("banshee", 3, 1); }},
                                    {"video filter", [](const std::filesystem::path &) { testVideoFilter(); }},
                                });
