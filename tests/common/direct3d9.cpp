// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Direct3D 9's recording device (docs/common/x86/direct3d9.md), called as
// a program calls it: found by LoadLibrary in the system folder, its
// adapter's answers, a device's resources and their pitches, and the calls
// a frame records.
//
//   reluva-tests common.unit.direct3d9

#include "emulation/x86/directx/d3d9.h"

#include "tests/common/com_program.h"
#include "tests/support/test.h"

#include <array>
#include <bit>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;

namespace {

constexpr uint32_t kInvalidCall = 0x8876086cu;
constexpr uint32_t kNotAvailable = 0x8876086au;
constexpr uint32_t kHal = 1;
// D3DFORMAT
constexpr uint32_t kA8R8G8B8 = 21;
constexpr uint32_t kX8R8G8B8 = 22;
constexpr uint32_t kR5G6B5 = 23;
constexpr uint32_t kD24S8 = 75;
constexpr uint32_t kIndex16 = 101;
constexpr uint32_t kDxt1 = 0x31545844;
constexpr uint32_t kDxt5 = 0x35545844;

struct Program : test::ComProgram {
    x86::Direct3d9 d3d{process};

    Program() {
        process.screenWidth = 1024, process.screenHeight = 768, process.screenBits = 32;
        process.provideXpCalls(); // LoadLibraryW
    }

    uint32_t create(uint32_t version = 32) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.standIn("d3d9.dll", "Direct3DCreate9"), {version}, r));
        return r;
    }
    uint32_t out() { return memory(4); }
    uint32_t read(uint32_t at) const { return cpu.read32(at); }
    // A windowed device of 320 x 240 in the desktop's format, a D24S8 depth buffer with it.
    uint32_t device(uint32_t direct3d) {
        const uint32_t params = memory(56);
        const uint32_t words[14] = {320, 240, 0, 1, 0, 0, 1, 0, 1, 1, kD24S8, 0, 0, 0};
        for (uint32_t i = 0; i < 14; ++i)
            cpu.write32(params + 4 * i, words[i]);
        const uint32_t made = out();
        CHECK(call(direct3d, "CreateDevice", {0, kHal, 0, 0x40, params, made}) == 0); // HARDWARE_VERTEXPROCESSING
        CHECK(read(params + 8) == kX8R8G8B8); // the format it took, written back
        return read(made);
    }
};

void testLoading() {
    Program p;
    // By the system folder's path, as Star Trek: Legacy asks (0x66c2c4), and by its name.
    const auto load = [&](const std::u16string &name) {
        const uint32_t at = p.memory(uint32_t(name.size() * 2 + 2));
        for (size_t i = 0; i < name.size(); ++i)
            p.cpu.write16(at + uint32_t(2 * i), name[i]);
        uint32_t handle = 0;
        CHECK(!p.cpu.call(p.process.provided("KERNEL32.dll", "LoadLibraryW"), {at}, handle));
        return handle;
    };
    const uint32_t byPath = load(u"C:\\WINDOWS\\SYSTEM\\d3d9.dll");
    CHECK(byPath != 0);
    CHECK(load(u"d3d9.dll") == byPath && load(u"c:\\windows\\system32\\D3D9.DLL") == byPath);
    CHECK(load(u"C:\\GAME\\d3d9.dll") == 0);
    const uint32_t name = p.memory(16);
    p.cpu.writeString(name, "Direct3DCreate9", 16);
    uint32_t found = 0;
    CHECK(!p.cpu.call(p.process.provided("KERNEL32.dll", "GetProcAddress"), {byPath, name}, found));
    CHECK(found == p.process.standIn("d3d9.dll", "Direct3DCreate9"));
}

void testAdapter() {
    Program p;
    CHECK(p.create(31) == 0);
    const uint32_t d3d = p.create();
    CHECK(d3d != 0 && p.interfaceOf(d3d) == "IDirect3D9");
    CHECK(p.call(d3d, "GetAdapterCount", {}) == 1);
    const uint32_t id = p.memory(1100);
    CHECK(p.call(d3d, "GetAdapterIdentifier", {0, 0, id}) == 0);
    CHECK(p.cpu.string(id + 512).find("Reluva") != std::string::npos); // Description
    CHECK(p.call(d3d, "GetAdapterIdentifier", {1, 0, id}) == kInvalidCall);
    const uint32_t modes = p.call(d3d, "GetAdapterModeCount", {0, kX8R8G8B8});
    CHECK(modes > 1 && p.call(d3d, "GetAdapterModeCount", {0, kA8R8G8B8}) == 0);
    const uint32_t mode = p.memory(16);
    CHECK(p.call(d3d, "EnumAdapterModes", {0, kX8R8G8B8, 0, mode}) == 0);
    CHECK(p.read(mode) == 640 && p.read(mode + 4) == 480 && p.read(mode + 12) == kX8R8G8B8);
    CHECK(p.call(d3d, "EnumAdapterModes", {0, kX8R8G8B8, modes, mode}) == kInvalidCall);

    // The formats Star Trek: Legacy asks of it (0x66d1be, 0x66c8de, 0x45b671).
    CHECK(p.call(d3d, "CheckDeviceType", {0, kHal, kX8R8G8B8, kX8R8G8B8, 0}) == 0);
    CHECK(p.call(d3d, "CheckDeviceType", {0, kHal, kX8R8G8B8, kR5G6B5, 1}) == kNotAvailable); // not the desktop's
    CHECK(p.call(d3d, "CheckDeviceFormat", {0, kHal, kX8R8G8B8, 2, 1, kD24S8}) == 0);         // DEPTHSTENCIL, SURFACE
    CHECK(p.call(d3d, "CheckDeviceFormat", {0, kHal, kX8R8G8B8, 0, 3, kDxt5}) == 0);          // a texture
    CHECK(p.call(d3d, "CheckDeviceFormat", {0, kHal, kX8R8G8B8, 0, 3, 0x4c4c4c4c}) == kNotAvailable);
    CHECK(p.call(d3d, "CheckDepthStencilMatch", {0, kHal, kX8R8G8B8, kX8R8G8B8, kD24S8}) == 0);

    const uint32_t caps = p.memory(304);
    CHECK(p.call(d3d, "GetDeviceCaps", {0, kHal, caps}) == 0);
    CHECK(p.read(caps + 12) & 0x20000000);                                         // Caps2: DYNAMICTEXTURES (0x45b61f)
    CHECK((p.read(caps + 36) & 0x20000) && p.read(caps + 108) == 16);              // anisotropy, at most 16 (0x5660ac)
    CHECK(p.read(caps + 152) == 8);                                                // MaxSimultaneousTextures (0x56609e)
    CHECK(p.read(caps + 196) == 0xfffe0300u && p.read(caps + 204) == 0xffff0300u); // shader model 3
    CHECK(p.call(d3d, "GetDeviceCaps", {0, 2, caps}) == kNotAvailable);            // no reference rasterizer
}

void testResources() {
    Program p;
    const uint32_t device = p.device(p.create());
    CHECK(p.interfaceOf(device) == "IDirect3DDevice9");
    CHECK(p.d3d.totals().devices == 1);

    // A full chain of 64 x 32: 7 levels, each row's pitch its own.
    const uint32_t made = p.out();
    CHECK(p.call(device, "CreateTexture", {64, 32, 0, 0, kA8R8G8B8, 1, made, 0}) == 0);
    const uint32_t texture = p.read(made);
    CHECK(p.call(texture, "GetLevelCount", {}) == 7 && p.call(texture, "GetType", {}) == 3);
    const uint32_t desc = p.memory(32);
    CHECK(p.call(texture, "GetLevelDesc", {2, desc}) == 0);
    CHECK(p.read(desc) == kA8R8G8B8 && p.read(desc + 24) == 16 && p.read(desc + 28) == 8);
    const uint32_t locked = p.memory(8);
    CHECK(p.call(texture, "LockRect", {1, locked, 0, 0}) == 0);
    CHECK(p.read(locked) == 128);
    const uint32_t bits = p.read(locked + 4);
    p.cpu.write32(bits + 128 * 3 + 4 * 5, 0x12345678);
    CHECK(p.call(texture, "LockRect", {1, locked, 0, 0}) == kInvalidCall); // locked already
    CHECK(p.call(texture, "UnlockRect", {1}) == 0 && p.call(texture, "UnlockRect", {1}) == kInvalidCall);
    // A rectangle's lock starts at its corner; the surface is the level's own memory.
    const uint32_t rect = p.memory(16);
    p.cpu.write32(rect, 5), p.cpu.write32(rect + 4, 3), p.cpu.write32(rect + 8, 6), p.cpu.write32(rect + 12, 4);
    const uint32_t surface = p.out();
    CHECK(p.call(texture, "GetSurfaceLevel", {1, surface}) == 0);
    CHECK(p.call(p.read(surface), "LockRect", {locked, rect, 0}) == 0);
    CHECK(p.read(p.read(locked + 4)) == 0x12345678);
    CHECK(p.call(p.read(surface), "UnlockRect", {}) == 0);
    CHECK(p.call(p.read(surface), "Release", {}) == 0);
    CHECK(p.call(texture, "GetSurfaceLevel", {1, surface}) == 0 && p.call(p.read(surface), "Release", {}) == 0);
    CHECK(p.call(texture, "Release", {}) == 0);

    // DXT1 rows of blocks: 16 blocks of 8 bytes across 64 texels, and a
    // level smaller than a block one block.
    CHECK(p.call(device, "CreateTexture", {64, 64, 0, 0, kDxt1, 1, made, 0}) == 0);
    const uint32_t dxt = p.read(made);
    CHECK(p.call(dxt, "LockRect", {0, locked, 0, 0}) == 0 && p.read(locked) == 128);
    CHECK(p.call(dxt, "UnlockRect", {0}) == 0);
    CHECK(p.call(dxt, "LockRect", {6, locked, 0, 0}) == 0 && p.read(locked) == 8);
    CHECK(p.call(dxt, "UnlockRect", {6}) == 0);

    // A volume's slices, and a cube's faces.
    CHECK(p.call(device, "CreateVolumeTexture", {8, 4, 2, 1, 0, kX8R8G8B8, 1, made, 0}) == 0);
    const uint32_t volume = p.read(made);
    const uint32_t box = p.memory(12);
    CHECK(p.call(volume, "LockBox", {0, box, 0, 0}) == 0 && p.read(box) == 32 && p.read(box + 4) == 128);
    CHECK(p.call(volume, "UnlockBox", {0}) == 0);
    CHECK(p.call(device, "CreateCubeTexture", {16, 0, 0, kA8R8G8B8, 1, made, 0}) == 0);
    const uint32_t cube = p.read(made);
    CHECK(p.call(cube, "GetLevelCount", {}) == 5);
    CHECK(p.call(cube, "LockRect", {5, 0, locked, 0, 0}) == 0 && p.read(locked) == 64);
    CHECK(p.call(cube, "LockRect", {6, 0, locked, 0, 0}) == kInvalidCall);
    CHECK(p.call(cube, "UnlockRect", {5, 0}) == 0);

    // Buffers: a lock's pointer at its offset, and their descriptions.
    CHECK(p.call(device, "CreateVertexBuffer", {96, 0x8, 0x2, 1, made, 0}) == 0); // WRITEONLY, XYZ
    const uint32_t vertices = p.read(made);
    const uint32_t data = p.out();
    CHECK(p.call(vertices, "Lock", {16, 32, data, 0}) == 0);
    const uint32_t first = p.read(data);
    CHECK(p.call(vertices, "Unlock", {}) == 0 && p.call(vertices, "Lock", {0, 0, data, 0}) == 0);
    CHECK(p.read(data) + 16 == first && p.call(vertices, "Unlock", {}) == 0);
    CHECK(p.call(vertices, "Lock", {80, 32, data, 0}) == kInvalidCall); // past its end
    const uint32_t bufferDesc = p.memory(24);
    CHECK(p.call(vertices, "GetDesc", {bufferDesc}) == 0);
    CHECK(p.read(bufferDesc + 16) == 96 && p.read(bufferDesc + 20) == 0x2);
    CHECK(p.call(device, "CreateIndexBuffer", {12, 0, kIndex16, 1, made, 0}) == 0);
    CHECK(p.d3d.totals().textures == 2 && p.d3d.totals().volumeTextures == 1 && p.d3d.totals().cubeTextures == 1);
    CHECK(p.d3d.totals().vertexBuffers == 1 && p.d3d.totals().indexBuffers == 1);

    // The back buffer and the depth buffer made with the device.
    CHECK(p.call(device, "GetBackBuffer", {0, 0, 0, surface}) == 0);
    CHECK(p.call(p.read(surface), "GetDesc", {desc}) == 0);
    CHECK(p.read(desc) == kX8R8G8B8 && p.read(desc + 8) == 1 && p.read(desc + 24) == 320); // RENDERTARGET
    CHECK(p.call(device, "GetDepthStencilSurface", {surface}) == 0);
    CHECK(p.call(p.read(surface), "GetDesc", {desc}) == 0 && p.read(desc) == kD24S8);
}

void testRecording() {
    Program p;
    const uint32_t device = p.device(p.create());
    // Drawing outside a scene isn't, and isn't recorded as a draw.
    const uint32_t triangle = p.memory(36);
    CHECK(p.call(device, "DrawPrimitiveUP", {4, 1, triangle, 12}) == kInvalidCall);
    CHECK(p.call(device, "BeginScene", {}) == 0 && p.call(device, "BeginScene", {}) == kInvalidCall);
    const uint32_t matrix = p.memory(64);
    for (uint32_t i = 0; i < 16; ++i)
        p.cpu.write32(matrix + 4 * i, std::bit_cast<uint32_t>(float(i)));
    CHECK(p.call(device, "SetTransform", {256, matrix}) == 0); // D3DTS_WORLD
    CHECK(p.call(device, "SetRenderState", {7, 0}) == 0);      // ZENABLE
    CHECK(p.call(device, "Clear", {0, 0, 1, 0xff000080u, std::bit_cast<uint32_t>(1.0f), 0}) == 0);
    CHECK(p.call(device, "DrawPrimitiveUP", {4, 1, triangle, 12}) == 0); // a TRIANGLELIST
    CHECK(p.call(device, "EndScene", {}) == 0);

    // What a state reads back is what was set.
    const uint32_t value = p.out();
    CHECK(p.call(device, "GetRenderState", {7, value}) == 0 && p.read(value) == 0);
    CHECK(p.call(device, "GetRenderState", {27, value}) == 0 && p.read(value) == 0); // ALPHABLENDENABLE's default

    uint32_t frames = 0;
    p.d3d.presented = [&](const x86::Direct3d9::Frame &f) {
        ++frames;
        CHECK(f.draws == 1 && f.primitives == 1 && f.clears == 1);
    };
    CHECK(p.d3d.frame().calls.size() >= 6);
    CHECK(p.call(device, "Present", {0, 0, 0, 0}) == 0);
    CHECK(frames == 1 && p.d3d.totals().frames == 1 && p.d3d.frame().calls.empty());
    const x86::Direct3d9::Frame &last = p.d3d.lastFrame();
    bool transform = false;
    bool drawn = false;
    for (const x86::Direct3d9::Call &c : last.calls) {
        if (c.method == "SetTransform") {
            transform = c.args.size() == 2 && c.args[0] == 256 && c.data.size() == 64 &&
                        std::bit_cast<float>(uint32_t(c.data[60] | c.data[61] << 8 | c.data[62] << 16 |
                                                      uint32_t(c.data[63]) << 24)) == 15.0f;
        }
        drawn = drawn || (c.method == "DrawPrimitiveUP" && c.data.size() == 36);
    }
    CHECK(transform && drawn && last.calls.back().method == "Present");
    CHECK(p.d3d.totals().draws == 1 && p.d3d.totals().primitives == 1);

    // A state block puts back what it captured.
    const uint32_t block = p.out();
    CHECK(p.call(device, "CreateStateBlock", {1, block}) == 0); // D3DSBT_ALL
    CHECK(p.call(device, "SetRenderState", {7, 1}) == 0);
    CHECK(p.call(p.read(block), "Apply", {}) == 0);
    CHECK(p.call(device, "GetRenderState", {7, value}) == 0 && p.read(value) == 0);

    // A query is done at once: an event's answer TRUE.
    const uint32_t query = p.out();
    CHECK(p.call(device, "CreateQuery", {8, query}) == 0); // D3DQUERYTYPE_EVENT
    CHECK(p.call(p.read(query), "Issue", {1}) == 0);
    CHECK(p.call(p.read(query), "GetData", {value, 4, 1}) == 0 && p.read(value) == 1);
    CHECK(p.call(device, "CreateQuery", {9, 0}) == 0); // OCCLUSION, asked whether it's there
    CHECK(p.d3d.record(device, {"ID3DXEffect::Begin", {0}, {}, "effect 1: Technique"}));
    CHECK(!p.d3d.record(0x1000, {"ID3DXEffect::Begin", {0}, {}, ""}));
    CHECK(p.d3d.frame().calls.back().text == "effect 1: Technique");
}

// Full screen, the device's window covers the display, unless the program
// asked for its windows to be left alone (NOWINDOWCHANGES); a game reads
// its pointer within the window's client area (Star Trek: Legacy, 0x4cd379).
void testFullScreen() {
    Program p;
    const uint32_t d3d = p.create();
    uint32_t r = 0;
    auto user = [&](const char *name, const std::vector<uint32_t> &args) {
        CHECK(!p.cpu.call(p.process.provided("USER32.dll", name), args, r));
        return r;
    };
    const uint32_t proc = p.cpu.addNative("test!Proc", [](x86::Cpu &c) {
        c.reg[x86::Cpu::EAX] = c.arg(1) == 0x81 ? 1 : 0; // WM_NCCREATE goes on
        return 16u;
    });
    const uint32_t name = p.memory(8);
    p.cpu.writeString(name, "Game", 8);
    const uint32_t wc = p.memory(40);
    p.cpu.write32(wc + 4, proc);
    p.cpu.write32(wc + 36, name);
    CHECK(user("RegisterClassA", {wc}) != 0);
    for (const uint32_t behavior : {0x40u, 0x840u}) {
        const uint32_t window = user("CreateWindowExA", {0, name, 0, 0x80000000u, 100, 50, 648, 507, 0, 0, 0, 0});
        const uint32_t params = p.memory(56);
        const uint32_t words[14] = {1024, 768, kX8R8G8B8, 1, 0, 0, 1, 0, 0, 1, kD24S8, 0, 0, 0};
        for (uint32_t i = 0; i < 14; ++i)
            p.cpu.write32(params + 4 * i, words[i]);
        const uint32_t made = p.out();
        CHECK(p.call(d3d, "CreateDevice", {0, kHal, window, behavior, params, made}) == 0);
        CHECK(p.process.screenWidth == 1024 && p.process.screenHeight == 768);
        const auto area = p.process.clientArea(window);
        CHECK(area.has_value());
        if (behavior & 0x800)
            CHECK((area == std::array<int, 4>{100, 50, 648, 507}));
        else
            CHECK((area == std::array<int, 4>{0, 0, 1024, 768}));
    }
}

} // namespace

static const test::Suite kSuite("common.unit.direct3d9",
                                {
                                    {"loading", [](const std::filesystem::path &) { testLoading(); }},
                                    {"adapter", [](const std::filesystem::path &) { testAdapter(); }},
                                    {"resources", [](const std::filesystem::path &) { testResources(); }},
                                    {"recording", [](const std::filesystem::path &) { testRecording(); }},
                                    {"full screen", [](const std::filesystem::path &) { testFullScreen(); }},
                                });
