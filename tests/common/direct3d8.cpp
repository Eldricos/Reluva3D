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
    kSetStreamSource = 83,
    kGetStreamSource = 84,
    kSetIndices = 85,
    kCreatePixelShader = 87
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
    CHECK(h.call(h.d3d, kCheckDeviceFormat, {0, 1, kX8R8G8B8, 0, 5, kX8R8G8B8}) == kNotAvailable); // a cube texture
    CHECK(h.call(h.d3d, kCheckDepthStencilMatch, {0, 1, kX8R8G8B8, kX8R8G8B8, kD16}) == 0);
    const uint32_t caps = h.block(212 + 4);
    CHECK(h.call(h.d3d, kGetDeviceCaps, {0, 1, caps}) == 0);
    CHECK(h.cpu.read32(caps + 4 * 22) == 2048);        // MaxTextureWidth
    CHECK(h.cpu.read32(caps + 4 * 34) == 0xff);        // StencilCaps
    CHECK(h.cpu.read32(caps + 4 * 49) == 0xfffe0000u); // VertexShaderVersion
    CHECK(h.cpu.read32(caps + 4 * 53) == 0);           // nothing past the end
    CHECK(h.cpu.read32(h.params + 4 * 5) == 1);        // (EnumAdapterModes wrote only its 16 bytes)
    CHECK(h.on(kCreatePixelShader, {caps, h.out}) == kInvalidCall);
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
    CHECK(h.on(kCreateVertexShader, {declaration, declaration, h.out, 0}) == kInvalidCall); // with a function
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

template<void (*Test)(Threads)>
void onBoth(const std::filesystem::path &) {
    Test(Threads::kOne);
    gfx::setComputeFactory(makeSdlCompute);
    Test(Threads::kGpu);
    gfx::setComputeFactory(nullptr);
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
                                                      {"points", onBoth<testPoints>},
                                                      {"targets", onBoth<testTargets>},
                                                      {"states", onBoth<testStates>},
                                                  });

} // namespace
