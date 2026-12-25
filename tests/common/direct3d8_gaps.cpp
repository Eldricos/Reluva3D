// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Direct3D 8's additional swap chains, ProcessVertices and user clip
// planes (DirectX::userClipPlanes), called through the vtables as a program
// would, on one thread and with the GPU.
//
//   reluva-tests common.unit.direct3d8_gaps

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

constexpr uint32_t kInvalidCall = 0x8876086cu;
constexpr uint32_t kX8R8G8B8 = 22;
constexpr uint32_t kR5G6B5 = 23;

// The methods by their place in the interface, from IUnknown's (d3d8.h).
enum Method : uint32_t {
    kQueryInterface = 0,
    kRelease = 2,
    kGetDeviceCaps = 7,
    kCreateAdditionalSwapChain = 13,
    kPresent = 15,
    kGetBackBuffer = 16,
    kCreateVertexBuffer = 23,
    kSetRenderTarget = 31,
    kGetRenderTarget = 32,
    kClear = 36,
    kSetTransform = 37,
    kSetMaterial = 42,
    kSetClipPlane = 48,
    kGetClipPlane = 49,
    kSetRenderState = 50,
    kSetTextureStageState = 63,
    kDrawPrimitive = 70,
    kDrawPrimitiveUP = 72,
    kProcessVertices = 74,
    kCreateVertexShader = 75,
    kSetVertexShader = 76,
    kSetStreamSource = 83
};
// IDirect3DSwapChain8's, IDirect3DVertexBuffer8's and IDirect3DSurface8's.
constexpr uint32_t kChainPresent = 3;
constexpr uint32_t kChainGetBackBuffer = 4;
constexpr uint32_t kBufferLock = 11;
constexpr uint32_t kBufferUnlock = 12;
constexpr uint32_t kSurfaceLockRect = 9;
constexpr uint32_t kSurfaceUnlockRect = 10;

// Render states.
constexpr uint32_t kCullMode = 22;
constexpr uint32_t kClipping = 136;
constexpr uint32_t kLighting = 137;
constexpr uint32_t kAmbient = 139;
constexpr uint32_t kClipPlaneEnable = 152;

uint32_t bits(float f) {
    return std::bit_cast<uint32_t>(f);
}

float real(uint32_t v) {
    return std::bit_cast<float>(v);
}

using Threads = x86::DirectX::DrawThreads;

// A device of 640 x 480 x 32, full screen, or windowed in a window of its
// own; the view and projection as they are, so the screen shows -1 to 1.
struct Harness {
    x86::Cpu cpu{64u << 20};
    x86::Win32Process process{cpu};
    x86::DirectX dx{process};
    uint32_t out = block(8);
    uint32_t params = block(52);
    uint32_t d3d = 0;
    uint32_t device = 0;
    std::vector<uint32_t> shown; // the last frame
    int shownWidth = 0;

    explicit Harness(Threads threads, bool clipPlanes = false) {
        dx.drawThreads = threads;
        dx.modes = {{640, 480, 32}};
        dx.userClipPlanes = clipPlanes;
        dx.presented = [this](const x86::DirectX::Frame &frame) {
            shown = frame.pixels;
            shownWidth = frame.width;
        };
        dx.provideDirect3D8();
        CHECK(!cpu.call(process.provided("D3D8.dll", "Direct3DCreate8"), {120}, d3d) && d3d);
    }
    void fullScreen() {
        parameters({640, 480, kX8R8G8B8, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0});
        made(0);
    }
    // In a window of `width` by `height` at x, y, which it's given.
    uint32_t windowed(int x, int y, int width, int height) {
        const uint32_t w = window(x, y, width, height);
        parameters({0, 0, desktop(), 0, 0, 1, w, 1, 0, 0, 0, 0, 0});
        made(w);
        return w;
    }
    void made(uint32_t focus) {
        CHECK(call(d3d, 15, {0, 1, focus, 0x20, params, out}) == 0); // CreateDevice
        device = cpu.read32(out);
        state(kCullMode, 1);
        state(kLighting, 0);
        stage(1, 3); // COLOROP: SELECTARG2, the vertices' colour
        stage(3, 0);
        stage(4, 3); // ALPHAOP
        stage(6, 0);
    }
    uint32_t desktop() const { return process.screenBits == 16 ? kR5G6B5 : kX8R8G8B8; }
    void parameters(const std::vector<uint32_t> &v) {
        for (uint32_t i = 0; i < 13; ++i)
            cpu.write32(params + 4 * i, v[i]);
    }
    uint32_t window(int x, int y, int width, int height) {
        uint32_t r = 0;
        const uint32_t name = block(8);
        cpu.writeString(name, "w", 8);
        CHECK(!cpu.call(process.provided("USER32.dll", "RegisterClassA"),
                        {words({0, process.provided("USER32.dll", "DefWindowProcA"), 0, 0, 0, 0, 0, 0, 0, name})}, r));
        uint32_t w = 0;
        CHECK(!cpu.call(
            process.provided("USER32.dll", "CreateWindowExA"),
            {0, name, 0, 0x90000000u, uint32_t(x), uint32_t(y), uint32_t(width), uint32_t(height), 0, 0, 0, 0},
            w)); // WS_POPUP, WS_VISIBLE
        CHECK(w);
        return w;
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
    void state(uint32_t which, uint32_t value) { CHECK(on(kSetRenderState, {which, value}) == 0); }
    void stage(uint32_t which, uint32_t value) { CHECK(on(kSetTextureStageState, {0, which, value}) == 0); }
    void clear(uint32_t color) { CHECK(on(kClear, {0, 0, 1, color, bits(1), 0}) == 0); }
    // A pixel of the render target, without its alpha.
    uint32_t drawn(uint32_t x, uint32_t y) {
        CHECK(on(kGetRenderTarget, {out}) == 0);
        const uint32_t target = cpu.read32(out);
        CHECK(call(target, kSurfaceLockRect, {out, 0, 0x10}) == 0); // READONLY
        const uint32_t v = cpu.read32(cpu.read32(out + 4) + y * cpu.read32(out) + 4 * x) & 0xffffff;
        CHECK(call(target, kSurfaceUnlockRect, {}) == 0);
        call(target, kRelease, {});
        return v;
    }
    // The world matrix (or another, by its D3DTRANSFORMSTATETYPE) moved along x.
    void moved(float x, uint32_t which = 256) {
        std::vector<uint32_t> m(16, 0);
        for (const size_t i : {0, 5, 10, 15})
            m[i] = bits(1);
        m[12] = bits(x);
        CHECK(on(kSetTransform, {which, words(m)}) == 0);
    }
    // A vertex buffer of `size` bytes and the memory it's locked at.
    std::pair<uint32_t, uint32_t> buffer(uint32_t size, uint32_t fvf) {
        CHECK(on(kCreateVertexBuffer, {size, 0, fvf, 0, out}) == 0);
        const uint32_t b = cpu.read32(out);
        CHECK(call(b, kBufferLock, {0, 0, out, 0}) == 0);
        const uint32_t at = cpu.read32(out);
        CHECK(call(b, kBufferUnlock, {}) == 0);
        return {b, at};
    }
};

// A vertex shader of version 1.1: mov oPos, v0; mov oD0, v5; mov oT0, v7
// (d3d8types.h's tokens), over FLOAT3, D3DCOLOR and FLOAT2 in stream 0.
uint32_t passingShader(Harness &h, bool coordinates) {
    const auto to = [](uint32_t file, uint32_t index) { return 0x80000000u | file << 28 | 0xfu << 16 | index; };
    const auto of = [](uint32_t file, uint32_t index) { return 0x80000000u | file << 28 | 0xe4u << 16 | index; };
    std::vector<uint32_t> declaration{0x20000000u, 0x40020000u, 0x40040005u}; // stream 0, FLOAT3 v0, D3DCOLOR v5
    std::vector<uint32_t> code{0xfffe0101u, 1, to(4, 0), of(1, 0), 1, to(5, 0), of(1, 5)};
    if (coordinates) {
        declaration.push_back(0x40010007u); // FLOAT2 v7
        for (const uint32_t t : {1u, to(6, 0), of(1, 7)})
            code.push_back(t);
    }
    declaration.push_back(0xffffffffu);
    code.push_back(0x0000ffff);
    CHECK(h.on(kCreateVertexShader, {h.words(declaration), h.words(code), h.out, 0}) == 0);
    return h.cpu.read32(h.out);
}

// The swap chain made in a window of its own beside the device's: its
// parameters settled, its buffers drawn into and shown there, the device's
// own still shown in its own; and refused full screen.
void testSwapChains(Threads threads) {
    {
        Harness h(threads);
        h.fullScreen();
        const uint32_t window = h.window(0, 0, 8, 8);
        const uint32_t natives = h.cpu.nativeCount();
        h.parameters({0, 0, kX8R8G8B8, 0, 0, 1, window, 1, 0, 0, 0, 0, 0});
        CHECK(h.on(kCreateAdditionalSwapChain, {h.params, h.out}) == kInvalidCall); // the device is full screen
        CHECK(h.cpu.read32(h.out) == 0 && h.cpu.nativeCount() == natives);
    }
    Harness h(threads);
    const uint32_t own = h.windowed(50, 60, 40, 20);
    const uint32_t other = h.window(200, 100, 30, 10);
    const uint32_t natives = h.cpu.nativeCount();
    h.parameters({0, 0, h.desktop(), 2, 0, 1, other, 0, 0, 0, 0, 0, 0});
    CHECK(h.on(kCreateAdditionalSwapChain, {h.params, h.out}) == kInvalidCall); // full screen
    h.parameters({0, 0, h.desktop(), 0, 0, 1, other, 1, 0, 0, 0, 0, 0});
    CHECK(h.on(kCreateAdditionalSwapChain, {h.params, 0}) == kInvalidCall);
    CHECK(h.on(kCreateAdditionalSwapChain, {h.params, h.out}) == 0);
    const uint32_t chain = h.cpu.read32(h.out);
    CHECK(chain && h.cpu.nativeCount() == natives + 5);
    CHECK(h.cpu.read32(h.params) == 30 && h.cpu.read32(h.params + 4) == 10 && h.cpu.read32(h.params + 12) == 1);
    // By its own IID and IUnknown's, the same chain.
    for (const std::vector<uint32_t> &iid : {std::vector<uint32_t>{0x928c088bu, 0x4c6b76b9u, 0x90a536a5u, 0xcd763885u},
                                             std::vector<uint32_t>{0, 0, 0xc0u, 0x46000000u}}) {
        CHECK(h.call(chain, kQueryInterface, {h.words(iid), h.out}) == 0 && h.cpu.read32(h.out) == chain);
        CHECK(h.call(chain, kRelease, {}) == 1);
    }
    CHECK(h.call(chain, kChainGetBackBuffer, {1, 0, h.out}) == kInvalidCall);
    CHECK(h.call(chain, kChainGetBackBuffer, {0, 0, h.out}) == 0);
    const uint32_t back = h.cpu.read32(h.out);
    CHECK(h.on(kGetBackBuffer, {0, 0, h.out}) == 0);
    const uint32_t ownBack = h.cpu.read32(h.out);
    CHECK(back && back != ownBack);

    // Drawn into, and shown in its own window: 30 by 10.
    CHECK(h.on(kSetRenderTarget, {back, 0}) == 0);
    h.clear(0xff0000);
    CHECK(h.call(chain, kChainPresent, {h.words({0, 0, 1, 1}), 0, 0, 0}) == kInvalidCall); // DISCARD: no rectangles
    CHECK(h.call(chain, kChainPresent, {0, 0, 0, 0}) == 0);
    CHECK(h.shown.size() == 30u * 10u && h.shownWidth == 30 && (h.shown[0] & 0xffffff) == 0xff0000);
    CHECK(h.on(kSetRenderTarget, {ownBack, 0}) == 0);
    h.clear(0x0000ff);
    CHECK(h.on(kPresent, {0, 0, 0, 0}) == 0);
    CHECK(h.shown.size() == 40u * 20u && (h.shown[0] & 0xffffff) == 0x0000ff);
    // In another window the call names: the device's.
    CHECK(h.call(chain, kChainPresent, {0, 0, own, 0}) == 0);
    CHECK(h.shown.size() == 40u * 20u && (h.shown[0] & 0xffffff) == 0xff0000);
    CHECK(h.call(chain, kRelease, {}) == 0);
    CHECK(h.call(back, kRelease, {}) == 0);
    CHECK(h.call(ownBack, kRelease, {}) != 0xffffffffu);

    // Two back buffers taking turns, each drawn into and shown in turn.
    h.parameters({8, 4, h.desktop(), 2, 0, 2, other, 1, 0, 0, 0, 0, 0}); // FLIP
    CHECK(h.on(kCreateAdditionalSwapChain, {h.params, h.out}) == 0);
    const uint32_t two = h.cpu.read32(h.out);
    CHECK(h.call(two, kChainGetBackBuffer, {2, 0, h.out}) == kInvalidCall);
    for (const uint32_t color : {0x00ff00u, 0xffff00u}) {
        CHECK(h.call(two, kChainGetBackBuffer, {0, 0, h.out}) == 0);
        const uint32_t first = h.cpu.read32(h.out);
        CHECK(h.on(kSetRenderTarget, {first, 0}) == 0);
        h.clear(color);
        CHECK(h.call(two, kChainPresent, {0, 0, 0, 0}) == 0);
        CHECK(h.shownWidth == 30 && (h.shown[0] & 0xffffff) == color && (h.shown[9] & 0xffffff) == color);
        CHECK(h.call(first, kRelease, {}) != 0xffffffffu);
    }
    CHECK(h.call(two, kRelease, {}) == 0);
}

// Vertices processed into an XYZRHW buffer, as the fixed function and a
// vertex shader would draw them: on the screen, lit, their colours and
// coordinates copied or not, one outside left in clip space while CLIPPING
// is on; and drawn from it after.
void testProcessVertices(Threads threads) {
    Harness h(threads);
    h.fullScreen();
    constexpr uint32_t kFrom = 0x2 | 0x40 | 0x100; // XYZ, DIFFUSE, TEX1
    constexpr uint32_t kTo = 0x4 | 0x40 | 0x100;   // XYZRHW, DIFFUSE, TEX1
    constexpr uint32_t kSentinel = 0xdeadbeefu;
    const auto [source, from] = h.buffer(4 * 24, kFrom);
    const auto [dest, into] = h.buffer(5 * 28, kTo);
    const float places[4][3] = {{0, 0, 0.5f}, {1, 1, 0.5f}, {-0.5f, 0.5f, 0.25f}, {2, 0, 0.5f}};
    for (uint32_t i = 0; i < 4; ++i) {
        for (uint32_t k = 0; k < 3; ++k)
            h.cpu.write32(from + 24 * i + 4 * k, bits(places[i][k]));
        h.cpu.write32(from + 24 * i + 12, 0xff102030u + i);
        h.cpu.write32(from + 24 * i + 16, bits(0.25f * float(i)));
        h.cpu.write32(from + 24 * i + 20, bits(0.5f));
    }
    const auto fill = [&] {
        for (uint32_t i = 0; i < 5 * 7; ++i)
            h.cpu.write32(into + 4 * i, kSentinel);
    };
    const auto at = [&](uint32_t vertex, uint32_t word) { return h.cpu.read32(into + 28 * vertex + 4 * word); };
    const auto place = [&](uint32_t vertex, uint32_t word) { return real(at(vertex, word)); };

    CHECK(h.on(kProcessVertices, {0, 0, 3, dest, 0}) == kInvalidCall); // no stream yet
    CHECK(h.on(kSetStreamSource, {0, source, 24}) == 0);
    CHECK(h.on(kSetVertexShader, {kFrom}) == 0);
    CHECK(h.on(kProcessVertices, {0, 3, 3, dest, 0}) == kInvalidCall);   // past its end
    CHECK(h.on(kProcessVertices, {0, 0, 3, source, 0}) == kInvalidCall); // not XYZRHW
    CHECK(h.on(kProcessVertices, {0, 0, 0, dest, 0}) == kInvalidCall);
    fill();
    CHECK(h.on(kProcessVertices, {0, 1, 4, dest, 0}) == 0);
    CHECK(at(0, 0) == kSentinel);
    CHECK(place(1, 0) == 320 && place(1, 1) == 240 && place(1, 2) == 0.5f && place(1, 3) == 1);
    CHECK(place(2, 0) == 640 && place(2, 1) == 0);
    CHECK(place(3, 0) == 160 && place(3, 1) == 120 && place(3, 2) == 0.25f);
    CHECK(place(4, 0) == 2 && place(4, 1) == 0 && place(4, 3) == 1); // outside, so in clip space
    CHECK(at(3, 4) == 0xff102032u && place(3, 5) == 0.5f && place(3, 6) == 0.5f);
    h.state(kClipping, 0);
    CHECK(h.on(kProcessVertices, {3, 0, 1, dest, 0}) == 0);
    CHECK(place(0, 0) == 960 && place(0, 1) == 240);
    h.state(kClipping, 1);

    // D3DPV_DONOTCOPYDATA: the place alone, unlit; the colours too, lit
    // (by the material's ambient alone, in a light of 0x40 grey).
    fill();
    CHECK(h.on(kProcessVertices, {0, 0, 1, dest, 1}) == 0);
    CHECK(place(0, 0) == 320 && at(0, 4) == kSentinel && at(0, 5) == kSentinel);
    std::vector<uint32_t> material(17, 0);
    for (const size_t i : {3, 4, 5, 6, 7}) // diffuse's alpha, the ambient
        material[i] = bits(1);
    CHECK(h.on(kSetMaterial, {h.words(material)}) == 0);
    h.state(kAmbient, 0x404040);
    h.state(kLighting, 1);
    CHECK(h.on(kProcessVertices, {0, 0, 1, dest, 1}) == 0);
    CHECK(at(0, 4) == 0xff404040u && at(0, 5) == kSentinel);
    h.state(kLighting, 0);

    // Moved by the world matrix, as a draw would be.
    h.moved(0.5f);
    CHECK(h.on(kProcessVertices, {0, 0, 1, dest, 0}) == 0);
    CHECK(place(0, 0) == 480 && place(0, 1) == 240);
    h.moved(0);

    // Through a vertex shader: its position on the screen, its colour and coordinates.
    std::vector<uint32_t> shaded;
    for (const auto &[x, y] : {std::pair{0.5f, -0.5f}, {-1.0f, 1.0f}})
        for (const uint32_t w : {bits(x), bits(y), bits(0.5f), 0xff00ff00u, bits(0.75f), bits(0.125f)})
            shaded.push_back(w);
    const auto [shadedBuffer, shadedAt] = h.buffer(2 * 24, 0);
    for (uint32_t i = 0; i < shaded.size(); ++i)
        h.cpu.write32(shadedAt + 4 * i, shaded[i]);
    CHECK(h.on(kSetStreamSource, {0, shadedBuffer, 24}) == 0);
    CHECK(h.on(kSetVertexShader, {passingShader(h, true)}) == 0);
    fill();
    CHECK(h.on(kProcessVertices, {0, 2, 2, dest, 0}) == 0);
    CHECK(place(2, 0) == 480 && place(2, 1) == 360 && place(2, 2) == 0.5f && at(2, 4) == 0xff00ff00u);
    CHECK(place(2, 5) == 0.75f && place(2, 6) == 0.125f);
    CHECK(place(3, 0) == 0 && place(3, 1) == 0);

    // What's processed is drawn as it is.
    h.state(kClipping, 0);
    std::vector<uint32_t> big;
    for (const auto &[x, y] : {std::pair{-0.5f, -0.5f}, {0.5f, -0.5f}, {0.0f, 0.5f}})
        for (const uint32_t w : {bits(x), bits(y), bits(0.5f), 0xff0000ffu, 0u, 0u})
            big.push_back(w);
    for (uint32_t i = 0; i < big.size(); ++i)
        h.cpu.write32(from + 4 * i, big[i]);
    CHECK(h.on(kSetStreamSource, {0, source, 24}) == 0);
    CHECK(h.on(kSetVertexShader, {kFrom}) == 0);
    CHECK(h.on(kProcessVertices, {0, 0, 3, dest, 0}) == 0);
    h.clear(0);
    CHECK(h.on(kSetStreamSource, {0, dest, 28}) == 0);
    CHECK(h.on(kSetVertexShader, {kTo}) == 0);
    CHECK(h.on(kDrawPrimitive, {4, 0, 1}) == 0);
    CHECK(h.drawn(320, 240) == 0x0000ff && h.drawn(20, 20) == 0);
}

// The user clip planes: none said and none clipping without the switch;
// with it six, in the world for the fixed function and in clip space for a
// vertex shader, clipping triangles, lines and points.
void testClipPlanes(Threads threads) {
    for (const bool on : {false, true}) {
        Harness h(threads, on);
        h.fullScreen();
        const uint32_t caps = h.block(212);
        CHECK(h.on(kGetDeviceCaps, {caps}) == 0);
        CHECK(h.cpu.read32(caps + 4 * 41) == (on ? 6u : 0u)); // MaxUserClipPlanes
        const uint32_t plane = h.words({bits(1), 0, 0, 0});   // x >= 0
        CHECK(h.on(kSetClipPlane, {6, plane}) == (on ? kInvalidCall : 0));
        CHECK(h.on(kSetClipPlane, {0, plane}) == 0);
        const uint32_t back = h.block(16);
        CHECK(h.on(kGetClipPlane, {0, back}) == 0 && real(h.cpu.read32(back)) == 1);
        h.state(kClipPlaneEnable, 1);
        // The screen's left half, at clip x -0.25, is inside the plane only if nothing clips.
        const auto left = [&] { return h.drawn(240, 240) != 0; };
        const auto right = [&] { return h.drawn(400, 240) != 0; };
        // A square over the whole screen, of XYZ and a colour.
        const auto square = [&](uint32_t shader) {
            std::vector<uint32_t> v;
            for (const auto &[x, y] : {std::pair{-1.0f, 1.0f}, {1.0f, 1.0f}, {-1.0f, -1.0f}, {1.0f, -1.0f}})
                for (const uint32_t w : {bits(x), bits(y), bits(0.5f), 0xffffffffu})
                    v.push_back(w);
            h.clear(0);
            CHECK(h.on(kSetVertexShader, {shader}) == 0);
            CHECK(h.on(kDrawPrimitiveUP, {5, 2, h.words(v), 16}) == 0);
        };
        square(0x42);
        CHECK(left() != on && right());
        // In the world: the view moved a quarter of the screen right, the plane is too.
        h.moved(0.5f, 2);
        square(0x42);
        CHECK(right() != on && h.drawn(600, 240) != 0);
        // A vertex shader's, in clip space, whatever the world matrix.
        square(passingShader(h, false));
        CHECK(left() != on && right());
        h.moved(0, 2);
        // Off again, it doesn't clip.
        h.state(kClipPlaneEnable, 0);
        square(0x42);
        CHECK(left() && right());
        h.state(kClipPlaneEnable, 1);

        // A line across the screen, and two points either side.
        std::vector<uint32_t> line;
        for (const float x : {-0.9f, 0.9f})
            for (const uint32_t w : {bits(x), bits(0), bits(0.5f), 0xffffffffu})
                line.push_back(w);
        h.clear(0);
        CHECK(h.on(kSetVertexShader, {0x42}) == 0);
        CHECK(h.on(kDrawPrimitiveUP, {2, 1, h.words(line), 16}) == 0);
        CHECK((h.drawn(100, 240) != 0) != on && h.drawn(540, 240) != 0);
        std::vector<uint32_t> points;
        for (const float x : {-0.5f, 0.5f})
            for (const uint32_t w : {bits(x), bits(0), bits(0.5f), 0xffffffffu})
                points.push_back(w);
        h.clear(0);
        h.state(154, bits(4)); // POINTSIZE
        CHECK(h.on(kDrawPrimitiveUP, {1, 2, h.words(points), 16}) == 0);
        CHECK((h.drawn(160, 240) != 0) != on && h.drawn(480, 240) != 0);
    }
}

template<void (*Test)(Threads)>
void onBoth(const std::filesystem::path &) {
    Test(Threads::kOne);
    gfx::setComputeFactory(makeSdlCompute);
    Test(Threads::kGpu);
    gfx::setComputeFactory(nullptr);
}

const test::Suite kSuite("common.unit.direct3d8_gaps", {
                                                           {"swap chains", onBoth<testSwapChains>},
                                                           {"process vertices", onBoth<testProcessVertices>},
                                                           {"clip planes", onBoth<testClipPlanes>},
                                                       });

} // namespace
