// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Direct3D 8 in the DirectX stand-in: what it offers and refuses, its
// textures, buffers, draws and state blocks, and what it draws beyond
// Direct3D 7, on one thread and with the GPU.
//
//   reluva-tests common.unit.direct3d8

#include "backends/graphics/sdl3/sdl_compute.h"
#include "emulation/x86/com.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/win32.h"
#include "graphics/gpu_compute.h"
#include "tests/support/test.h"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace reluva;

namespace {

constexpr uint32_t kWidth = 640;
constexpr uint32_t kHeight = 480;
constexpr uint32_t kInvalidCall = 0x8876086cu;
constexpr uint32_t kNotAvailable = 0x8876086au;

// D3DFORMAT.
enum : uint32_t {
    kA8R8G8B8 = 21,
    kX8R8G8B8 = 22,
    kR5G6B5 = 23,
    kA8 = 28,
    kP8 = 41,
    kL8 = 50,
    kD24S8 = 75,
    kD16 = 80,
    kIndex16 = 101,
    kV8U8 = 60,
    kL6V5U5 = 61,
    kX8L8V8U8 = 62,
    kQ8W8V8U8 = 63,
    kDxt1 = 0x31545844,
    kDxt3 = 0x33545844,
    kDxt5 = 0x35545844
};

// The methods by their place in the interface, from IUnknown's (d3d8.h).
enum Direct3D : uint32_t {
    kGetAdapterModeCount = 6,
    kEnumAdapterModes = 7,
    kCheckDeviceType = 9,
    kCheckDeviceFormat = 10,
    kCheckDepthStencilMatch = 12,
    kGetDeviceCaps = 13,
    kCreateDevice = 15
};
enum Method : uint32_t {
    kRelease = 2,
    kGetDirect3D = 6,
    kReset = 14,
    kPresent = 15,
    kGetBackBuffer = 16,
    kCreateTexture = 20,
    kCreateCubeTexture = 22,
    kCreateVertexBuffer = 23,
    kCreateIndexBuffer = 24,
    kCreateDepthStencilSurface = 26,
    kCreateImageSurface = 27,
    kCopyRects = 28,
    kUpdateTexture = 29,
    kGetFrontBuffer = 30,
    kSetRenderTarget = 31,
    kGetRenderTarget = 32,
    kGetDepthStencilSurface = 33,
    kBeginScene = 34,
    kEndScene = 35,
    kClear = 36,
    kSetTransform = 37,
    kSetViewport = 40,
    kGetViewport = 41,
    kSetMaterial = 42,
    kSetLight = 44,
    kGetLight = 45,
    kLightEnable = 46,
    kSetRenderState = 50,
    kGetRenderState = 51,
    kBeginStateBlock = 52,
    kEndStateBlock = 53,
    kApplyStateBlock = 54,
    kCaptureStateBlock = 55,
    kCreateStateBlock = 57,
    kGetTexture = 60,
    kSetTexture = 61,
    kGetTextureStageState = 62,
    kSetTextureStageState = 63,
    kSetPaletteEntries = 66,
    kSetCurrentTexturePalette = 68,
    kDrawPrimitive = 70,
    kDrawIndexedPrimitive = 71,
    kDrawPrimitiveUP = 72,
    kDrawIndexedPrimitiveUP = 73,
    kCreateVertexShader = 75,
    kSetVertexShader = 76,
    kGetVertexShader = 77,
    kDeleteVertexShader = 78,
    kSetVertexShaderConstant = 79,
    kGetVertexShaderConstant = 80,
    kGetVertexShaderDeclaration = 81,
    kGetVertexShaderFunction = 82,
    kSetStreamSource = 83,
    kGetStreamSource = 84,
    kSetIndices = 85,
    kCreatePixelShader = 87,
    kSetPixelShader = 88,
    kGetPixelShader = 89,
    kDeletePixelShader = 90,
    kSetPixelShaderConstant = 91,
    kGetPixelShaderConstant = 92,
    kGetPixelShaderFunction = 93
};

uint32_t bits(float f) {
    return std::bit_cast<uint32_t>(f);
}

using Threads = x86::DirectX::DrawThreads;

// A windowless device, full screen in 640 x 480 x 32 unless told otherwise.
struct Harness {
    x86::Cpu cpu{64u << 20};
    x86::Win32Process process{cpu};
    x86::DirectX dx{process};
    uint32_t out = block(8);
    uint32_t params = block(52);
    uint32_t d3d = 0;
    uint32_t device = 0;
    std::vector<uint32_t> shown; // the last frame

    explicit Harness(Threads threads, uint32_t swapEffect = 1) {
        dx.drawThreads = threads;
        dx.modes = {{640, 480, 16}, {640, 480, 32}};
        dx.presented = [this](const x86::DirectX::Frame &frame) { shown = frame.pixels; };
        dx.provideDirect3D8();
        CHECK(!cpu.call(process.provided("D3D8.dll", "Direct3DCreate8"), {120}, d3d) && d3d);
        present(kX8R8G8B8, swapEffect);
        CHECK(call(d3d, kCreateDevice, {0, 1, 0, 0x20, params, out}) == 0);
        device = cpu.read32(out);
        state(22, 1);  // CULLMODE: none
        state(137, 0); // LIGHTING
        stage(1, 3);   // COLOROP: SELECTARG2, the vertices' colour
        stage(3, 0);
        stage(4, 3); // ALPHAOP
        stage(6, 0);
    }
    // The D3DPRESENT_PARAMETERS of a full screen device with a D24S8 buffer.
    void present(uint32_t format, uint32_t swapEffect) {
        const uint32_t v[13] = {kWidth, kHeight, format, 0, 0, swapEffect, 0, 0, 1, kD24S8, 1, 0, 0};
        for (uint32_t i = 0; i < 13; ++i)
            cpu.write32(params + 4 * i, v[i]);
    }
    uint32_t block(uint32_t size) {
        const uint32_t a = process.memory().alloc(size);
        for (uint32_t i = 0; i < size; ++i)
            cpu.write8(a + i, 0);
        return a;
    }
    uint32_t words(const std::vector<uint32_t> &v) {
        const uint32_t a = block(uint32_t(v.size()) * 4 + 4);
        for (uint32_t i = 0; i < v.size(); ++i)
            cpu.write32(a + 4 * i, v[i]);
        return a;
    }
    // Method `index` of the interface at `self`.
    uint32_t call(uint32_t self, uint32_t index, std::vector<uint32_t> args) {
        args.insert(args.begin(), self);
        uint32_t r = 0;
        CHECK(!cpu.call(cpu.read32(cpu.read32(self) + 4 * index), args, r));
        return r;
    }
    uint32_t on(Method m, std::vector<uint32_t> args) { return call(device, m, std::move(args)); }
    // What a method of the device gives out, its `args` first.
    uint32_t made(Method m, std::vector<uint32_t> args) {
        args.push_back(out);
        CHECK(on(m, args) == 0);
        return cpu.read32(out);
    }
    void state(uint32_t which, uint32_t value) { CHECK(on(kSetRenderState, {which, value}) == 0); }
    void stage(uint32_t which, uint32_t value, uint32_t of = 0) {
        CHECK(on(kSetTextureStageState, {of, which, value}) == 0);
    }
    void clear(uint32_t color) { CHECK(on(kClear, {0, 0, 7, color, bits(1), 0}) == 0); }
    // A texture of `width` pixels across filled by `write` with its rows' memory and pitch.
    template<typename Write>
    uint32_t texture(uint32_t width, uint32_t height, uint32_t levels, uint32_t format, const Write &write) {
        const uint32_t t = made(kCreateTexture, {width, height, levels, 0, format, 1});
        CHECK(call(t, 16, {0, out, 0, 0}) == 0); // LockRect
        write(cpu.read32(out + 4), cpu.read32(out));
        CHECK(call(t, 17, {0}) == 0);
        return t;
    }
    // A pixel of a surface as it's stored.
    uint32_t pixel(uint32_t surface, uint32_t x, uint32_t y) {
        CHECK(call(surface, 9, {out, 0, 0x10}) == 0); // LockRect: READONLY
        const uint32_t v = cpu.read32(cpu.read32(out + 4) + y * cpu.read32(out) + 4 * x);
        CHECK(call(surface, 10, {}) == 0);
        return v;
    }
    // The render target's, without its alpha.
    uint32_t drawn(uint32_t x, uint32_t y) {
        const uint32_t target = made(kGetRenderTarget, {});
        const uint32_t v = pixel(target, x, y) & 0xffffff;
        call(target, kRelease, {});
        return v;
    }
    // A rectangle of transformed, coloured vertices with one set of texture
    // coordinates, 0 to 1 across it.
    void quad(float x0, float y0, float x1, float y1, uint32_t color, float z = 0.5f) {
        std::vector<uint32_t> v;
        for (const auto &[u, t] : {std::pair{0.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, 1.0f}, {1.0f, 1.0f}})
            for (const uint32_t w :
                 {bits(x0 + u * (x1 - x0)), bits(y0 + t * (y1 - y0)), bits(z), bits(1), color, bits(u), bits(t)})
                v.push_back(w);
        const uint32_t at = words(v);
        CHECK(on(kSetVertexShader, {0x4 | 0x40 | 0x100}) == 0); // XYZRHW, DIFFUSE, TEX1
        CHECK(on(kDrawPrimitiveUP, {5, 2, at, 28}) == 0);
        process.memory().free(at);
    }
};

// Colours equal but for `by` in each channel.
bool near(uint32_t a, uint32_t b, int by = 1) {
    for (int shift = 0; shift < 32; shift += 8)
        if (std::abs(int(a >> shift & 255) - int(b >> shift & 255)) > by)
            return false;
    return true;
}

void testOffered() {
    Harness h(Threads::kOne);
    CHECK(h.call(h.d3d, kGetAdapterModeCount, {0}) == 2);
    CHECK(h.call(h.d3d, kEnumAdapterModes, {0, 1, h.params}) == 0);
    CHECK(h.cpu.read32(h.params) == 640 && h.cpu.read32(h.params + 12) == kX8R8G8B8);
    CHECK(h.call(h.d3d, kEnumAdapterModes, {0, 2, h.params}) == kInvalidCall);
    CHECK(h.call(h.d3d, kCheckDeviceType, {0, 1, kX8R8G8B8, kA8R8G8B8, 0}) == 0);
    CHECK(h.call(h.d3d, kCheckDeviceType, {0, 1, kR5G6B5, kX8R8G8B8, 0}) == kNotAvailable);
    CHECK(h.call(h.d3d, kCheckDeviceType, {0, 2, kX8R8G8B8, kX8R8G8B8, 0}) == kNotAvailable);
    CHECK(h.call(h.d3d, kCheckDeviceFormat, {0, 1, kX8R8G8B8, 0, 3, kDxt3}) == 0);
    CHECK(h.call(h.d3d, kCheckDeviceFormat, {0, 1, kX8R8G8B8, 2, 1, kD24S8}) == 0);
    CHECK(h.call(h.d3d, kCheckDeviceFormat, {0, 1, kX8R8G8B8, 2, 3, kD24S8}) == kNotAvailable);
    CHECK(h.call(h.d3d, kCheckDeviceFormat, {0, 1, kX8R8G8B8, 1, 3, kDxt1}) == kNotAvailable);
    CHECK(h.call(h.d3d, kCheckDeviceFormat, {0, 1, kX8R8G8B8, 0, 4, kX8R8G8B8}) == kNotAvailable); // a cube texture
    CHECK(h.call(h.d3d, kCheckDepthStencilMatch, {0, 1, kX8R8G8B8, kX8R8G8B8, kD16}) == 0);
    const uint32_t caps = h.block(212 + 4);
    CHECK(h.call(h.d3d, kGetDeviceCaps, {0, 1, caps}) == 0);
    CHECK(h.cpu.read32(caps + 4 * 22) == 2048);        // MaxTextureWidth
    CHECK(h.cpu.read32(caps + 4 * 34) == 0xff);        // StencilCaps
    CHECK(h.cpu.read32(caps + 4 * 42) == 4);           // MaxVertexBlendMatrices
    CHECK(h.cpu.read32(caps + 4 * 43) == 0);           // MaxVertexBlendMatrixIndex
    CHECK(h.cpu.read32(caps + 4 * 49) == 0xfffe0101u); // VertexShaderVersion
    CHECK(h.cpu.read32(caps + 4 * 50) == 96);          // MaxVertexShaderConst
    CHECK(h.cpu.read32(caps + 4 * 51) == 0xffff0104u); // PixelShaderVersion
    CHECK(h.cpu.read32(caps + 4 * 52) == bits(8));     // MaxPixelShaderValue
    CHECK(h.cpu.read32(caps + 4 * 53) == 0);           // nothing past the end
    CHECK(h.cpu.read32(h.params + 4 * 5) == 1);        // (EnumAdapterModes wrote only its 16 bytes)
    CHECK(h.made(kGetDirect3D, {}) == h.d3d);
    // Without a way of processing vertices, or in a mode there isn't: no device.
    h.present(kX8R8G8B8, 1);
    CHECK(h.call(h.d3d, kCreateDevice, {0, 1, 0, 0, h.params, h.out}) == kInvalidCall);
    h.cpu.write32(h.params, 641);
    CHECK(h.call(h.d3d, kCreateDevice, {0, 1, 0, 0x20, h.params, h.out}) == kInvalidCall);
    CHECK(h.cpu.read32(h.out) == 0);
}

// The display's mode, frames shown, Reset, and the desktop's mode after.
void testPresent(Threads threads) {
    for (const uint32_t effect : {1u, 2u, 3u}) { // DISCARD, FLIP, COPY
        Harness h(threads, effect);
        CHECK(h.cpu.read32(h.params + 12) == 1); // the back buffers made for none asked
        CHECK(h.process.screenWidth == int(kWidth));
        for (const uint32_t color : {0xff0000u, 0x00ff00u, 0x0000ffu}) {
            CHECK(h.on(kBeginScene, {}) == 0);
            h.clear(0x202020);
            h.quad(10, 10, 20, 20, 0xff000000u | color);
            CHECK(h.on(kEndScene, {}) == 0);
            CHECK(h.on(kPresent, {0, 0, 0, 0}) == 0);
            CHECK(h.shown.size() == size_t(kWidth) * kHeight);
            CHECK((h.shown[15 * kWidth + 15] & 0xffffff) == color && (h.shown[0] & 0xffffff) == 0x202020);
        }
        const uint32_t copy = h.made(kCreateImageSurface, {kWidth, kHeight, kA8R8G8B8});
        CHECK(h.on(kGetFrontBuffer, {copy}) == 0);
        CHECK((h.pixel(copy, 15, 15) & 0xffffff) == 0x0000ff);
        const uint32_t part = h.words({10, 10, 20, 20});
        CHECK(h.on(kPresent, {part, 0, 0, 0}) == (effect == 3 ? 0 : kInvalidCall));
        if (effect == 3)
            CHECK((h.shown[0] & 0xffffff) == 0x0000ff); // stretched over it all
    }
    Harness h(threads);
    h.state(7, 0);
    h.present(kR5G6B5, 1);
    CHECK(h.on(kReset, {h.params}) == 0);
    CHECK(h.process.screenBits == 16);
    CHECK(h.on(kGetRenderState, {7, h.out}) == 0 && h.cpu.read32(h.out) == 1); // as with a new device
    h.clear(0xff0000);
    CHECK(h.on(kPresent, {0, 0, 0, 0}) == 0);
    CHECK((h.shown[0] & 0xffffff) == 0xff0000);
    CHECK(h.on(kRelease, {}) == 0);
    CHECK(h.process.screenWidth != int(kWidth) || h.process.screenBits != 16);
}

// What the device keeps lives on when the program lets go, and is given
// out again.
void testReferences(Threads threads) {
    Harness h(threads);
    const uint32_t t = h.texture(4, 4, 0, kX8R8G8B8, [](uint32_t, uint32_t) {});
    CHECK(h.call(t, 13, {}) == 3); // GetLevelCount: 4, 2, 1
    CHECK(h.call(t, 15, {1, h.out}) == 0);
    const uint32_t level = h.cpu.read32(h.out);
    const uint32_t desc = h.block(32);
    CHECK(h.call(level, 8, {desc}) == 0); // GetDesc
    CHECK(h.cpu.read32(desc) == kX8R8G8B8 && h.cpu.read32(desc + 24) == 2);
    CHECK(h.call(level, kRelease, {}) == 0);
    CHECK(h.on(kSetTexture, {0, t}) == 0);
    CHECK(h.call(t, kRelease, {}) == 0);
    const uint32_t again = h.made(kGetTexture, {0});
    CHECK(again && h.call(again, 13, {}) == 3);
    CHECK(h.on(kSetTexture, {0, 0}) == 0);
    CHECK(h.call(again, kRelease, {}) == 0);
    CHECK(h.made(kGetTexture, {0}) == 0);
    const uint32_t back = h.made(kGetBackBuffer, {0, 0});
    CHECK(back == h.made(kGetRenderTarget, {}));
    CHECK(h.call(back, kRelease, {}) == 1 && h.call(back, kRelease, {}) == 0);
    // Private data, by its GUID.
    const uint32_t guid = h.words({1, 2, 3, 4});
    const uint32_t data = h.words({42});
    const uint32_t s = h.made(kCreateImageSurface, {4, 4, kX8R8G8B8});
    CHECK(h.call(s, 4, {guid, data, 4, 0}) == 0);
    h.cpu.write32(h.out + 4, 4);
    CHECK(h.call(s, 5, {guid, h.out, h.out + 4}) == 0 && h.cpu.read32(h.out) == 42);
    CHECK(h.call(s, 6, {guid}) == 0 && h.call(s, 6, {guid}) == 0x88760866u);
}

// Each format's texels as drawn, nearest.
void testTextures(Threads threads) {
    Harness h(threads);
    h.stage(1, 2); // SELECTARG1: the texture's
    h.stage(4, 2);
    const auto shows = [&](uint32_t texture, uint32_t x, uint32_t y, uint32_t size) {
        CHECK(h.on(kSetTexture, {0, texture}) == 0);
        h.clear(0);
        h.quad(-0.5f, -0.5f, float(size) - 0.5f, float(size) - 0.5f, 0xffffffffu);
        return h.drawn(x, y);
    };
    // One block: red and blue, and those between; rows of 0, 1, 2 and 3.
    const auto colors = [&](uint32_t at, uint32_t c0, uint32_t c1) {
        h.cpu.write32(at, c0 | c1 << 16);
        h.cpu.write32(at + 4, 0xffaa5500u);
    };
    const uint32_t dxt1 = h.texture(4, 4, 1, kDxt1, [&](uint32_t at, uint32_t pitch) {
        CHECK(pitch == 8);
        colors(at, 0xf800, 0x001f);
    });
    CHECK(shows(dxt1, 0, 0, 4) == 0xff0000 && shows(dxt1, 3, 1, 4) == 0x0000ff);
    CHECK(near(shows(dxt1, 1, 2, 4), 0xaa0055) && near(shows(dxt1, 1, 3, 4), 0x5500aa));
    // The other way round: halfway, and nothing, which an alpha test leaves out.
    const uint32_t cut = h.texture(4, 4, 1, kDxt1, [&](uint32_t at, uint32_t) { colors(at, 0x001f, 0xf800); });
    CHECK(near(shows(cut, 0, 2, 4), 0x800080));
    h.state(15, 1); // ALPHATESTENABLE, GREATER than 0
    h.state(25, 5);
    CHECK(h.on(kSetTexture, {0, cut}) == 0);
    h.clear(0x123456);
    h.quad(-0.5f, -0.5f, 3.5f, 3.5f, 0xffffffffu);
    CHECK(h.drawn(0, 3) == 0x123456 && h.drawn(0, 0) == 0x0000ff);
    h.state(15, 0);
    // The alphas, blended over black.
    h.state(27, 1); // ALPHABLENDENABLE, SRCALPHA, ZERO
    h.state(19, 5);
    h.state(20, 1);
    const uint32_t dxt3 = h.texture(4, 4, 1, kDxt3, [&](uint32_t at, uint32_t pitch) {
        CHECK(pitch == 16);
        h.cpu.write32(at, 0x0000fa50); // 0, 5, 10 and 15 of 15
        h.cpu.write32(at + 4, 0);
        colors(at + 8, 0xffff, 0xffff);
        h.cpu.write32(at + 12, 0);
    });
    CHECK(shows(dxt3, 0, 0, 4) == 0 && near(shows(dxt3, 1, 0, 4), 0x555555) && shows(dxt3, 3, 0, 4) == 0xffffff);
    const uint32_t dxt5 = h.texture(4, 4, 1, kDxt5, [&](uint32_t at, uint32_t) {
        h.cpu.write32(at, 0x00ff | (0u | 1u << 3 | 2u << 6 | 7u << 9)
                                       << 16); // 255 and 0; the first, second, third and last
        h.cpu.write32(at + 4, 0);
        colors(at + 8, 0xffff, 0xffff);
        h.cpu.write32(at + 12, 0);
    });
    CHECK(shows(dxt5, 0, 0, 4) == 0xffffff && shows(dxt5, 1, 0, 4) == 0);
    CHECK(near(shows(dxt5, 2, 0, 4), 0xdbdbdb) && near(shows(dxt5, 3, 0, 4), 0x242424));
    h.state(27, 0);
    // Luminance, alpha alone (black), and the palette set, and set anew.
    const auto bytes = [&](uint32_t at, uint32_t) { h.cpu.write32(at, 0x03028001); };
    CHECK(shows(h.texture(4, 1, 1, kL8, bytes), 1, 0, 4) == 0x808080);
    CHECK(shows(h.texture(4, 1, 1, kA8, bytes), 1, 0, 4) == 0);
    const uint32_t indexed = h.texture(4, 1, 1, kP8, bytes);
    std::vector<uint32_t> entries(256, 0);
    entries[1] = 0x000000ff; // red first
    CHECK(h.on(kSetPaletteEntries, {5, h.words(entries)}) == 0);
    CHECK(h.on(kSetCurrentTexturePalette, {5}) == 0);
    CHECK(shows(indexed, 0, 0, 4) == 0xff0000);
    entries[1] = 0x0000ff00;
    CHECK(h.on(kSetPaletteEntries, {5, h.words(entries)}) == 0);
    CHECK(shows(indexed, 0, 0, 4) == 0x00ff00);
}

// The smaller levels, by MIPFILTER's Direct3D 8 numbers.
void testMipmaps(Threads threads) {
    Harness h(threads);
    h.stage(1, 2);
    const uint32_t t = h.made(kCreateTexture, {8, 8, 2, 0, kX8R8G8B8, 1});
    for (const uint32_t level : {0u, 1u}) {
        CHECK(h.call(t, 16, {level, h.out, 0, 0}) == 0);
        const uint32_t pitch = h.cpu.read32(h.out);
        const uint32_t at = h.cpu.read32(h.out + 4);
        for (uint32_t y = 0; y < 8u >> level; ++y)
            for (uint32_t x = 0; x < 8u >> level; ++x)
                h.cpu.write32(at + y * pitch + 4 * x, level ? 0x00ff00u : 0xff0000u);
        CHECK(h.call(t, 17, {level}) == 0);
    }
    CHECK(h.on(kSetTexture, {0, t}) == 0);
    for (const auto &[filter, color] : {std::pair{0u, 0xff0000u}, {1u, 0x00ff00u}, {2u, 0x00ff00u}}) {
        h.stage(18, filter);
        h.clear(0);
        h.quad(-0.5f, -0.5f, 3.5f, 3.5f, 0xffffffffu); // at half its size
        CHECK(h.drawn(1, 1) == color);
    }
}

// Vertex and index buffers, by an FVF and by a layout from two streams.
void testBuffers(Threads threads) {
    Harness h(threads);
    const auto filled = [&](uint32_t buffer, const std::vector<uint32_t> &v) {
        CHECK(h.call(buffer, 11, {0, 0, h.out, 0}) == 0); // Lock
        const uint32_t at = h.cpu.read32(h.out);
        for (uint32_t i = 0; i < v.size(); ++i)
            h.cpu.write32(at + 4 * i, v[i]);
        CHECK(h.call(buffer, 12, {}) == 0);
    };
    // A vertex off the screen, then the whole of clip space.
    const auto at = [](float x, float y) { return std::vector<uint32_t>{bits(x), bits(y), bits(0.5f)}; };
    std::vector<uint32_t> positions;
    std::vector<uint32_t> both;
    for (const auto &p : {at(9, 9), at(-1, 1), at(1, 1), at(-1, -1), at(1, -1)}) {
        positions.insert(positions.end(), p.begin(), p.end());
        both.insert(both.end(), p.begin(), p.end());
        both.push_back(0xff00ff00u);
    }
    const uint32_t vertices = h.made(kCreateVertexBuffer, {80, 0, 0x42, 1});
    const uint32_t indices = h.made(kCreateIndexBuffer, {16, 0, kIndex16, 1});
    filled(vertices, both);
    filled(indices, {0xffffffffu, 0u | 1u << 16, 2u | 2u << 16, 1u | 3u << 16}); // two to skip, two triangles
    CHECK(h.on(kSetVertexShader, {0x42}) == 0);                                  // XYZ, DIFFUSE
    CHECK(h.on(kSetStreamSource, {0, vertices, 16}) == 0);
    h.clear(0);
    CHECK(h.on(kDrawPrimitive, {5, 1, 2}) == 0);
    CHECK(h.drawn(5, 5) == 0x00ff00 && h.drawn(630, 470) == 0x00ff00);
    CHECK(h.on(kSetIndices, {indices, 1}) == 0);
    h.clear(0);
    CHECK(h.on(kDrawIndexedPrimitive, {4, 0, 4, 2, 2}) == 0);
    CHECK(h.drawn(5, 5) == 0x00ff00 && h.drawn(630, 470) == 0x00ff00);
    // What's drawn stays as its buffers were then, and what's next is as
    // they are now, however often they were drawn before.
    h.clear(0);
    for (int i = 0; i < 4; ++i)
        CHECK(h.on(kDrawIndexedPrimitive, {4, 0, 4, 2, 2}) == 0);
    for (size_t i = 3; i < both.size(); i += 4)
        both[i] = 0xffff0000u;
    filled(vertices, both);
    filled(indices, {0xffffffffu, 0u | 1u << 16, 2u | 2u << 16, 2u | 2u << 16}); // the second triangle gone
    CHECK(h.on(kDrawIndexedPrimitive, {4, 0, 4, 2, 2}) == 0);
    CHECK(h.drawn(5, 5) == 0xff0000 && h.drawn(630, 470) == 0x00ff00);
    for (size_t i = 3; i < both.size(); i += 4)
        both[i] = 0xff00ff00u;
    filled(vertices, both);
    filled(indices, {0xffffffffu, 0u | 1u << 16, 2u | 2u << 16, 1u | 3u << 16});
    CHECK(h.on(kSetStreamSource, {0, vertices, 12}) == 0); // too near together for the FVF
    CHECK(h.on(kDrawPrimitive, {5, 1, 2}) == kInvalidCall);

    // Positions in stream 0; in stream 1, a dword skipped, then colours.
    const uint32_t declaration =
        h.words({0x20000000u, 0x40020000u, 0x20000001u, 0x50010000u, 0x40040005u, 0xffffffffu});
    CHECK(h.on(kCreateVertexShader, {declaration, 0, h.out, 0}) == 0);
    const uint32_t layout = h.cpu.read32(h.out);
    const uint32_t first = h.made(kCreateVertexBuffer, {60, 0, 0, 1});
    const uint32_t second = h.made(kCreateVertexBuffer, {40, 0, 0, 1});
    filled(first, positions);
    filled(second, {0, 0, 0, 0xff0000ffu, 0, 0xff0000ffu, 0, 0xff0000ffu, 0, 0xff0000ffu});
    CHECK(h.on(kSetVertexShader, {layout}) == 0);
    CHECK(h.on(kSetStreamSource, {0, first, 12}) == 0 && h.on(kSetStreamSource, {1, second, 8}) == 0);
    h.clear(0);
    CHECK(h.on(kDrawIndexedPrimitive, {4, 0, 4, 2, 2}) == 0);
    CHECK(h.drawn(5, 5) == 0x0000ff && h.drawn(630, 470) == 0x0000ff);
    CHECK(h.on(kDeleteVertexShader, {layout}) == 0);
    CHECK(h.on(kGetVertexShader, {h.out}) == 0 && h.cpu.read32(h.out) == 0);

    // A draw from the program's own memory leaves stream 0 and the indices empty.
    const uint32_t loose = h.words({0u | 1u << 16, 2u | 2u << 16, 1u | 3u << 16});
    CHECK(h.on(kSetVertexShader, {0x42}) == 0);
    h.clear(0);
    CHECK(h.on(kDrawIndexedPrimitiveUP, {4, 0, 4, 2, loose, kIndex16, h.words({both.begin() + 4, both.end()}), 16}) ==
          0);
    CHECK(h.drawn(5, 5) == 0x00ff00 && h.drawn(630, 470) == 0x00ff00);
    CHECK(h.on(kGetStreamSource, {0, h.out, h.out + 4}) == 0 && h.cpu.read32(h.out) == 0);
    CHECK(h.on(kDrawIndexedPrimitive, {4, 0, 4, 2, 2}) == kInvalidCall);
}

// COLORWRITEENABLE, BLENDOP and ZBIAS.
void testOutput(Threads threads) {
    Harness h(threads);
    const auto over = [&](uint32_t below, uint32_t color) {
        h.clear(below);
        h.quad(0, 0, 8, 8, color);
        return h.drawn(4, 4);
    };
    h.state(168, 1 | 4); // red and blue
    CHECK(over(0x102030, 0xffa0b0c0u) == 0xa020c0);
    h.state(168, 0xf);
    h.state(27, 1); // ALPHABLENDENABLE; ONE and ONE
    h.state(19, 2);
    h.state(20, 2);
    CHECK(over(0x405060, 0xff103080u) == 0x5080e0);
    const uint32_t expected[] = {0x000020, 0x302000, 0x103060, 0x405080};
    for (uint32_t op = 2; op <= 5; ++op) { // subtract, the other way round, least, most
        h.state(171, op);
        CHECK(near(over(0x405060, 0xff103080u), expected[op - 2]));
    }
    h.state(171, 1);
    h.state(27, 0);
    h.state(23, 2); // ZFUNC: LESS
    h.clear(0);
    h.quad(0, 0, 8, 8, 0xffff0000u);
    h.quad(0, 0, 8, 8, 0xff00ff00u);
    CHECK(h.drawn(4, 4) == 0xff0000);
    h.state(47, 1);
    h.quad(0, 0, 8, 8, 0xff00ff00u);
    CHECK(h.drawn(4, 4) == 0x00ff00);
}

// The texture stages' third argument, operations and temporary register.
void testStages(Threads threads) {
    Harness h(threads);
    h.state(60, 0xff804020u); // TEXTUREFACTOR
    const auto gives = [&] {
        h.clear(0);
        h.quad(0, 0, 8, 8, 0xff408040u);
        return h.drawn(4, 4);
    };
    h.stage(2, 0); // ARG1 the diffuse colour, ARG2 and ARG0 the factor
    h.stage(3, 3);
    h.stage(26, 3);
    h.stage(1, 25); // MULTIPLYADD: ARG0 + ARG1 * ARG2
    CHECK(near(gives(), 0xa06028));
    h.stage(1, 26); // LERP: ARG0 * ARG1 + (1 - ARG0) * ARG2
    CHECK(near(gives(), 0x605024));
    // The factor to the register, then added to the diffuse colour, which stayed.
    h.stage(1, 3);
    h.stage(28, 5);
    h.stage(1, 7, 1); // ADD: CURRENT, TEMP
    h.stage(2, 1, 1);
    h.stage(3, 5, 1);
    CHECK(near(gives(), 0xc0c060));
    // A stage whose first argument is a texture that isn't set is left out,
    // and those after it.
    h.stage(28, 1);
    h.stage(2, 3); // the factor
    h.stage(1, 2);
    h.stage(1, 13, 1); // BLENDTEXTUREALPHA: a texture and the colour so far
    h.stage(2, 2, 1);
    h.stage(3, 1, 1);
    h.stage(1, 2, 2); // SELECTARG1: the diffuse colour
    h.stage(2, 0, 2);
    CHECK(near(gives(), 0x804020));
    const uint32_t white = h.texture(1, 1, 1, kA8R8G8B8, [&](uint32_t at, uint32_t) { h.cpu.write32(at, ~0u); });
    CHECK(h.on(kSetTexture, {1, white}) == 0);
    CHECK(near(gives(), 0x408040));
}

// Vertices blended between world matrices by their weights: places, and
// normals for the lights.
void testBlending(Threads threads) {
    Harness h(threads);
    const auto matrix = [&](uint32_t which, const std::vector<float> &rows) {
        std::vector<uint32_t> v;
        for (const float f : rows)
            v.push_back(bits(f));
        CHECK(h.on(kSetTransform, {which, h.words(v)}) == 0);
    };
    constexpr uint32_t kWorld = 256;
    matrix(kWorld, {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1});
    matrix(kWorld + 1, {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0.5f, 0, 0, 1}); // a quarter of the screen to the right
    matrix(kWorld + 2, {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0.5f, 0, 1}); // a quarter of it up
    matrix(kWorld + 3, {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1});
    h.state(7, 0);
    // A square not quite a sixteenth of the screen each way from its
    // middle, its vertices with these weights. Where its middle is drawn, in sixteenths
    // from the left and the top, -1 for nowhere.
    const auto where = [&](uint32_t blend, uint32_t fvf, const std::vector<float> &weights) {
        std::vector<uint32_t> v;
        for (const auto &[x, y] : {std::pair{-0.1f, 0.1f}, {0.1f, 0.1f}, {-0.1f, -0.1f}, {0.1f, -0.1f}}) {
            for (const float f : {x, y, 0.5f})
                v.push_back(bits(f));
            for (const float f : weights)
                v.push_back(bits(f));
            v.push_back(0xffffffffu);
        }
        h.state(151, blend); // VERTEXBLEND
        h.clear(0);
        CHECK(h.on(kSetVertexShader, {fvf | 0x40}) == 0);
        CHECK(h.on(kDrawPrimitiveUP, {5, 2, h.words(v), uint32_t(v.size())}) == 0);
        for (int row = 1; row < 16; ++row)
            for (int column = 1; column < 16; ++column)
                if (h.drawn(uint32_t(column) * kWidth / 16, uint32_t(row) * kHeight / 16))
                    return std::pair{column, row};
        return std::pair{-1, -1};
    };
    const std::pair middle{8, 8};
    CHECK(where(0, 0x6, {0.5f}) == middle); // XYZB1: weights without blending say nothing
    CHECK(where(1, 0x6, {1.0f}) == middle);
    CHECK((where(1, 0x6, {0.0f}) == std::pair{12, 8})); // what the weight leaves is the next matrix's
    CHECK((where(1, 0x6, {0.5f}) == std::pair{10, 8}));
    CHECK((where(2, 0x8, {0.0f, 0.5f}) == std::pair{10, 6}));       // XYZB2
    CHECK((where(3, 0xa, {0.0f, 0.5f, 0.5f}) == std::pair{10, 6})); // XYZB3
    CHECK((where(3, 0xa, {0.0f, 0.0f, 0.0f}) == middle));
    // A light straight ahead on a normal turned halfway from facing it.
    matrix(kWorld + 1, {1, 0, 0, 0, 0, 0, 1, 0, 0, -1, 0, 0, 0, 0, 0, 1});
    std::vector<uint32_t> light(26, 0);
    light[0] = 3; // directional
    light[1] = light[2] = light[3] = bits(1);
    light[18] = bits(1);
    CHECK(h.on(kSetLight, {0, h.words(light)}) == 0 && h.on(kLightEnable, {0, 1}) == 0);
    std::vector<uint32_t> material(17, 0);
    material[0] = material[1] = material[2] = material[3] = bits(1);
    CHECK(h.on(kSetMaterial, {h.words(material)}) == 0);
    h.state(137, 1);
    h.state(145, 0); // DIFFUSEMATERIALSOURCE: the material's
    h.state(143, 1); // NORMALIZENORMALS
    h.state(151, 1);
    const auto lit = [&](float weight) {
        std::vector<uint32_t> v;
        for (const auto &[x, y] : {std::pair{-1.0f, 1.0f}, {1.0f, 1.0f}, {-1.0f, -1.0f}, {1.0f, -1.0f}})
            for (const float f : {x, y, 0.5f, weight, 0.0f, 0.0f, -1.0f})
                v.push_back(bits(f));
        h.clear(0x0000ff);
        CHECK(h.on(kSetVertexShader, {0x6 | 0x10}) == 0); // XYZB1, NORMAL
        CHECK(h.on(kDrawPrimitiveUP, {5, 2, h.words(v), 28}) == 0);
        return h.drawn(kWidth / 2, kHeight / 2 + 20);
    };
    CHECK(near(lit(1), 0xffffff));
    CHECK(near(lit(0.5f), 0xb4b4b4)); // 45 degrees
}

// Points of a size, sprites, and sizes by distance.
void testPoints(Threads threads) {
    Harness h(threads);
    const auto point = [&](uint32_t fvf, const std::vector<uint32_t> &vertex) {
        h.clear(0);
        CHECK(h.on(kSetVertexShader, {fvf}) == 0);
        CHECK(h.on(kDrawPrimitiveUP, {1, 1, h.words(vertex), uint32_t(vertex.size()) * 4}) == 0);
        uint32_t across = 0;
        for (uint32_t x = 0; x < 200; ++x)
            across += h.drawn(x, 100) != 0;
        return across;
    };
    const std::vector<uint32_t> plain{bits(100), bits(100), bits(0.5f), bits(1), 0xffffffffu};
    CHECK(point(0x44, plain) == 1);
    h.state(154, bits(10)); // POINTSIZE
    CHECK(point(0x44, plain) == 10);
    CHECK(point(0x64, {bits(100), bits(100), bits(0.5f), bits(1), bits(6), 0xffffffffu}) == 6); // PSIZE
    h.state(166, bits(8));                                                                      // POINTSIZE_MAX
    CHECK(point(0x44, plain) == 8);
    h.state(166, bits(64));

    // A sprite's texture across it, left half red and right half blue.
    const uint32_t t = h.texture(2, 1, 1, kX8R8G8B8, [&](uint32_t at, uint32_t) {
        h.cpu.write32(at, 0xff0000);
        h.cpu.write32(at + 4, 0x0000ff);
    });
    h.stage(1, 2);
    CHECK(h.on(kSetTexture, {0, t}) == 0);
    h.state(156, 1);
    CHECK(point(0x44, plain) == 10);
    CHECK(h.drawn(97, 100) == 0xff0000 && h.drawn(103, 100) == 0x0000ff);
    h.state(156, 0);
    h.stage(1, 3);

    // Scaled: 480 * size * sqrt(1 / (4 * distance squared)), 0.5 away, in the middle of the screen.
    h.state(157, 1);
    h.state(154, bits(0.05f));
    h.state(158, bits(0));
    h.state(160, bits(4));
    const std::vector<uint32_t> middle{bits(0), bits(0), bits(0.5f), 0xffffffffu};
    point(0x42, middle);
    uint32_t across = 0;
    for (uint32_t x = 300; x < 340; ++x)
        across += h.drawn(x, 240) != 0;
    CHECK(across == 24);
}

void testTargets(Threads threads) {
    Harness h(threads);
    const uint32_t t = h.made(kCreateTexture, {64, 64, 1, 1, kX8R8G8B8, 0});
    CHECK(h.call(t, 15, {0, h.out}) == 0);
    const uint32_t surface = h.cpu.read32(h.out);
    const uint32_t back = h.made(kGetBackBuffer, {0, 0});
    const uint32_t depth = h.made(kGetDepthStencilSurface, {});
    const uint32_t small = h.made(kCreateDepthStencilSurface, {32, 32, kD16, 0});
    CHECK(h.on(kSetRenderTarget, {surface, small}) == kInvalidCall);
    const uint32_t view = h.block(24);
    for (int round = 0; round < 2; ++round) { // drawn into again: the texture follows
        CHECK(h.on(kSetRenderTarget, {surface, 0}) == 0);
        CHECK(h.on(kGetViewport, {view}) == 0 && h.cpu.read32(view + 8) == 64);
        CHECK(h.on(kSetViewport, {h.words({0, 0, 65, 64, 0, bits(1)})}) == kInvalidCall);
        CHECK(h.on(kClear, {0, 0, 1, 0x101010, bits(1), 0}) == 0);
        const uint32_t color = round ? 0xffffff00u : 0xff00ffffu;
        h.quad(8, 8, 56, 56, color);
        CHECK(h.on(kSetRenderTarget, {back, depth}) == 0);
        h.clear(0);
        h.stage(1, 2);
        CHECK(h.on(kSetTexture, {0, t}) == 0);
        h.quad(-0.5f, -0.5f, 63.5f, 63.5f, 0xffffffffu);
        CHECK(h.drawn(32, 32) == (color & 0xffffff) && h.drawn(2, 2) == 0x101010 && h.drawn(70, 32) == 0);
        CHECK(h.on(kSetTexture, {0, 0}) == 0);
        h.stage(1, 3);
    }
    CHECK(h.on(kSetRenderTarget, {0, 0}) == 0); // the same target without a depth buffer
    CHECK(h.on(kGetDepthStencilSurface, {h.out}) != 0);

    // CopyRects onto what's been drawn, and UpdateTexture.
    const uint32_t image = h.made(kCreateImageSurface, {16, 16, kX8R8G8B8});
    CHECK(h.call(image, 9, {h.out, 0, 0}) == 0);
    h.cpu.write32(h.cpu.read32(h.out + 4) + 2 * h.cpu.read32(h.out) + 4 * 3, 0xabcdef);
    CHECK(h.call(image, 10, {}) == 0);
    CHECK(h.on(kCopyRects, {image, h.words({3, 2, 5, 5}), 1, back, h.words({32, 32})}) == 0);
    CHECK(h.drawn(32, 32) == 0xabcdef && h.drawn(33, 32) == 0 && h.drawn(31, 32) == 0xffff00);
    CHECK(h.on(kCopyRects, {image, h.words({3, 2, 17, 5}), 1, back, 0}) == kInvalidCall);
    const uint32_t from = h.made(kCreateTexture, {4, 4, 0, 0, kX8R8G8B8, 2});
    const uint32_t to = h.made(kCreateTexture, {2, 2, 0, 0, kX8R8G8B8, 0});
    CHECK(h.call(from, 16, {1, h.out, 0, 0}) == 0);
    h.cpu.write32(h.cpu.read32(h.out + 4), 0x00fedcba);
    CHECK(h.call(from, 17, {1}) == 0);
    CHECK(h.on(kUpdateTexture, {from, to}) == 0);
    CHECK(h.call(to, 16, {0, h.out, 0, 0}) == 0);
    CHECK(h.cpu.read32(h.cpu.read32(h.out + 4)) == 0x00fedcba);
}

void testStates(Threads threads) {
    Harness h(threads);
    const auto state = [&](uint32_t which) {
        CHECK(h.on(kGetRenderState, {which, h.out}) == 0);
        return h.cpu.read32(h.out);
    };
    // What's recorded isn't set.
    h.state(60, 1);
    CHECK(h.on(kBeginStateBlock, {}) == 0);
    h.state(60, 2);
    CHECK(h.on(kSetVertexShader, {0x42}) == 0);
    CHECK(h.on(kEndStateBlock, {h.out}) == 0);
    const uint32_t recorded = h.cpu.read32(h.out);
    CHECK(state(60) == 1);
    CHECK(h.on(kApplyStateBlock, {recorded}) == 0);
    CHECK(state(60) == 2 && h.on(kGetVertexShader, {h.out}) == 0 && h.cpu.read32(h.out) == 0x42);
    h.state(60, 3);
    CHECK(h.on(kCaptureStateBlock, {recorded}) == 0);
    h.state(60, 4);
    CHECK(h.on(kApplyStateBlock, {recorded}) == 0);
    CHECK(state(60) == 3);
    // A stage's alike; ADDRESS (12) sets both of its two.
    const auto stage = [&](uint32_t of, uint32_t which) {
        CHECK(h.on(kGetTextureStageState, {of, which, h.out}) == 0);
        return h.cpu.read32(h.out);
    };
    h.stage(24, 1, 7);
    CHECK(h.on(kBeginStateBlock, {}) == 0);
    h.stage(24, 2, 7);
    CHECK(h.on(kEndStateBlock, {h.out}) == 0);
    const uint32_t stages = h.cpu.read32(h.out);
    CHECK(stage(7, 24) == 1 && stage(6, 24) == 0);
    CHECK(h.on(kApplyStateBlock, {stages}) == 0 && stage(7, 24) == 2);
    h.stage(13, 1, 1);
    h.stage(12, 3, 1);
    CHECK(stage(1, 13) == 3 && stage(1, 14) == 3);
    // The pixels' states (TEXTUREFACTOR), and the vertices' (AMBIENT).
    for (const uint32_t type : {1u, 2u, 3u}) {
        h.state(60, 5);
        h.state(139, 5);
        const uint32_t block = h.made(kCreateStateBlock, {type});
        h.state(60, 6);
        h.state(139, 6);
        CHECK(h.on(kApplyStateBlock, {block}) == 0);
        CHECK(state(60) == (type != 3 ? 5u : 6u) && state(139) == (type != 2 ? 5u : 6u));
    }
    CHECK(h.on(kApplyStateBlock, {999}) == kInvalidCall);
    // A light switched on without being set: white, straight ahead.
    const uint32_t light = h.block(104);
    CHECK(h.on(kGetLight, {0, light}) == kInvalidCall);
    CHECK(h.on(kLightEnable, {0, 1}) == 0 && h.on(kGetLight, {0, light}) == 0);
    CHECK(h.cpu.read32(light) == 3 && h.cpu.read32(light + 4) == bits(1) && h.cpu.read32(light + 72) == bits(1));
    // The world matrix is Direct3D 8's 256.
    std::vector<uint32_t> aside(16, 0);
    for (const size_t i : {0, 5, 10, 15})
        aside[i] = bits(1);
    aside[12] = bits(1);
    CHECK(h.on(kSetTransform, {256, h.words(aside)}) == 0);
    std::vector<uint32_t> v;
    for (const auto &[x, y] : {std::pair{-1.0f, 1.0f}, {1.0f, 1.0f}, {-1.0f, -1.0f}, {1.0f, -1.0f}})
        for (const uint32_t w : {bits(x), bits(y), bits(0.5f), 0xffffffffu})
            v.push_back(w);
    h.state(7, 0);
    h.clear(0);
    CHECK(h.on(kSetVertexShader, {0x42}) == 0 && h.on(kDrawPrimitiveUP, {5, 2, h.words(v), 16}) == 0);
    CHECK(h.drawn(100, 100) == 0 && h.drawn(500, 100) == 0xffffff);
}

// Shaders' tokens (d3d8types.h).
enum Registers : uint32_t {
    kTemp = 0,
    kInput = 1,
    kConst = 2,
    kAddress = 3,
    kRasterizer = 4,
    kColor = 5,
    kCoordinates = 6
};
constexpr uint32_t kAsIs = 0xe4;
constexpr uint32_t kX = 0x00; // swizzles giving one component four times
constexpr uint32_t kW = 0xff;
constexpr uint32_t kRelative = 0x2000;
constexpr uint32_t kNegated = 0x01000000;
constexpr uint32_t kFunctionEnd = 0x0000ffff;
constexpr uint32_t kDeclarationEnd = 0xffffffffu;

constexpr uint32_t to(Registers file, uint32_t index, uint32_t mask = 0xf) {
    return 0x80000000u | file << 28 | mask << 16 | index;
}
constexpr uint32_t of(Registers file, uint32_t index, uint32_t swizzle = kAsIs, uint32_t more = 0) {
    return 0x80000000u | file << 28 | swizzle << 16 | index | more;
}
// A D3DVSD_REG token.
constexpr uint32_t part(uint32_t reg, uint32_t type) {
    return 0x40000000u | type << 16 | reg;
}
std::vector<uint32_t> joined(std::vector<uint32_t> a, const std::vector<uint32_t> &b) {
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

using Four = std::vector<float>;

struct ShaderHarness : Harness {
    using Harness::Harness;
    uint32_t vertexShader(const std::vector<uint32_t> &declaration, const std::vector<uint32_t> &code) {
        const uint32_t d = words(joined(declaration, {kDeclarationEnd}));
        const uint32_t f = words(joined(joined({0xfffe0101u}, code), {kFunctionEnd}));
        CHECK(on(kCreateVertexShader, {d, f, out, 0}) == 0);
        return cpu.read32(out);
    }
    void constant(uint32_t index, const Four &v, Method set = kSetVertexShaderConstant) {
        CHECK(on(set, {index, words({bits(v[0]), bits(v[1]), bits(v[2]), bits(v[3])}), 1}) == 0);
    }
    // Sets a pixel shader of version 1.`minor`.
    uint32_t pixelShader(uint32_t minor, const std::vector<uint32_t> &code) {
        const uint32_t f = words(joined(joined({0xffff0100u | minor}, code), {kFunctionEnd}));
        CHECK(on(kCreatePixelShader, {f, out}) == 0);
        const uint32_t shader = cpu.read32(out);
        CHECK(shader && on(kSetPixelShader, {shader}) == 0);
        return shader;
    }
    // What such a shader draws, with the same sets of texture coordinates all over.
    uint32_t shaded(uint32_t minor, const std::vector<uint32_t> &code, const std::vector<Four> &sets = {}) {
        const uint32_t shader = pixelShader(minor, code);
        std::vector<uint32_t> rest;
        uint32_t fvf = 0x2 | uint32_t(sets.size()) << 8;
        for (uint32_t i = 0; i < sets.size(); ++i) {
            fvf |= 2u << (16 + 2 * i); // of four
            for (const float v : sets[i])
                rest.push_back(bits(v));
        }
        CHECK(on(kSetVertexShader, {fvf}) == 0);
        cover(rest);
        CHECK(on(kDeletePixelShader, {shader}) == 0);
        return drawn(320, 240);
    }
    float reach = 0.1f; // how much of the viewport cover fills, about its middle
    // A strip, each vertex its position and `rest`.
    void cover(const std::vector<uint32_t> &rest = {}) {
        std::vector<uint32_t> v;
        for (const auto &[x, y] : {std::pair{-1.0f, 1.0f}, {1.0f, 1.0f}, {-1.0f, -1.0f}, {1.0f, -1.0f}}) {
            for (const float p : {x * reach, y * reach, 0.5f})
                v.push_back(bits(p));
            v.insert(v.end(), rest.begin(), rest.end());
        }
        clear(0);
        const uint32_t at = words(v);
        CHECK(on(kDrawPrimitiveUP, {5, 2, at, uint32_t(v.size())}) == 0);
        process.memory().free(at);
    }
};

const std::vector<uint32_t> kPlace{1, to(kRasterizer, 0), of(kInput, 0)}; // mov oPos, v0

// What each instruction makes of its registers, by the colour drawn.
void testInstructions(Threads threads) {
    struct Case {
        const char *name;
        uint32_t op;
        uint32_t sources;
        std::vector<Four> from; // c0 on
        Four result;
    };
    const Four a{1, -2, 3, 0.5f};
    const Four b{2, 3, -1, 4};
    const std::vector<Four> rows{b, {1, 0, 0, 1}, {0, 1, 0, 2}, {0, 0, 1, 3}, {1, 1, 1, 1}};
    const std::vector<Case> cases{
        {"mov", 1, 1, {a}, a},
        {"add", 2, 2, {a, b}, {3, 1, 2, 4.5f}},
        {"sub", 3, 2, {a, b}, {-1, -5, 4, -3.5f}},
        {"mad", 4, 3, {a, b, {1, 2, 3, 4}}, {3, -4, 0, 6}},
        {"mul", 5, 2, {a, b}, {2, -6, -3, 2}},
        {"rcp", 6, 1, {{4, 1, 1, 1}}, {0.25f, 0.25f, 0.25f, 0.25f}},
        {"rsq", 7, 1, {{-0.25f, 1, 1, 1}}, {2, 2, 2, 2}},
        {"dp3", 8, 2, {a, b}, {-7, -7, -7, -7}},
        {"dp4", 9, 2, {a, b}, {-5, -5, -5, -5}},
        {"min", 10, 2, {a, b}, {1, -2, -1, 0.5f}},
        {"max", 11, 2, {a, b}, {2, 3, 3, 4}},
        {"slt", 12, 2, {a, {1, 3, -1, 4}}, {0, 1, 0, 1}},
        {"sge", 13, 2, {a, {1, 3, -1, 4}}, {1, 0, 1, 0}},
        {"exp", 14, 1, {{2.5f, 0, 0, 0}}, {5.657f, 5.657f, 5.657f, 5.657f}},
        {"log", 15, 1, {{-32, 0, 0, 0}}, {5, 5, 5, 5}},
        {"lit", 16, 1, {{0.5f, 2, 0, 2}}, {1, 0.5f, 4, 1}},
        {"lit away from the light", 16, 1, {{-0.5f, 2, 0, 2}}, {1, 0, 0, 1}},
        {"dst", 17, 2, {a, b}, {1, -6, 3, 4}},
        {"frc", 19, 1, {{1.25f, -0.25f, 3, 0.5f}}, {0.25f, 0.75f, 0, 0.5f}},
        {"m4x4", 20, 2, rows, {1 + 0.5f, -2 + 1.0f, 3 + 1.5f, 2.5f}},
        {"m4x3", 21, 2, rows, {1.5f, -1, 4.5f, 0}},
        {"m3x4", 22, 2, rows, {1, -2, 3, 2}},
        {"m3x3", 23, 2, rows, {1, -2, 3, 0}},
        {"m3x2", 24, 2, rows, {1, -2, 0, 0}},
        {"expp", 78, 1, {{-1.25f, 0, 0, 0}}, {0.25f, 0.75f, 0.4204f, 1}},
        {"logp", 79, 1, {{8, 0, 0, 0}}, {3, 3, 3, 3}},
    };
    ShaderHarness h(threads);
    h.constant(90, {1 / 16.0f, 1 / 16.0f, 1 / 16.0f, 1 / 16.0f});
    h.constant(91, {0.5f, 0.5f, 0.5f, 0.5f});
    for (const Case &t : cases) {
        for (uint32_t i = 0; i < t.from.size(); ++i)
            h.constant(i, t.from[i]);
        const bool matrix = t.from.size() > 3;
        // -8 to 8 as black to white: x, y and z, then w.
        for (const uint32_t swizzle : {kAsIs, kW}) {
            std::vector<uint32_t> code = joined(kPlace, {t.op, to(kTemp, 0)});
            if (matrix) // a from c4's place, so the rows are c1 to c4
                code.push_back(of(kTemp, 1));
            else
                for (uint32_t i = 0; i < t.sources; ++i)
                    code.push_back(of(kConst, i));
            if (matrix) {
                h.constant(80, a);
                code.push_back(of(kConst, 1));
                code = joined({1, to(kTemp, 1), of(kConst, 80)}, code);
            }
            code = joined(code, {4, to(kColor, 0), of(kTemp, 0, swizzle), of(kConst, 90), of(kConst, 91)});
            const uint32_t shader = h.vertexShader({0x20000000u, part(0, 2)}, code);
            CHECK(h.on(kSetVertexShader, {shader}) == 0);
            h.cover();
            uint32_t expected = 0;
            for (size_t i = 0; i < 3; ++i)
                expected = expected << 8 | uint32_t((t.result[swizzle == kW ? 3 : i] / 16 + 0.5f) * 255 + 0.5f);
            if (!near(h.drawn(320, 240), expected))
                std::printf("%s: %06x, not %06x\n", t.name, h.drawn(320, 240), expected);
            CHECK(near(h.drawn(320, 240), expected));
            CHECK(h.on(kDeleteVertexShader, {shader}) == 0);
        }
    }
}

// What goes into a vertex shader and comes out of it.
void testVertexShaders(Threads threads) {
    ShaderHarness h(threads);
    const std::vector<uint32_t> position{0x20000000u, part(0, 2)};
    const auto coloured = [&](uint32_t type, const std::vector<uint32_t> &rest, float scale = 1) {
        h.constant(0, {scale, scale, scale, scale});
        const uint32_t shader = h.vertexShader(joined(position, {part(5, type)}),
                                               joined(kPlace, {5, to(kColor, 0), of(kInput, 5), of(kConst, 0)}));
        CHECK(h.on(kSetVertexShader, {shader}) == 0);
        h.cover(rest);
        return h.drawn(320, 240);
    };
    CHECK(near(coloured(2, {bits(0.2f), bits(0.4f), bits(0.6f)}), 0x336699));   // FLOAT3
    CHECK(near(coloured(1, {bits(0.2f), bits(0.4f)}), 0x336600));               // FLOAT2
    CHECK(near(coloured(4, {0xff336699u}), 0x336699));                          // D3DCOLOR: red first
    CHECK(near(coloured(5, {0xff996633u}, 1 / 255.0f), 0x336699));              // UBYTE4: in memory's order
    CHECK(near(coloured(6, {0x01000080u}, 1 / 512.0f), 0x408000));              // SHORT2
    CHECK(near(coloured(7, {0x01000080u, 0x00000180u}, 1 / 512.0f), 0x4080c0)); // SHORT4

    // A register the declaration hasn't got: 0, 0, 0, 1.
    const auto drawnBy = [&](const std::vector<uint32_t> &declaration, const std::vector<uint32_t> &code) {
        const uint32_t shader = h.vertexShader(declaration, joined(kPlace, code));
        CHECK(h.on(kSetVertexShader, {shader}) == 0);
        h.cover();
        return h.drawn(320, 240);
    };
    CHECK(drawnBy(position, {1, to(kColor, 0), of(kInput, 3)}) == 0);
    CHECK(drawnBy(position, {1, to(kColor, 0), of(kInput, 3, kW)}) == 0xffffff);
    // Only the components a mask names, each from its place in a swizzle, negated.
    h.constant(0, {-0.2f, -0.4f, -0.6f, 0});
    CHECK(near(
        drawnBy(position, {1, to(kColor, 0), of(kConst, 0, kW), 1, to(kColor, 0, 5), of(kConst, 0, 0x06, kNegated)}),
        0x990033));

    // Constants by the address register, rounded down; none past the end.
    h.constant(10, {1, 0, 0, 0});
    h.constant(11, {0, 1, 0, 0});
    h.constant(12, {0, 0, 1, 0});
    const std::vector<uint32_t> byAddress{1, to(kAddress, 0, 1), of(kConst, 0, kX),
                                          1, to(kColor, 0),      of(kConst, 10, kAsIs, kRelative)};
    for (const auto &[address, color] :
         {std::pair{0.0f, 0xff0000u}, {1.9f, 0x00ff00u}, {2.0f, 0x0000ffu}, {1000.0f, 0u}, {-11.0f, 0u}}) {
        h.constant(0, {address, 0, 0, 0});
        CHECK(drawnBy(position, byAddress) == color);
    }

    // Constants a declaration brings (D3DVSD_CONST), and a function's own,
    // are set with the shader, over those there.
    const std::vector<uint32_t> declared =
        joined(position, {0x80000000u | 1 << 25 | 20, bits(0), bits(1), bits(1), bits(1)});
    CHECK(drawnBy(declared, {1, to(kColor, 0), of(kConst, 20)}) == 0x00ffff);
    CHECK(drawnBy(position, {0x51, to(kConst, 20), bits(1), bits(1), bits(0), bits(1), 1, to(kColor, 0),
                             of(kConst, 20)}) == 0xffff00);
    CHECK(h.on(kGetVertexShaderConstant, {19, h.params, 2}) == 0);
    CHECK(h.cpu.read32(h.params) == 0 && h.cpu.read32(h.params + 16) == bits(1) && h.cpu.read32(h.params + 24) == 0);
    CHECK(h.on(kSetVertexShaderConstant, {95, h.params, 2}) == kInvalidCall);

    // Specular and fog: half way to the fog's blue, half red.
    h.state(29, 1); // SPECULARENABLE
    h.state(28, 1); // FOGENABLE
    h.state(34, 0x0000ff);
    h.constant(0, {0.5f, 0.5f, 0.5f, 0.5f});
    h.constant(1, {0, 0, 0, 1});
    h.constant(2, {1, 0, 0, 0});
    CHECK(near(drawnBy(position, {1, to(kColor, 0), of(kConst, 1), 1, to(kColor, 1), of(kConst, 2), 1,
                                  to(kRasterizer, 1), of(kConst, 0)}),
               0x800080));
    h.state(29, 0);
    h.state(28, 0);

    // Points of the size it gives.
    const uint32_t points = h.vertexShader(
        position, joined(kPlace, {1, to(kColor, 0), of(kInput, 1, kW), 1, to(kRasterizer, 2), of(kConst, 3)}));
    h.constant(3, {6, 0, 0, 0});
    CHECK(h.on(kSetVertexShader, {points}) == 0);
    h.clear(0);
    CHECK(h.on(kDrawPrimitiveUP, {1, 1, h.words({bits(0), bits(0), bits(0.5f)}), 12}) == 0);
    uint32_t across = 0;
    for (uint32_t x = 300; x < 340; ++x)
        across += h.drawn(x, 240) != 0;
    CHECK(across == 6);

    // Texture coordinates, whatever set the stage has; divided by the last when PROJECTED.
    const uint32_t t = h.texture(2, 1, 1, kX8R8G8B8, [&](uint32_t at, uint32_t) {
        h.cpu.write32(at, 0xff0000);
        h.cpu.write32(at + 4, 0x0000ff);
    });
    CHECK(h.on(kSetTexture, {0, t}) == 0);
    h.stage(1, 2);
    h.stage(11, 1);
    h.constant(0, {0.5f, 0, 0, 4});
    const std::vector<uint32_t> coordinates{1, to(kCoordinates, 0), of(kConst, 0)};
    CHECK(drawnBy(position, coordinates) == 0x0000ff);
    h.stage(24, 0x100);
    CHECK(drawnBy(position, coordinates) == 0xff0000);
}

// What a shader's calls answer, and what's refused.
void testShaderObjects(Threads threads) {
    ShaderHarness h(threads);
    const std::vector<uint32_t> declaration{0x20000000u, part(0, 2), kDeclarationEnd};
    const uint32_t d = h.words(declaration);
    const auto create = [&](const std::vector<uint32_t> &code) {
        return h.on(kCreateVertexShader, {d, h.words(code), h.out, 0});
    };
    // The comment holds what would be the end.
    const std::vector<uint32_t> function{0xfffe0100u,        0x0001fffeu,   kFunctionEnd, 1,
                                         to(kRasterizer, 0), of(kInput, 0), kFunctionEnd};
    CHECK(create(function) == 0);
    const uint32_t shader = h.cpu.read32(h.out);
    CHECK((shader & 1) == 1);
    const uint32_t size = h.block(4);
    const uint32_t data = h.block(64);
    CHECK(h.on(kGetVertexShaderFunction, {shader, 0, size}) == 0 && h.cpu.read32(size) == function.size() * 4);
    CHECK(h.on(kGetVertexShaderFunction, {shader, data, size}) == 0);
    for (uint32_t i = 0; i < function.size(); ++i)
        CHECK(h.cpu.read32(data + 4 * i) == function[i]);
    h.cpu.write32(size, 4);
    CHECK(h.on(kGetVertexShaderDeclaration, {shader, data, size}) == 0x88760867u && h.cpu.read32(size) == 12);

    const std::vector<std::vector<uint32_t>> refused{
        {0xfffe0200u, kFunctionEnd}, // a version there isn't
        {0xffff0101u, kFunctionEnd}, // a pixel shader
        {0xfffe0101u, 18, to(kTemp, 0), of(kInput, 0), of(kInput, 0), of(kInput, 0), kFunctionEnd}, // lrp
        {0xfffe0101u, 1, to(kTemp, 12), of(kInput, 0), kFunctionEnd},                  // registers past the last
        {0xfffe0101u, 1, to(kTemp, 0), of(kInput, 16), kFunctionEnd},                  //
        {0xfffe0101u, 1, to(kTemp, 0), of(kConst, 96), kFunctionEnd},                  //
        {0xfffe0101u, 20, to(kTemp, 0), of(kInput, 0), of(kConst, 93), kFunctionEnd},  //
        {0xfffe0101u, 1, to(kConst, 0), of(kInput, 0), kFunctionEnd},                  // constants aren't written
        {0xfffe0101u, 2, to(kAddress, 0), of(kInput, 0), of(kInput, 0), kFunctionEnd}, // nor the address but by mov
    };
    for (const std::vector<uint32_t> &code : refused)
        CHECK(create(code) == kInvalidCall && h.cpu.read32(h.out) == 0);

    // Constants recorded in a state block, and those of the vertices' states.
    const auto x = [&] {
        CHECK(h.on(kGetVertexShaderConstant, {7, data, 1}) == 0);
        return h.cpu.read32(data);
    };
    h.constant(7, {1, 0, 0, 0});
    CHECK(h.on(kBeginStateBlock, {}) == 0);
    h.constant(7, {2, 0, 0, 0});
    CHECK(h.on(kSetVertexShader, {shader}) == 0);
    CHECK(h.on(kEndStateBlock, {h.out}) == 0);
    const uint32_t recorded = h.cpu.read32(h.out);
    CHECK(x() == bits(1) && h.on(kGetVertexShader, {h.out}) == 0 && h.cpu.read32(h.out) == 0);
    CHECK(h.on(kApplyStateBlock, {recorded}) == 0 && x() == bits(2));
    CHECK(h.on(kGetVertexShader, {h.out}) == 0 && h.cpu.read32(h.out) == shader);
    h.constant(7, {3, 0, 0, 0});
    CHECK(h.on(kCaptureStateBlock, {recorded}) == 0);
    h.constant(7, {4, 0, 0, 0});
    CHECK(h.on(kApplyStateBlock, {recorded}) == 0 && x() == bits(3));
    for (const uint32_t type : {1u, 2u, 3u}) {
        h.constant(7, {5, 0, 0, 0});
        const uint32_t block = h.made(kCreateStateBlock, {type});
        h.constant(7, {6, 0, 0, 0});
        CHECK(h.on(kApplyStateBlock, {block}) == 0 && x() == bits(type != 2 ? 5 : 6));
    }
    CHECK(h.on(kDeleteVertexShader, {shader}) == 0 && h.on(kSetVertexShader, {shader}) == kInvalidCall);
}

constexpr Registers kTexture = kAddress; // to pixel shaders
constexpr uint32_t kBlue = 0xaa;
constexpr uint32_t kPhase = 0xfffd;
constexpr uint32_t kPaired = 0x40000000u;

// What a pixel shader's arithmetic makes of its registers.
void testPixelArithmetic(Threads threads) {
    struct Case {
        const char *name;
        uint32_t minor;
        std::vector<uint32_t> code; // to r0
        Four result;
    };
    // c0 to c2 and c5; c6 is all halves.
    const Four a{0.5f, -0.25f, 1, 0.75f};
    const Four b{-0.5f, 0.5f, 0.25f, 1};
    const Four c{0.25f, 0, -1, 0.5f};
    const uint32_t r0 = to(kTemp, 0);
    const uint32_t c0 = of(kConst, 0);
    const uint32_t c1 = of(kConst, 1);
    const uint32_t c2 = of(kConst, 2);
    const auto modified = [](uint32_t modifier) { return of(kConst, 0, kAsIs, modifier << 24); };
    const std::vector<Case> cases{
        {"mov", 1, {1, r0, c0}, a},
        {"add", 1, {2, r0, c0, c1}, {0, 0.25f, 1.25f, 1.75f}},
        {"sub", 1, {3, r0, c0, c1}, {1, -0.75f, 0.75f, -0.25f}},
        {"mad", 1, {4, r0, c0, c1, c2}, {0, -0.125f, -0.75f, 1.25f}},
        {"mul", 1, {5, r0, c0, c1}, {-0.25f, -0.125f, 0.25f, 0.75f}},
        {"dp3", 1, {8, r0, c0, c1}, {-0.125f, -0.125f, -0.125f, -0.125f}},
        {"dp4", 2, {9, r0, c0, c1}, {0.625f, 0.625f, 0.625f, 0.625f}},
        {"lrp", 1, {18, r0, c0, c1, c2}, {-0.125f, -0.125f, 0.25f, 0.875f}},
        {"cnd", 1, {1, r0, c0, 80, r0, of(kTemp, 0, kW), c1, c2}, b},
        {"cnd by channel", 4, {80, r0, c0, c1, c2}, {0.25f, 0, 0.25f, 1}},
        {"cmp", 2, {88, r0, c0, c1, c2}, {-0.5f, 0, 0.25f, 1}},
        {"negated", 1, {1, r0, modified(1)}, {-0.5f, 0.25f, -1, -0.75f}},
        {"bias", 1, {1, r0, modified(2)}, {0, -0.75f, 0.5f, 0.25f}},
        {"-bias", 1, {1, r0, modified(3)}, {0, 0.75f, -0.5f, -0.25f}},
        {"bx2", 1, {1, r0, modified(4)}, {0, -1.5f, 1, 0.5f}},
        {"-bx2", 1, {1, r0, modified(5)}, {0, 1.5f, -1, -0.5f}},
        {"invert", 1, {1, r0, modified(6)}, {0.5f, 1.25f, 0, 0.25f}},
        {"x2", 4, {1, r0, modified(7)}, {1, -0.5f, 2, 1.5f}},
        {"-x2", 4, {1, r0, modified(8)}, {-1, 0.5f, -2, -1.5f}},
        {"_x2", 1, {1, r0 | 1 << 24, c0}, {1, -0.5f, 2, 1.5f}},
        {"_d2", 1, {1, r0 | 15 << 24, c0}, {0.25f, -0.125f, 0.5f, 0.375f}},
        {"_x2_sat", 1, {1, r0 | 1 << 24 | 1 << 20, c0}, {1, 0, 1, 1}},
        {"constants from -1 to 1", 1, {1, r0, of(kConst, 5)}, {1, -1, 1, -1}},
        // Each of a pair reads what was there before both.
        {"paired",
         1,
         {1, r0, c0, 1, to(kTemp, 0, 7), c1, 1 | kPaired, to(kTemp, 0, 8), of(kTemp, 0, kBlue)},
         {-0.5f, 0.5f, 0.25f, 1}},
        {"a constant of its own",
         1,
         {0x51, to(kConst, 0), bits(1), bits(0), bits(0.5f), bits(0), 1, r0, c0},
         {1, 0, 0.5f, 0}},
    };
    ShaderHarness h(threads);
    for (const Case &t : cases)
        for (const uint32_t swizzle : {kAsIs, kW}) {
            uint32_t i = 0;
            for (const Four &v : {a, b, c})
                h.constant(i++, v, kSetPixelShaderConstant);
            h.constant(5, {3, -3, 1.5f, -1.5f}, kSetPixelShaderConstant);
            h.constant(6, {0.5f, 0.5f, 0.5f, 0.5f}, kSetPixelShaderConstant);
            // -2 to 2 as black to white: r0 / 4 + 0.5.
            const std::vector<uint32_t> shown{5,  r0 | 15 << 24, of(kTemp, 0, swizzle), of(kConst, 6), 2,
                                              r0, of(kTemp, 0),  of(kConst, 6)};
            uint32_t expected = 0;
            for (size_t k = 0; k < 3; ++k)
                expected = expected << 8 | uint32_t((t.result[swizzle == kW ? 3 : k] / 4 + 0.5f) * 255 + 0.5f);
            const uint32_t drawn = h.shaded(t.minor, joined(t.code, shown));
            if (!near(drawn, expected))
                std::printf("%s: %06x, not %06x\n", t.name, drawn, expected);
            CHECK(near(drawn, expected));
        }
}

// What each texture instruction samples: a texture whose texels say where they are.
void testPixelTextures(Threads threads) {
    ShaderHarness h(threads);
    const auto one = [&](uint32_t format, uint32_t texel) {
        return h.texture(1, 1, 1, format, [&](uint32_t at, uint32_t) { h.cpu.write32(at, texel); });
    };
    const uint32_t color = one(kA8R8G8B8, 0x804080c0u); // red 1/4, green 1/2, blue 3/4, alpha 1/2
    const uint32_t map = h.texture(16, 16, 1, kX8R8G8B8, [&](uint32_t at, uint32_t pitch) {
        for (uint32_t y = 0; y < 16; ++y)
            for (uint32_t x = 0; x < 16; ++x)
                h.cpu.write32(at + y * pitch + 4 * x, x << 20 | y << 12 | 0x80);
    });
    CHECK(h.on(kSetTexture, {0, color}) == 0);
    for (uint32_t st = 1; st < 6; ++st)
        CHECK(h.on(kSetTexture, {st, map}) == 0);
    const std::vector<uint32_t> tex0{66, to(kTexture, 0)};
    const auto t = [](uint32_t i) { return to(kTexture, i); };
    const auto from = [](uint32_t i) { return of(kTexture, i); };
    const auto shown = [](uint32_t i) { return std::vector<uint32_t>{1, to(kTemp, 0), of(kTexture, i)}; };
    const Four none{0, 0, 0, 1};
    // By the instructions after `tex t0`, and the register shown.
    const auto by = [&](uint32_t minor, const std::vector<uint32_t> &code, uint32_t result,
                        const std::vector<Four> &sets) {
        return h.shaded(minor, joined(joined(tex0, code), shown(result)), sets);
    };
    const Four spot{0.3f, 0.6f, 1.5f, 1};
    CHECK(by(1, {}, 0, {none}) == 0x4080c0);
    CHECK(by(1, {66, t(1)}, 1, {none, spot}) == 0x409080);
    CHECK(near(by(1, {64, t(1)}, 1, {none, spot}), 0x4d99ff));      // texcoord: 0 to 1
    CHECK(by(1, {69, t(1), from(0)}, 1, {none, none}) == 0x804080); // texreg2ar
    CHECK(by(1, {70, t(1), from(0)}, 1, {none, none}) == 0x80c080); // texreg2gb
    CHECK(by(2, {82, t(1), from(0)}, 1, {none, none}) == 0x408080); // texreg2rgb
    const Four x{1, 0, 0, 1};
    const Four y{0, 1, 0, 1};
    const Four z{0, 0, 1, 1};
    CHECK(by(1, {71, t(1), from(0), 72, t(2), from(0)}, 2, {none, x, z}) == 0x40c080); // texm3x2tex
    CHECK(by(1, {73, t(1), from(0), 73, t(2), from(0), 74, t(3), from(0)}, 3, {none, y, x, z}) == 0x804080);
    CHECK(by(2, {73, t(1), from(0), 73, t(2), from(0), 86, t(3), from(0)}, 3, {none, y, x, z}) == 0x8040c0);
    CHECK(near(by(2, {85, t(1), from(0)}, 1, {none, {1, 1, 0, 1}}), 0xc0c0c0)); // texdp3
    CHECK(by(2, {83, t(1), from(0)}, 1, {none, {1, 1, 0, 1}}) == 0xc00080);     // texdp3tex
    // Reflected by a normal along z: from the shader's constant, then from the coordinates' fourths.
    h.constant(0, {-0.3f, -0.6f, 1, 0}, kSetPixelShaderConstant);
    CHECK(by(1, {73, t(1), from(0), 73, t(2), from(0), 76, t(3), from(0), of(kConst, 0)}, 3, {none, none, none, z}) ==
          0x409080);
    CHECK(by(1, {73, t(1), from(0), 73, t(2), from(0), 77, t(3), from(0)}, 3,
             {none, {0, 0, 0, -0.3f}, {0, 0, 0, -0.6f}, z}) == 0x409080);
    // Projected, by the fourth, or by the last of the transform's count.
    h.stage(24, 0x100, 1);
    CHECK(by(1, {66, t(1)}, 1, {none, {0.6f, 1.2f, 0, 2}}) == 0x409080);
    h.stage(24, 0x103, 1);
    CHECK(by(1, {66, t(1)}, 1, {none, {0.6f, 1.2f, 2, 1}}) == 0x409080);
    h.stage(24, 0, 1);
    CHECK(h.on(kSetTexture, {1, 0}) == 0); // none there: black
    CHECK(by(1, {66, t(1)}, 1, {none, spot}) == 0);
    CHECK(h.on(kSetTexture, {1, map}) == 0);

    // texkill
    CHECK(by(1, {65, t(1)}, 0, {none, {0, 0, -0.1f, 1}}) == 0);
    CHECK(by(1, {65, t(1)}, 0, {none, {0, 0, 0, -1}}) == 0x4080c0);

    // Bump maps: u 64 / 127 and v -64 / 127, or as near as the format has.
    const float matrix[4] = {0.5f, 0.25f, 0, 0.5f};
    for (uint32_t i = 0; i < 4; ++i)
        h.stage(7 + i, bits(matrix[i]), 1);
    h.stage(22, bits(1), 1);
    h.stage(23, bits(0.25f), 1);
    for (const auto &[format, texel] : {std::pair{uint32_t(kV8U8), 0xc040u},
                                        {uint32_t(kX8L8V8U8), 0x80c040u},
                                        {uint32_t(kQ8W8V8U8), 0xc040u},
                                        {uint32_t(kL6V5U5), 32u << 10 | 25u << 5 | 7u}}) {
        CHECK(h.on(kSetTexture, {0, one(format, texel)}) == 0);
        CHECK(by(1, {67, t(1), from(0)}, 1, {none, spot}) == 0x807080);
    }
    CHECK(near(by(1, {68, t(1), from(0)}, 1, {none, spot}), 0x605460)); // half the luminance, and a quarter
    CHECK(h.on(kSetTexture, {0, one(kQ8W8V8U8, 0x40008180u)}) == 0);    // -1, -1, 0, 64 / 127
    const std::vector<uint32_t> half{
        1, to(kTemp, 0) | 15 << 24, of(kTemp, 0), 2, to(kTemp, 0), of(kTemp, 0), of(kConst, 6)};
    h.constant(6, {0.5f, 0.5f, 0.5f, 0.5f}, kSetPixelShaderConstant);
    CHECK(near(h.shaded(1, joined(joined(tex0, shown(0)), half), {none}), 0x000080));
    CHECK(h.on(kSetTexture, {0, color}) == 0);

    // No bump at all is exactly 0.
    h.stage(7, bits(100), 1);
    CHECK(h.on(kSetTexture, {0, one(kV8U8, 0)}) == 0);
    CHECK(by(1, {67, t(1), from(0)}, 1, {none, spot}) == 0x409080);
    CHECK(h.on(kSetTexture, {0, color}) == 0);

    // The depth from the shader: 1/4 over 3/4, whatever the vertices'.
    h.reach = 1;
    const std::vector<uint32_t> depth{71, t(1), from(0), 84, t(2), from(0)};
    h.state(23, 5); // ZFUNC: GREATER
    CHECK(by(3, depth, 0, {none, x, z}) == 0);
    h.state(23, 8);
    CHECK(by(3, depth, 0, {none, x, z}) == 0x4080c0);
    const uint32_t under = h.pixelShader(1, {1, to(kTemp, 0), of(kInput, 0)});
    h.state(23, 4); // LESSEQUAL
    h.quad(0, 0, 320, 480, 0xffff0000u, 0.3f);
    h.quad(320, 0, 640, 480, 0xff00ff00u, 0.4f);
    CHECK(h.drawn(100, 100) == 0xff0000 && h.drawn(500, 100) == 0x4080c0);
    CHECK(h.on(kDeletePixelShader, {under}) == 0);
}

// Version 1.4's own: coordinates to any stage, and lookups by what's worked out.
void testPixelVersion14(Threads threads) {
    ShaderHarness h(threads);
    const uint32_t map = h.texture(16, 16, 1, kX8R8G8B8, [&](uint32_t at, uint32_t pitch) {
        for (uint32_t y = 0; y < 16; ++y)
            for (uint32_t x = 0; x < 16; ++x)
                h.cpu.write32(at + y * pitch + 4 * x, x << 20 | y << 12 | 0x80);
    });
    for (uint32_t st = 0; st < 6; ++st)
        CHECK(h.on(kSetTexture, {st, map}) == 0);
    constexpr uint32_t kXyw = 0xf4;
    constexpr uint32_t kByZ = 9u << 24;
    constexpr uint32_t kByW = 10u << 24;
    const auto r = [](uint32_t i, uint32_t mask = 0xf) { return to(kTemp, i, mask); };
    const std::vector<uint32_t> show{1, r(0), of(kTemp, 5)};
    const Four none{0, 0, 0, 1};
    const Four spot{0.3f, 0.6f, 0, 1};
    const std::vector<Four> sets{none, none, none, none, none, spot};
    CHECK(h.shaded(4, joined({66, r(5), of(kTexture, 5)}, show), sets) == 0x409080);
    CHECK(h.shaded(4, joined({66, r(5), of(kTexture, 0, kXyw, kByW)}, show), {{0.6f, 1.2f, 9, 2}}) == 0x409080);
    CHECK(near(h.shaded(4, joined({64, r(5, 7), of(kTexture, 0)}, show), {{0.2f, 0.4f, 0.6f, 1}}), 0x336699));
    CHECK(near(h.shaded(4, joined({64, r(5, 7), of(kTexture, 0, kXyw)}, show), {{0.2f, 0.4f, 0, 0.6f}}), 0x336699));
    // Looked up again, by the first, then divided by its blue (1/2).
    CHECK(h.shaded(4, joined({66, r(1), of(kTexture, 0), kPhase, 66, r(5), of(kTemp, 1)}, show), {spot}) == 0x409080);
    CHECK(h.shaded(4, joined({66, r(1), of(kTexture, 0), kPhase, 66, r(5), of(kTemp, 1, kAsIs, kByZ)}, show),
                   {{0.3f, 0.2f, 0, 1}}) == 0x806080);
    // bem, by its destination's stage.
    const float matrix[4] = {0.5f, 0.25f, 0, 0.5f};
    for (uint32_t i = 0; i < 4; ++i)
        h.stage(7 + i, bits(matrix[i]), 1);
    h.constant(0, {0.4f, 0.2f, 0, 0}, kSetPixelShaderConstant);
    h.constant(1, {0.2f, 0.4f, 0, 0}, kSetPixelShaderConstant);
    CHECK(near(h.shaded(4, {89, r(1, 3), of(kConst, 0), of(kConst, 1), kPhase, 1, r(0), of(kTemp, 1)}), 0x807300));
    // texkill, of coordinates or a register.
    const std::vector<uint32_t> white{1, r(0), of(kInput, 0)};
    CHECK(h.shaded(4, joined({65, to(kTexture, 0)}, white), {{0, -1, 0, 1}}) == 0);
    CHECK(h.shaded(4, joined({1, r(1), of(kConst, 0, kAsIs, kNegated), kPhase, 65, r(1)}, white)) == 0);
    CHECK(h.shaded(4, joined({1, r(1), of(kConst, 0), kPhase, 65, r(1)}, white)) == 0xffffff);
    // texdepth: 0.4 over 0.2, held to the farthest; then 0.2 over 0.4.
    h.state(23, 2); // ZFUNC: LESS, of a buffer cleared to 1
    const auto depth = [&](uint32_t constant) {
        return h.shaded(4, joined({1, r(5), of(kConst, constant), kPhase, 87, r(5)}, white));
    };
    CHECK(depth(0) == 0 && depth(1) == 0xffffff);
}

// Where a pixel shader stands among the other states, and its calls.
void testPixelShaders(Threads threads) {
    ShaderHarness h(threads);
    const std::vector<uint32_t> position{0x20000000u, part(0, 2)};
    const std::vector<uint32_t> second{1, to(kTemp, 0), of(kInput, 1)};
    const std::vector<uint32_t> secondAlpha{1, to(kTemp, 0), of(kInput, 1, kW)};
    // The specular colour and its alpha, from a vertex shader and from
    // vertices, with fog going its own way.
    const auto specular = [&](const std::vector<uint32_t> &code) {
        const uint32_t shader = h.pixelShader(1, code);
        h.cover({0xff000000u, 0x80ff4020u});
        CHECK(h.on(kDeletePixelShader, {shader}) == 0);
        return h.drawn(320, 240);
    };
    h.state(29, 1); // SPECULARENABLE, which adds nothing to a shader's colour
    CHECK(h.on(kSetVertexShader, {0x2 | 0x40 | 0x80}) == 0);
    CHECK(near(specular(second), 0xff4020));
    CHECK(near(specular(secondAlpha), 0x808080));
    CHECK(specular({1, to(kTemp, 0), of(kInput, 0)}) == 0);
    h.state(28, 1); // FOGENABLE, by the vertices: a quarter of the way to blue
    h.state(140, 3);
    h.state(36, bits(0));
    h.state(37, bits(2));
    h.state(34, 0x0000ff);
    CHECK(near(specular(secondAlpha), 0x6060a0));
    h.state(28, 0);
    h.state(140, 0);
    h.constant(0, {1, 0.25f, 0.125f, 0.5f});
    h.constant(1, {0.5f, 0, 0, 0});
    const uint32_t shader = h.vertexShader(joined(position, {part(5, 4), part(6, 4)}),
                                           joined(kPlace, {1, to(kColor, 1), of(kConst, 0), 1, to(kRasterizer, 1),
                                                           of(kConst, 1), 1, to(kCoordinates, 1), of(kInput, 6)}));
    CHECK(h.on(kSetVertexShader, {shader}) == 0);
    CHECK(near(specular(secondAlpha), 0x808080));
    CHECK(near(specular({64, to(kTexture, 1), 1, to(kTemp, 0), of(kTexture, 1)}), 0xff4020));
    h.state(28, 1); // FOGENABLE: half way to blue, after the shader
    h.state(34, 0x0000ff);
    CHECK(near(specular(second), 0x80208f));
    h.state(28, 0);
    // The alpha test, by the shader's; a pixel it hides keeps its stencil.
    h.state(15, 1);
    h.state(24, 0x90);
    h.state(25, 5); // GREATER
    CHECK(specular(second) == 0);
    h.state(15, 0);

    // Killed pixels leave the stencil, others count.
    h.state(52, 1); // STENCILENABLE, always passing, adding one
    h.state(55, 7);
    CHECK(h.shaded(1, {65, to(kTexture, 0), 1, to(kTemp, 0), of(kInput, 0)}, {{-1, 0, 0, 1}}) == 0);
    h.state(55, 1);
    h.state(54, 7); // hidden ones counting too
    h.state(23, 1);
    CHECK(h.shaded(1, {65, to(kTexture, 0), 1, to(kTemp, 0), of(kInput, 0)}, {{-1, 0, 0, 1}}) == 0);
    h.state(54, 1);
    h.state(23, 4);
    h.state(56, 3); // EQUAL to 0
    CHECK(h.on(kSetVertexShader, {0x42}) == 0 && h.on(kSetPixelShader, {0}) == 0);
    h.quad(0, 0, 640, 480, 0xff00ff00u, 0);
    CHECK(h.drawn(320, 240) == 0x00ff00);
    h.state(52, 0);

    // Its calls.
    const std::vector<uint32_t> function{0xffff0101u, 1, to(kTemp, 0), of(kInput, 0), kFunctionEnd};
    CHECK(h.on(kCreatePixelShader, {h.words(function), h.out}) == 0);
    const uint32_t made = h.cpu.read32(h.out);
    const uint32_t size = h.block(4);
    const uint32_t data = h.block(64);
    CHECK(h.on(kGetPixelShaderFunction, {made, 0, size}) == 0 && h.cpu.read32(size) == 20);
    CHECK(h.on(kGetPixelShaderFunction, {made, data, size}) == 0 && h.cpu.read32(data + 8) == function[2]);
    CHECK(h.on(kSetPixelShader, {made + 1}) == kInvalidCall);
    const std::vector<std::vector<uint32_t>> refused{
        {0xffff0200u, kFunctionEnd},                                                // no such version
        {0xfffe0101u, kFunctionEnd},                                                // a vertex shader
        {0xffff0101u, 9, to(kTemp, 0), of(kInput, 0), of(kInput, 0), kFunctionEnd}, // dp4: 1.2's
        {0xffff0104u, 67, to(kTexture, 1), of(kTexture, 0), kFunctionEnd},          // texbem: not 1.4's
        {0xffff0101u, 1, to(kTemp, 2), of(kInput, 0), kFunctionEnd},                // registers past the last
        {0xffff0101u, 66, to(kTexture, 4), kFunctionEnd},                           //
        {0xffff0101u, 1, to(kTemp, 0), of(kConst, 8), kFunctionEnd},                //
        {0xffff0101u, 72, to(kTexture, 0), of(kTexture, 0), kFunctionEnd},          // no room for a first row
        {0xffff0104u, 66, to(kTemp, 0), of(kTexture, 0), 66, to(kTemp, 1), of(kTexture, 0, 0xf4), kFunctionEnd},
    };
    for (const std::vector<uint32_t> &code : refused)
        CHECK(h.on(kCreatePixelShader, {h.words(code), h.out}) == kInvalidCall && h.cpu.read32(h.out) == 0);

    // In state blocks: the pixels' states have it, the vertices' don't.
    const auto x = [&] {
        CHECK(h.on(kGetPixelShaderConstant, {7, data, 1}) == 0);
        return h.cpu.read32(data);
    };
    for (const uint32_t type : {1u, 2u, 3u}) {
        h.constant(7, {1, 0, 0, 0}, kSetPixelShaderConstant);
        CHECK(h.on(kSetPixelShader, {made}) == 0);
        const uint32_t block = h.made(kCreateStateBlock, {type});
        h.constant(7, {2, 0, 0, 0}, kSetPixelShaderConstant);
        CHECK(h.on(kSetPixelShader, {0}) == 0);
        CHECK(h.on(kApplyStateBlock, {block}) == 0 && x() == bits(type != 3 ? 1 : 2));
        CHECK(h.made(kGetPixelShader, {}) == (type != 3 ? made : 0));
    }
    CHECK(h.on(kSetPixelShader, {0}) == 0);
    CHECK(h.on(kBeginStateBlock, {}) == 0);
    CHECK(h.on(kSetPixelShader, {made}) == 0);
    h.constant(7, {3, 0, 0, 0}, kSetPixelShaderConstant);
    CHECK(h.on(kEndStateBlock, {h.out}) == 0);
    const uint32_t recorded = h.cpu.read32(h.out);
    CHECK(h.made(kGetPixelShader, {}) == 0 && x() == bits(2));
    CHECK(h.on(kApplyStateBlock, {recorded}) == 0 && h.made(kGetPixelShader, {}) == made && x() == bits(3));
    CHECK(h.on(kDeletePixelShader, {made}) == 0 && h.made(kGetPixelShader, {}) == 0);
    CHECK(h.on(kApplyStateBlock, {recorded}) == 0 && h.made(kGetPixelShader, {}) == 0);
}

constexpr uint32_t kSide = 256; // of testDrawnTextures' textures

// Textures drawn into and then drawn with, which the GPU copies without
// their pixels coming back: what's shown is what one thread draws.
void testDrawnTextures(const std::filesystem::path &) {
    const auto play = [](Threads threads) {
        Harness h(threads);
        h.stage(1, 2); // SELECTARG1: the texture's
        h.stage(4, 2);
        const uint32_t back = h.made(kGetBackBuffer, {0, 0});
        const uint32_t depth = h.made(kGetDepthStencilSurface, {});
        const auto target = [&](uint32_t format) {
            const uint32_t t = h.made(kCreateTexture, {kSide, kSide, 1, 1, format, 0});
            CHECK(h.call(t, 15, {0, h.out}) == 0);
            return std::pair{t, h.cpu.read32(h.out)};
        };
        const auto into = [&](uint32_t surface, uint32_t withDepth) {
            CHECK(h.on(kSetRenderTarget, {surface, withDepth}) == 0);
        };
        // (At one size or twice it: others take texels at their very edges, either side of which may round.)
        const auto with = [&](uint32_t texture, float x, float y, float size = kSide) {
            CHECK(h.on(kSetTexture, {0, texture}) == 0);
            h.quad(x - 0.5f, y - 0.5f, x + size - 0.5f, y + size - 0.5f, 0xffffffffu);
        };
        const auto plain = [&](float x, float y, float size, uint32_t color) {
            h.stage(1, 3); // SELECTARG2: the vertices'
            h.quad(x - 0.5f, y - 0.5f, x + size - 0.5f, y + size - 0.5f, color);
            h.stage(1, 2);
        };
        std::vector<std::vector<uint32_t>> frames;
        const auto show = [&] {
            CHECK(h.on(kPresent, {0, 0, 0, 0}) == 0);
            frames.push_back(h.shown);
        };
        // Every 16-bit value there is, a little of it drawn over.
        const auto [narrow, narrowSurface] = target(kR5G6B5);
        const uint32_t image = h.made(kCreateImageSurface, {kSide, kSide, kR5G6B5});
        CHECK(h.call(image, 9, {h.out, 0, 0}) == 0);
        const uint32_t pitch = h.cpu.read32(h.out);
        const uint32_t at = h.cpu.read32(h.out + 4);
        for (uint32_t i = 0; i < kSide * kSide; i += 2)
            h.cpu.write32(at + i / kSide * pitch + i % kSide * 2, i | (i + 1) << 16);
        CHECK(h.call(image, 10, {}) == 0);
        CHECK(h.on(kCopyRects, {image, 0, 0, narrowSurface, 0}) == 0);
        into(narrowSurface, 0);
        plain(3, 5, 7, 0xff2468acu);
        into(back, depth);
        h.clear(0x102030);
        with(narrow, 0, 0);
        show();
        // Drawn into again between draws with it, and with itself.
        const auto [wide, wideSurface] = target(kX8R8G8B8);
        h.clear(0);
        for (uint32_t k = 0; k < 4; ++k) {
            into(wideSurface, 0);
            if (!k)
                CHECK(h.on(kClear, {0, 0, 1, 0x80604020u, bits(1), 0}) == 0);
            plain(float(40 * k), 20, 60, 0xff000000u | 0x3f1507u * (k + 1));
            if (k == 2)
                with(wide, 100, 100, 2 * kSide);
            into(back, depth);
            with(wide, float(150 * k), 10);
            with(narrow, float(150 * k), 200);
        }
        // Texture memory made anew for a large one, what was copied there still wanted.
        const uint32_t large = h.texture(1024, 1024, 1, kX8R8G8B8, [&](uint32_t to, uint32_t across) {
            for (uint32_t i = 0; i < 1024; ++i)
                h.cpu.write32(to + i * across + 4 * i, 0xff00ff00u + i);
        });
        with(large, 0, 300, 1024);
        with(wide, 110, 320);
        with(narrow, 420, 300, 2 * kSide);
        show();
        // Written over by the program, and drawn with by the processor, which
        // alone draws into a target with alpha.
        CHECK(h.on(kCopyRects, {image, h.words({0, 0, 64, 64}), 1, narrowSurface, h.words({90, 90})}) == 0);
        const auto [alpha, alphaSurface] = target(kA8R8G8B8);
        into(wideSurface, 0);
        plain(200, 200, 30, 0xff8899aau);
        into(alphaSurface, 0);
        with(wide, 0, 0);
        with(narrow, 128, 0);
        into(back, depth);
        h.clear(0);
        with(alpha, 0, 0);
        with(wide, 300, 0);
        show();
        // Another in the memory of one let go.
        CHECK(h.on(kSetTexture, {0, 0}) == 0);
        h.call(wideSurface, kRelease, {});
        h.call(wide, kRelease, {});
        const auto [next, nextSurface] = target(kX8R8G8B8);
        into(nextSurface, 0);
        CHECK(h.on(kClear, {0, 0, 1, 0x112233u, bits(1), 0}) == 0);
        plain(50, 50, 100, 0xffabcdefu);
        into(back, depth);
        with(next, 0, 0);
        show();
        return frames;
    };
    const auto one = play(Threads::kOne);
    gfx::setComputeFactory(makeSdlCompute);
    const auto gpu = play(Threads::kGpu);
    gfx::setComputeFactory(nullptr);
    CHECK(gpu.size() == one.size());
    for (size_t f = 0; f < one.size(); ++f) {
        size_t off = 0;
        for (size_t i = 0; i < one[f].size() && i < gpu[f].size(); ++i)
            off += one[f][i] != gpu[f][i];
        std::printf("direct3d8 drawn textures: frame %zu, %zu pixels differ\n", f, off);
        CHECK(one[f].size() == gpu[f].size() && !off);
    }
}

template<void (*Test)(Threads)>
void onBoth(const std::filesystem::path &) {
    Test(Threads::kOne);
    gfx::setComputeFactory(makeSdlCompute);
    Test(Threads::kGpu);
    gfx::setComputeFactory(nullptr);
}

// Meshes lit, fogged and blended by weights, near and through the viewer,
// in buffers that take turns: the same frames on several threads and the
// GPU, and shown late, as on one. More triangles than one thread is given at a time.
void testAlike(const std::filesystem::path &) {
    constexpr uint32_t kAcross = 41;
    const auto play = [](Threads threads, bool late = false) {
        Harness h(threads, 2); // SWAPEFFECT_FLIP
        h.dx.presentLate = late;
        const float one = 1;
        const auto matrix = [&](uint32_t which, const std::array<float, 16> &m) {
            std::vector<uint32_t> w;
            for (const float f : m)
                w.push_back(bits(f));
            CHECK(h.on(kSetTransform, {which, h.words(w)}) == 0);
        };
        matrix(2, {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1});
        matrix(3, {1, 0, 0, 0, 0, 4.0f / 3, 0, 0, 0, 0, 1.01f, 1, 0, 0, -0.101f, 0}); // from 0.1 to 10 away
        std::vector<uint32_t> light{1};                                               // a point's, white, at the viewer
        for (const float f : {one,  one,  one, one, one, one,  one, one, 0.1f, 0.1f, 0.1f, one, 0.5f,
                              0.5f, 0.0f, 0.f, 0.f, one, 50.f, 0.f, one, 0.f,  0.f,  0.f,  0.f})
            light.push_back(bits(f));
        CHECK(h.on(kSetLight, {0, h.words(light)}) == 0 && h.on(kLightEnable, {0, 1}) == 0);
        h.state(137, 1);            // LIGHTING
        h.state(28, 1);             // FOGENABLE
        h.state(34, 0x406080);      // FOGCOLOR
        h.state(140, 3);            // FOGVERTEXMODE: LINEAR
        h.state(36, bits(1));       // FOGSTART
        h.state(37, bits(8));       // FOGEND
        h.state(143, 1);            // NORMALIZENORMALS
        std::vector<uint32_t> mesh; // XYZB1, NORMAL, DIFFUSE
        for (uint32_t y = 0; y < kAcross; ++y)
            for (uint32_t x = 0; x < kAcross; ++x) {
                const float u = float(x) / 20 - 1;
                const float v = float(y) / 20 - 1;
                for (const float f : {3 * u, 2 * v, 1 + 2 * u * v, float(x) / 40, u, v, -one})
                    mesh.push_back(bits(f));
                mesh.push_back(0xff000000u | x * 6 << 16 | y * 6 << 8 | (x ^ y) * 4);
            }
        std::vector<uint32_t> order;
        for (uint32_t y = 0; y + 1 < kAcross; ++y)
            for (uint32_t x = 0; x + 1 < kAcross; ++x) {
                const uint32_t at = y * kAcross + x;
                order.push_back(at | (at + 1) << 16);
                order.push_back((at + kAcross) | (at + kAcross) << 16);
                order.push_back((at + 1) | (at + kAcross + 1) << 16);
            }
        const uint32_t vertices = h.words(mesh);
        const uint32_t indices = h.words(order);
        CHECK(h.on(kSetVertexShader, {0x56}) == 0);
        std::vector<std::vector<uint32_t>> frames;
        for (int frame = 0; frame < 4; ++frame) {
            // The depth buffer keeps what the frame before left in every other one.
            CHECK(h.on(kClear, {0, 0, frame % 2 ? 1u : 7u, 0xff203040u, bits(1), 0}) == 0);
            for (int k = 0; k < 6; ++k) {
                const float turn = float(k) / 4 - float(frame) / 5;
                matrix(256, {1, turn, 0, 0, -turn, 1, 0, 0, 0, 0, 1, 0, turn, 0, float(k) / 2, 1});
                matrix(257, {1, 0, turn, 0, 0, 1, 0, 0, -turn, 0, 1, 0, 0, turn, float(k), 1});
                h.state(151, k % 2); // VERTEXBLEND
                CHECK(h.on(kDrawIndexedPrimitiveUP, {4, 0, kAcross * kAcross, (kAcross - 1) * (kAcross - 1) * 2,
                                                     indices, kIndex16, vertices, 32}) == 0);
            }
            CHECK(h.on(kPresent, {0, 0, 0, 0}) == 0);
            if (!late || frame)
                frames.push_back(h.shown);
        }
        if (late) {
            CHECK(h.on(kPresent, {0, 0, 0, 0}) == 0);
            frames.push_back(h.shown);
        }
        return frames;
    };
    const auto one = play(Threads::kOne);
    CHECK(play(Threads::kAlways) == one && play(Threads::kAlways, true) == one);
    gfx::setComputeFactory(makeSdlCompute);
    const auto gpu = play(Threads::kGpu);
    CHECK(play(Threads::kGpu, true) == gpu);
    gfx::setComputeFactory(nullptr);
    CHECK(gpu.size() == one.size());
    size_t drawn = 0;
    size_t off = 0;
    for (size_t f = 0; f < one.size(); ++f) {
        CHECK(gpu[f].size() == one[f].size());
        for (size_t i = 0; i < one[f].size(); ++i) {
            drawn += (one[f][i] & 0xffffff) != 0x203040;
            off += !near(gpu[f][i], one[f][i], 2);
        }
    }
    std::printf("direct3d8 gpu: %zu of %zu pixels drawn differ\n", off, drawn);
    CHECK(drawn > one.size() * kWidth * kHeight / 4 && off * 1000 < drawn);
}

using Three = std::array<float, 3>;
// A cube's faces in order: where each looks, and which way its columns and rows go.
struct Face {
    Three out;
    Three right;
    Three down;
};
const std::array<Face, 6> kFaces{{{{1, 0, 0}, {0, 0, -1}, {0, -1, 0}},
                                  {{-1, 0, 0}, {0, 0, 1}, {0, -1, 0}},
                                  {{0, 1, 0}, {1, 0, 0}, {0, 0, 1}},
                                  {{0, -1, 0}, {1, 0, 0}, {0, 0, -1}},
                                  {{0, 0, 1}, {1, 0, 0}, {0, -1, 0}},
                                  {{0, 0, -1}, {-1, 0, 0}, {0, -1, 0}}}};

void testCubes(Threads threads) {
    constexpr uint32_t kGetCubeMapSurface = 15;
    constexpr uint32_t kLockRect = 16;
    constexpr uint32_t kUnlockRect = 17;
    ShaderHarness h(threads);
    const auto fill = [&](uint32_t cube, uint32_t face, uint32_t level, uint32_t edge, const auto &color) {
        CHECK(h.call(cube, kLockRect, {face, level, h.out, 0, 0}) == 0);
        const uint32_t pitch = h.cpu.read32(h.out);
        const uint32_t at = h.cpu.read32(h.out + 4);
        for (uint32_t y = 0; y < edge; ++y)
            for (uint32_t x = 0; x < edge; ++x)
                h.cpu.write32(at + y * pitch + 4 * x, color(x, y));
        CHECK(h.call(cube, kUnlockRect, {face, level}) == 0);
    };
    // The face in red, the column in green and the row in blue.
    const auto texel = [](uint32_t face, uint32_t x, uint32_t y) { return (face + 1) << 20 | x << 15 | y << 7; };
    const uint32_t cube = h.made(kCreateCubeTexture, {2, 1, 0, kX8R8G8B8, 2});
    for (uint32_t face = 0; face < 6; ++face)
        fill(cube, face, 0, 2, [&](uint32_t x, uint32_t y) { return texel(face, x, y); });
    const uint32_t shown = h.made(kCreateCubeTexture, {2, 0, 0, kX8R8G8B8, 0});
    CHECK(h.call(shown, 13, {}) == 2); // GetLevelCount
    CHECK(h.on(kUpdateTexture, {cube, shown}) == 0);
    CHECK(h.on(kSetTexture, {0, cube}) == kInvalidCall); // in system memory
    CHECK(h.on(kSetTexture, {0, shown}) == 0);
    CHECK(h.on(kGetTexture, {0, h.out}) == 0 && h.cpu.read32(h.out) == shown);
    CHECK(h.call(shown, 10, {}) == 5); // GetType: D3DRTYPE_CUBETEXTURE
    CHECK(h.call(shown, kLockRect, {6, 0, h.out, 0, 0}) == kInvalidCall);
    CHECK(h.call(shown, kLockRect, {5, 2, h.out, 0, 0}) == kInvalidCall);
    const uint32_t flat = h.texture(1, 1, 1, kX8R8G8B8, [&](uint32_t at, uint32_t) { h.cpu.write32(at, 0x123456); });
    CHECK(h.on(kUpdateTexture, {cube, flat}) == kInvalidCall);

    // A surface's container is the cube, for every face and level.
    const uint32_t kCubeIid = h.words({0x3ee5b968, 0x4c342aca, 0x0c7eb58b, 0x50b7193d});
    CHECK(h.call(shown, kGetCubeMapSurface, {3, 1, h.out}) == 0);
    CHECK(h.call(h.cpu.read32(h.out), 7, {kCubeIid, h.out + 4}) == 0 && h.cpu.read32(h.out + 4) == shown);

    // The same coordinates all over, for as many stages as given.
    const auto toward = [&](const std::vector<Three> &sets) {
        std::vector<uint32_t> rest;
        uint32_t fvf = 0x2 | uint32_t(sets.size()) << 8;
        for (uint32_t i = 0; i < sets.size(); ++i) {
            fvf |= 1u << (16 + 2 * i); // of three
            for (const float v : sets[i])
                rest.push_back(bits(v));
        }
        CHECK(h.on(kSetVertexShader, {fvf}) == 0);
        h.cover(rest);
        return h.drawn(320, 240);
    };
    // Every quarter of every face: a direction of any length, through each way of drawing.
    h.stage(1, 2); // COLOROP: SELECTARG1, the texture
    const std::vector<uint32_t> tex{66, to(kTexture, 0), 1, to(kTemp, 0), of(kTexture, 0)};
    const uint32_t passes =
        h.vertexShader({0x20000000u, part(0, 2), part(7, 2)}, joined(kPlace, {1, to(kCoordinates, 0), of(kInput, 7)}));
    for (uint32_t face = 0; face < 6; ++face)
        for (uint32_t quarter = 0; quarter < 4; ++quarter) {
            const uint32_t x = quarter & 1;
            const uint32_t y = quarter >> 1;
            Three d{};
            for (size_t i = 0; i < 3; ++i)
                d[i] = 3 * (kFaces[face].out[i] + (x ? 0.4f : -0.4f) * kFaces[face].right[i] +
                            (y ? 0.6f : -0.6f) * kFaces[face].down[i]);
            const uint32_t expected = texel(face, x, y);
            CHECK(toward({d}) == expected);
            CHECK(h.shaded(1, tex, {{d[0], d[1], d[2], 1}}) == expected);
            CHECK(h.on(kSetVertexShader, {passes}) == 0);
            h.cover({bits(d[0]), bits(d[1]), bits(d[2])});
            CHECK(h.drawn(320, 240) == expected);
        }
    CHECK(toward({{0, 0, 0}}) >> 20 == 5); // no direction at all: somewhere on +Z
    CHECK(toward({{1, 1, 1}}) >> 20 == 5); // as long: Z, then Y
    CHECK(toward({{1, 1, 0}}) >> 20 == 3);

    // By a vector for the vertex: its normal, that turned, then the reflection.
    const auto by = [&](uint32_t generated, const Three &normal) {
        h.stage(11, generated << 16);
        CHECK(h.on(kSetVertexShader, {0x12}) == 0); // XYZ, NORMAL
        h.cover({bits(normal[0]), bits(normal[1]), bits(normal[2])});
        return (h.drawn(320, 240) >> 20) - 1;
    };
    CHECK(by(1, {1, 0, 0}) == 0);
    CHECK(by(3, {0, 0, -1}) == 5);
    CHECK(by(3, {0, 0.7071f, -0.7071f}) == 2);
    const uint32_t zero = bits(0);
    const uint32_t unit = bits(1);
    h.stage(24, 3); // TEXTURETRANSFORMFLAGS: COUNT3
    CHECK(h.on(kSetTransform, {16, h.words({zero, unit, zero, zero, unit, zero, zero, zero, zero, zero, unit, zero,
                                            zero, zero, zero, unit})}) == 0); // x and y exchanged
    CHECK(by(1, {1, 0, 0}) == 2);
    h.stage(24, 0);
    h.stage(11, 0);

    // Cubes and a flat texture together, each stage with its own coordinates.
    const std::vector<Three> sets{{1, 0.1f, 0.1f}, {0.5f, 0.5f, 0}, {0.1f, 0.1f, -1}};
    CHECK(h.on(kSetTexture, {1, flat}) == 0 && h.on(kSetTexture, {2, shown}) == 0);
    h.stage(1, 2, 1);
    h.stage(11, 1, 1);
    CHECK(toward(sets) == 0x123456);
    h.stage(1, 7, 1); // ADD, of the texture and what's before
    h.stage(3, 1, 1);
    CHECK(toward(sets) == 0x123456 + texel(0, 0, 0));
    h.stage(1, 2, 2);
    h.stage(11, 2, 2);
    CHECK(toward(sets) == texel(5, 0, 0));
    h.stage(1, 1, 1);

    // The level for the size it's drawn at: 256 texels over 64 by 48 pixels.
    const uint32_t many = h.made(kCreateCubeTexture, {256, 0, 0, kX8R8G8B8, 1});
    for (uint32_t face = 0; face < 6; ++face)
        for (uint32_t level = 0; level < 9; ++level)
            fill(many, face, level, 256u >> level, [&](uint32_t, uint32_t) { return (face + 1) << 20 | level; });
    CHECK(h.on(kSetTexture, {0, many}) == 0);
    h.stage(18, 1); // MIPFILTER: POINT
    h.clear(0);
    std::vector<uint32_t> wall;
    for (const auto &[x, y] : {std::pair{-1.0f, 1.0f}, {1.0f, 1.0f}, {-1.0f, -1.0f}, {1.0f, -1.0f}})
        for (const float v : {x * 0.1f, y * 0.1f, 0.5f, 1.0f, y, -x})
            wall.push_back(bits(v));
    CHECK(h.on(kSetVertexShader, {0x10102}) == 0);
    CHECK(h.on(kDrawPrimitiveUP, {5, 2, h.words(wall), 24}) == 0);
    CHECK(h.drawn(320, 240) == 0x100002);
    CHECK(h.drawn(300, 230) == 0x100002);
    CHECK(h.on(kDeletePixelShader, {h.pixelShader(1, tex)}) == 0);
    h.stage(18, 0);

    // Drawn into, a face at a time, and drawn with again.
    const uint32_t target = h.made(kCreateCubeTexture, {64, 1, 1, kX8R8G8B8, 0});
    const uint32_t back = h.made(kGetBackBuffer, {0, 0});
    h.stage(1, 3);
    for (int round = 0; round < 2; ++round) {
        for (uint32_t face = 0; face < 6; ++face) {
            CHECK(h.call(target, kGetCubeMapSurface, {face, 0, h.out}) == 0);
            const uint32_t surface = h.cpu.read32(h.out);
            CHECK(h.on(kSetRenderTarget, {surface, 0}) == 0);
            h.quad(-0.5f, -0.5f, 63.5f, 63.5f, 0xff000000u | (face + 1) << (round ? 4 : 12));
            CHECK(h.call(surface, kRelease, {}) != 0xffffffffu);
        }
        CHECK(h.on(kSetRenderTarget, {back, 0}) == 0);
        CHECK(h.on(kSetTexture, {0, target}) == 0);
        h.stage(1, 2);
        for (uint32_t face = 0; face < 6; ++face)
            CHECK(toward({kFaces[face].out}) == (face + 1) << (round ? 4 : 12));
        h.stage(1, 3);
        CHECK(h.on(kSetTexture, {0, 0}) == 0);
    }
}

// In a window: the back buffer stretched over its client area.
void testWindowed(Threads threads) {
    Harness h(threads);
    CHECK(h.on(kRelease, {}) == 0);
    uint32_t r = 0;
    const uint32_t name = h.block(8);
    h.cpu.writeString(name, "w", 8);
    CHECK(!h.cpu.call(h.process.provided("USER32.dll", "RegisterClassA"),
                      {h.words({0, h.process.provided("USER32.dll", "DefWindowProcA"), 0, 0, 0, 0, 0, 0, 0, name})},
                      r));
    uint32_t window = 0;
    CHECK(!h.cpu.call(h.process.provided("USER32.dll", "CreateWindowExA"),
                      {0, name, 0, 0x90000000u, 50, 60, 40, 20, 0, 0, 0, 0}, window)); // WS_POPUP, WS_VISIBLE
    CHECK(window);
    const uint32_t desktop = h.process.screenBits == 16 ? kR5G6B5 : kX8R8G8B8;
    const uint32_t v[13] = {20, 10, desktop, 1, 0, 1, window, 1, 0, 0, 0, 0, 0};
    for (uint32_t i = 0; i < 13; ++i)
        h.cpu.write32(h.params + 4 * i, v[i]);
    CHECK(h.call(h.d3d, kCreateDevice, {0, 1, window, 0x20, h.params, h.out}) == 0);
    h.device = h.cpu.read32(h.out);
    h.state(22, 1);
    h.stage(1, 3);
    h.stage(3, 0);
    CHECK(h.on(kClear, {0, 0, 1, 0, bits(1), 0}) == 0);
    h.quad(-0.5f, -0.5f, 9.5f, 9.5f, 0xffff0000u); // the left half
    CHECK(h.on(kPresent, {0, 0, 0, 0}) == 0);
    CHECK(h.shown.size() == 40u * 20u);
    CHECK((h.shown[19] & 0xffffff) == 0xff0000 && (h.shown[20] & 0xffffff) == 0);
    // Sized by the window when no size is given.
    h.cpu.write32(h.params, 0);
    h.cpu.write32(h.params + 4, 0);
    CHECK(h.on(kReset, {h.params}) == 0);
    CHECK(h.cpu.read32(h.params) == 40 && h.cpu.read32(h.params + 4) == 20);
}

const test::Suite kSuite("common.unit.direct3d8", {
                                                      {"offered", [](const std::filesystem::path &) { testOffered(); }},
                                                      {"present", onBoth<testPresent>},
                                                      {"windowed", onBoth<testWindowed>},
                                                      {"references", onBoth<testReferences>},
                                                      {"textures", onBoth<testTextures>},
                                                      {"mipmaps", onBoth<testMipmaps>},
                                                      {"buffers", onBoth<testBuffers>},
                                                      {"output", onBoth<testOutput>},
                                                      {"stages", onBoth<testStages>},
                                                      {"blending", onBoth<testBlending>},
                                                      {"points", onBoth<testPoints>},
                                                      {"targets", onBoth<testTargets>},
                                                      {"states", onBoth<testStates>},
                                                      {"instructions", onBoth<testInstructions>},
                                                      {"vertexshaders", onBoth<testVertexShaders>},
                                                      {"shaderobjects", onBoth<testShaderObjects>},
                                                      {"pixelarithmetic", onBoth<testPixelArithmetic>},
                                                      {"pixeltextures", onBoth<testPixelTextures>},
                                                      {"pixelversion14", onBoth<testPixelVersion14>},
                                                      {"pixelshaders", onBoth<testPixelShaders>},
                                                      {"cubes", onBoth<testCubes>},
                                                      {"alike", testAlike},
                                                      {"drawntextures", testDrawnTextures},
                                                  });

} // namespace
