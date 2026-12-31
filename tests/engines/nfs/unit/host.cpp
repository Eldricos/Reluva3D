// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the games' programs are given in the x86 emulator: force feedback,
// the sound, THRASH's DLLs told apart, THRASH's fog, Direct3D look and blending (NFS
// III's), and the keyboard hook, drawing into a flipping pair's front and
// the joystick count NFS II SE's program needs, and files' versions.
//
//   reluva-tests nfs.unit.host

#include "common/maths.h"
#include "common/version_resource.h"
#include "engines/nfs/host/game_host.h"
#include "engines/nfs/nfs3/render/thrash_gpu.h"
#include "tests/engines/nfs/fixtures.h"
#include "tests/support/pe_writer.h"

#include <chrono>
#include <thread>

using namespace reluva::nfs::testing;
using reluva::nfs::nfs3::NativeThrash;
using reluva::nfs::nfs3::ThrashFrame;

namespace {

// The game's 2D in THRASH's lists (ThrashGpu::flatPicture): a 32x16
// picture laid on a quad at a texel a pixel is, mirrored too; stretched
// 2%, slanted, turned or with its corners' 1/w apart, it isn't; a
// triangle under half a pixel says nothing either way.
void testFlatPicture() {
    using reluva::nfs::nfs3::ThrashGpu;
    const auto quad = [](float x0, float y0, float x1, float y1, float u0, float u1, float rhw2 = 1.0f / 65536) {
        const float rhw = 1.0f / 65536;
        const ThrashFrame::Vertex a{x0, y0, 0, rhw, 0xffffffff, u0, 0};
        const ThrashFrame::Vertex b{x1, y0, 0, rhw, 0xffffffff, u1, 0};
        const ThrashFrame::Vertex c{x1, y1, 0, rhw2, 0xffffffff, u1, 1};
        const ThrashFrame::Vertex d{x0, y1, 0, rhw, 0xffffffff, u0, 1};
        return std::vector<ThrashFrame::Vertex>{a, b, c, a, c, d};
    };
    const auto flat = [](const std::vector<ThrashFrame::Vertex> &v) {
        return ThrashGpu::flatPicture(v.data(), uint32_t(v.size()), 32, 16);
    };
    CHECK(flat(quad(100, 50, 132, 66, 0, 1)));
    CHECK(flat(quad(100, 50, 132, 66, 1, 0)));
    CHECK(!flat(quad(100, 50, 132.64f, 66, 0, 1)));
    CHECK(!flat(quad(100, 50, 164, 82, 0, 1)));
    CHECK(!flat(quad(100, 50, 132, 66, 0, 1, 1.0f / 1024)));
    std::vector<ThrashFrame::Vertex> slanted = quad(100, 50, 132, 66, 0, 1);
    slanted[1].x += 4, slanted[2].x += 4, slanted[4].x += 4;
    CHECK(!flat(slanted));
    // Turned a quarter: u down the screen, v across it.
    std::vector<ThrashFrame::Vertex> turned = quad(100, 50, 116, 82, 0, 1);
    for (ThrashFrame::Vertex &v : turned)
        std::swap(v.u, v.v);
    CHECK(!flat(turned));
    std::vector<ThrashFrame::Vertex> withSliver = quad(100, 50, 132, 66, 0, 1);
    withSliver.insert(withSliver.end(), {withSliver[0], withSliver[0], withSliver[1]});
    CHECK(flat(withSliver));
    CHECK(!flat({withSliver.begin() + 6, withSliver.end()}));
}

// THRASH's fog as voodoo2a.dll has Glide draw it (thrash.md, Fog).
void testThrashFog() {
    CHECK(glideFog(0, 5) == 0);
    CHECK(std::fabs(glideFog(52428.8f, 5) - 1) < 1e-4f);
    CHECK(std::fabs(glideFog(1, 5) - (1 - maths::exp(-0.2f))) < 1e-4f);
    CHECK(glideFog(100, 500) < glideFog(1000, 500));
    CHECK(glideFog(1000, 0) == 0);

    // Triangles over pixel (10, 10), black, at the w given; red fog of 5.
    x86::Cpu cpu(1u << 21);
    const uint32_t target = 0x10000;
    const uint32_t verts = 0x1000;
    NativeThrash t(cpu);
    t.setTarget(target, 640 * 2, 640, 480);
    auto put = [&](int i, float x, float y, float w) {
        const float f[4] = {x, y, 0.5f, 1 / w};
        std::memcpy(cpu.memory().data() + verts + 32 * i, f, 16);
        const uint32_t black = 0xff000000u;
        std::memcpy(cpu.memory().data() + verts + 32 * i + 16, &black, 4);
    };
    auto draw = [&](float w) {
        put(0, 0, 0, w);
        put(1, 40, 0, w);
        put(2, 0, 40, w);
        t.triangle(verts, verts + 32, verts + 64);
        uint16_t p;
        std::memcpy(&p, cpu.memory().data() + target + 10 * 1280 + 10 * 2, 2);
        return p;
    };
    t.setState(0xf, 0xffff0000u);
    t.setState(0xe, 5);
    CHECK(draw(50000) == 0xf800);  // all fog
    const uint16_t near = draw(1); // 18% of it, by entry 0 of the table
    CHECK((near >> 11) >= 4 && (near >> 11) <= 6 && (near & 0x7ff) == 0);
    t.setState(0x15, 0);
    CHECK(draw(50000) == 0); // off
    t.setState(0x15, 4);
    CHECK(draw(50000) == 0xf800); // on again, with the table it had
    t.setState(0xe, 0);
    CHECK(draw(50000) == 0);

    // Dithered to 5:6:5 as Glide does (state 5, on from the start): a
    // 4x4 block of grey 100 averages 100 in red (12.15 of 31 steps), where
    // truncation gives 12 steps (98.7) everywhere; state 5 = 0 truncates.
    {
        auto grey = [&](uint32_t colour) {
            for (int i = 0; i < 3; ++i)
                std::memcpy(cpu.memory().data() + verts + 32 * i + 16, &colour, 4);
            t.triangle(verts, verts + 32, verts + 64);
            float sum = 0;
            int distinct = 0;
            int last = -1;
            for (int y = 4; y < 8; ++y)
                for (int x = 4; x < 8; ++x) {
                    uint16_t p;
                    std::memcpy(&p, cpu.memory().data() + target + y * 1280 + x * 2, 2);
                    sum += float(p >> 11);
                    distinct += int(p >> 11) != last && last >= 0 ? 1 : 0;
                    last = int(p >> 11);
                }
            return std::make_pair(sum / 16, distinct);
        };
        put(0, 0, 0, 1);
        put(1, 40, 0, 1);
        put(2, 0, 40, 1);
        const auto dithered = grey(0xff646464u);
        CHECK(std::fabs(dithered.first - 100.0f * 31 / 255) < 0.07f && dithered.second > 0);
        t.setState(0x5, 0);
        const auto plain = grey(0xff646464u);
        CHECK(plain.first == 12 && plain.second == 0);
        t.setState(0x5, 1);
    }

    // Recorded for the GPU, a batch carries its fog.
    t.setState(0xe, 250);
    t.setRecording(true);
    draw(100);
    const ThrashFrame frame = t.takeFrame();
    CHECK(frame.batches.size() == 1 && frame.batches[0].fog == 250 && frame.batches[0].fogColour == 0xff0000);
}

// THRASH drawn as d3da.dll's Direct3D device draws (thrash.md, d3da's
// device defaults): bilinear filtering, state 7 picking point sampling or
// bilinear, no dithering whatever state 5 says.
void testThrashDirect3D() {
    x86::Cpu cpu(1u << 21);
    const uint32_t target = 0x10000;
    const uint32_t verts = 0x1000;
    const uint32_t texels = 0x2000;
    // A 2x2 5:6:5 checker: black, white / white, black.
    const uint16_t checker[4] = {0x0000, 0xffff, 0xffff, 0x0000};
    std::memcpy(cpu.memory().data() + texels, checker, sizeof checker);
    // A 40x40 quad from (0, 0), white, the texture once across it.
    auto corner = [&](int i, float x, float y) {
        const float f[4] = {x, y, 0.5f, 1};
        std::memcpy(cpu.memory().data() + verts + 32 * i, f, 16);
        const uint32_t white = 0xffffffffu;
        std::memcpy(cpu.memory().data() + verts + 32 * i + 16, &white, 4);
        const float uv[2] = {x / 40, y / 40};
        std::memcpy(cpu.memory().data() + verts + 32 * i + 24, uv, 8);
    };
    corner(0, 0, 0);
    corner(1, 40, 0);
    corner(2, 40, 40);
    corner(3, 0, 40);
    auto red = [&](NativeThrash &t, int x, int y) {
        t.quad(verts, verts + 32, verts + 64, verts + 96);
        uint16_t p;
        std::memcpy(&p, cpu.memory().data() + target + y * 1280 + x * 2, 2);
        return int(p >> 11);
    };
    auto setUp = [&](NativeThrash &t) {
        t.setTarget(target, 640 * 2, 640, 480);
        t.talloc(7, 2, 2, 4);
        t.tupdate(7, texels, 0);
        t.setState(0x1, 7);
        t.setState(0xd, 0); // clamped
    };
    {
        // The 3dfx look: bilinear, as voodoo2a.dll asks for itself after
        // setvideomode (thrash.md, Texture filtering); the game's state 7
        // changes nothing (voodoo2a's own dithering mixes the grey).
        NativeThrash t(cpu);
        setUp(t);
        CHECK(!t.direct3D());
        const int grey = red(t, 20, 20);
        CHECK(grey >= 14 && grey <= 16);
        t.setState(0x7, 0);
        CHECK(red(t, 20, 20) == grey);
    }
    {
        // Held point-sampled (texturefilter=point): state 7 still changes nothing.
        NativeThrash t(cpu);
        t.setPointSampled(true);
        t.setDirect3D(false);
        setUp(t);
        CHECK(red(t, 20, 20) == 0 && red(t, 10, 20) == 31);
        t.setState(0x7, 1);
        CHECK(red(t, 20, 20) == 0);
    }
    {
        NativeThrash t(cpu);
        t.setDirect3D(true);
        setUp(t);
        // At the texture's centre the four texels mix to grey, about half
        // (127 of 255: 15 of 31 truncated, no dither); by the clamped edges
        // only one texel is reached, (0, 0) at pixel (9, 9), (1, 0) at (30, 9).
        CHECK(red(t, 20, 20) == 15);
        CHECK(red(t, 9, 9) == 0 && red(t, 30, 9) == 31);
        // State 7: 0 point-sampled (d3da's TEXTUREMAG/MIN NEAREST), 1 bilinear.
        t.setState(0x7, 0);
        CHECK(red(t, 20, 20) == 0);
        t.setState(0x7, 2); // not one d3da knows: unchanged
        CHECK(red(t, 20, 20) == 0);
        t.setState(0x7, 1);
        CHECK(red(t, 20, 20) == 15);
        // No dithering, state 5 or not: a flat grey stays one value.
        t.setState(0x1, 0);
        t.setState(0x5, 1);
        for (int i = 0; i < 4; ++i) {
            const uint32_t grey = 0xff646464u;
            std::memcpy(cpu.memory().data() + verts + 32 * i + 16, &grey, 4);
        }
        int first = -1;
        bool flat = true;
        for (int y = 4; y < 8; ++y)
            for (int x = 4; x < 8; ++x) {
                const int r = red(t, x, y);
                flat = flat && (first < 0 || r == first);
                first = r;
            }
        CHECK(flat && first == 12);
        // Recorded for the GPU, a batch carries its filter.
        t.setState(0x1, 7);
        t.setRecording(true);
        t.quad(verts, verts + 32, verts + 64, verts + 96);
        t.setState(0x7, 0);
        t.quad(verts, verts + 32, verts + 64, verts + 96);
        const ThrashFrame frame = t.takeFrame();
        CHECK(frame.batches.size() == 2 && frame.batches[0].filter == 1 && frame.batches[1].filter == 0);
    }
    {
        // Without it, batches leave the filter to the page.
        NativeThrash t(cpu);
        setUp(t);
        t.setRecording(true);
        t.quad(verts, verts + 32, verts + 64, verts + 96);
        const ThrashFrame frame = t.takeFrame();
        CHECK(frame.batches.size() == 1 && frame.batches[0].filter == -1);
    }
}

// THRASH's blend modes in the software rasterizer, as the GPU's drawing
// (thrash_gpu.cpp) and softtria do them (thrash.md, Blend modes): while
// blending is on (state 0xa) state 0x68's mode applies to opaque pixels
// too, so an added pixel of alpha 255 is added in full; with blending off,
// or in mode 0, an opaque pixel replaces what's there.
void testThrashBlend() {
    x86::Cpu cpu(1u << 21);
    const uint32_t target = 0x10000;
    const uint32_t verts = 0x1000;
    NativeThrash t(cpu);
    t.setTarget(target, 640 * 2, 640, 480);
    t.setState(0x5, 0); // no dither: exact 5:6:5 steps
    // A triangle over pixel (10, 10) in one colour; the pixel's red, of 31.
    auto draw = [&](uint32_t argb) {
        const float at[3][2] = {{0, 0}, {40, 0}, {0, 40}};
        for (int i = 0; i < 3; ++i) {
            const float f[4] = {at[i][0], at[i][1], 0.5f, 1};
            std::memcpy(cpu.memory().data() + verts + 32 * i, f, 16);
            std::memcpy(cpu.memory().data() + verts + 32 * i + 16, &argb, 4);
        }
        t.triangle(verts, verts + 32, verts + 64);
        uint16_t p;
        std::memcpy(&p, cpu.memory().data() + target + 10 * 1280 + 10 * 2, 2);
        return int(p >> 11);
    };
    auto base = [&] {
        t.setState(0xa, 0);
        return draw(0xff404040u); // red 64: 8 of 31 (64 >> 3), read back as 65
    };
    CHECK(base() == 8);
    // Added, opaque: 65 + 64 = 129, 16 of 31 (the old drawing replaced it: 8).
    t.setState(0xa, 2);
    t.setState(0x68, 1);
    CHECK(draw(0xff404040u) == 16);
    // Added, alpha 128: 65 + 32 = 97, 12 of 31.
    CHECK(base() == 8);
    t.setState(0xa, 2);
    CHECK(draw(0x80404040u) == 12);
    // Mode 2 (zero, inverse source alpha) at alpha 255: black.
    CHECK(base() == 8);
    t.setState(0xa, 2);
    t.setState(0x68, 2);
    CHECK(draw(0xff404040u) == 0);
    // Blending off: an opaque pixel replaces, whatever 0x68 says.
    CHECK(base() == 8);
    t.setState(0x68, 1);
    CHECK(draw(0xffc0c0c0u) == 24);
    // Mode 0, on: opaque replaces, translucent mixes.
    t.setState(0xa, 2);
    t.setState(0x68, 0);
    CHECK(draw(0xff404040u) == 8);
}

// DirectInput effects as the game would set them, in a little memory of
// their own: DIEFFECT read, and what playing effects add up to.
void testForceEffects() {
    std::map<uint32_t, uint32_t> memory;
    auto read32 = [&](uint32_t a) { return memory.count(a) ? memory[a] : 0u; };
    // A DIEFFECT at 0x100 (56 bytes): object offsets, cartesian, half a
    // second, gain 8000, on X alone, coming from -X; its DICONSTANTFORCE at
    // 0x200 and an envelope at 0x300.
    auto effect = [&](uint32_t flags, uint32_t axes, uint32_t typeBytes) {
        memory[0x100] = 56;
        memory[0x104] = flags;
        memory[0x108] = 500000;
        memory[0x110] = 8000;
        memory[0x11c] = axes;
        memory[0x120] = 0x180; // rgdwAxes
        memory[0x124] = 0x190; // rglDirection
        memory[0x128] = 0;
        memory[0x12c] = typeBytes;
        memory[0x130] = 0x200;
        memory[0x134] = 0;
    };
    effect(0x2 | 0x10, 1, 4);
    memory[0x180] = 0;            // X, by offset
    memory[0x190] = uint32_t(-1); // from -X
    memory[0x200] = 5000;         // magnitude
    DiEffect push;
    CHECK(DiEffect::kindOf(0x13541c20, push.kind) && push.kind == DiEffect::kConstant);
    CHECK(!DiEffect::kindOf(0x6f1d2b60, push.kind));
    push.set(read32, 0x100, 0x3ff);
    CHECK(push.durationUs == 500000 && push.gain == 8000 && push.xAxis == 0 && push.magnitude == 5000);
    CHECK(push.alongX() == -1.0f);
    // Not playing: nothing. Playing, with the device at half gain:
    // 5000/10000 x 0.8 x 0.5, from -X.
    CHECK(sumForces({&push}, 10000, 1000).constant == 0);
    push.playing = true;
    push.startedMs = 1000;
    GamepadForce f = sumForces({&push}, 5000, 1200);
    CHECK(std::fabs(f.constant + 0.2f) < 1e-4f);
    // Done after its half second (one iteration); for ever with infinite.
    CHECK(sumForces({&push}, 10000, 1500).constant == 0);
    push.iterations = DiEffect::kInfinite;
    CHECK(sumForces({&push}, 10000, 9000).constant != 0);
    push.iterations = 1;

    // An envelope: attack from 0 over 0.1 s, so halfway through it half.
    memory[0x128] = 0x300;
    memory[0x300] = 20;
    memory[0x304] = 0;
    memory[0x308] = 100000;
    push.set(read32, 0x100, 0x80); // DIEP_ENVELOPE alone
    CHECK(push.envelope && push.attackUs == 100000);
    f = sumForces({&push}, 10000, 1050);
    CHECK(std::fabs(f.constant + 0.2f) < 1e-3f); // -(5000/2)/10000 x 0.8

    // Two axes, polar, from the east (90 degrees): all of it along +X.
    effect(0x2 | 0x20, 2, 4);
    memory[0x180] = 0;
    memory[0x184] = 4;
    memory[0x190] = 9000;
    DiEffect polar;
    polar.set(read32, 0x100, 0x3ff);
    CHECK(polar.axisCount == 2 && std::fabs(polar.alongX() - 1.0f) < 1e-4f);
    // On Y alone: none of it along X.
    effect(0x2 | 0x10, 1, 4);
    memory[0x180] = 4;
    DiEffect onY;
    onY.set(read32, 0x100, 0x3ff);
    CHECK(onY.xAxis == -1 && onY.alongX() == 0);

    // A sine (DIPERIODIC: magnitude, offset, phase, period in us) and a
    // spring (DICONDITION), as the game makes them for the engine and the
    // wheel's centring.
    effect(0x2 | 0x10, 1, 16);
    memory[0x180] = 0;
    memory[0x190] = 1;
    memory[0x200] = 3000;
    memory[0x204] = 0;
    memory[0x20c] = 83000;
    DiEffect sine;
    sine.kind = DiEffect::kSine;
    sine.set(read32, 0x100, 0x3ff);
    sine.playing = true;
    sine.durationUs = DiEffect::kInfinite;
    effect(0x2 | 0x10, 1, 24);
    memory[0x200] = 1000; // offset
    memory[0x204] = 7000; // + coefficient
    memory[0x208] = 7000; // - coefficient
    memory[0x20c] = 9500; // + saturation
    memory[0x210] = 9500;
    DiEffect spring;
    spring.kind = DiEffect::kSpring;
    spring.set(read32, 0x100, 0x3ff);
    spring.playing = true;
    spring.durationUs = DiEffect::kInfinite;
    f = sumForces({&sine, &spring}, 10000, 5000);
    CHECK(std::fabs(f.vibration - 0.24f) < 1e-4f && f.vibrationPeriodMs == 83 && !f.vibrationSquare);
    CHECK(std::fabs(f.spring - 0.56f) < 1e-4f && std::fabs(f.springCentre - 0.1f) < 1e-4f &&
          std::fabs(f.springSaturation - 0.95f) < 1e-4f);
    CHECK(f.constant == 0 && f.damper == 0);
    // SetParameters with only the type-specific part keeps the rest.
    memory[0x204] = 2000;
    memory[0x208] = 2000;
    memory[0x108] = 1;
    spring.set(read32, 0x100, 0x100);
    CHECK(spring.durationUs == DiEffect::kInfinite && spring.positiveCoefficient == 2000);
}

// NFS II SE's program on the host's Windows: its keys go to a keyboard
// hook first, it draws its movies and races into the front surface of a
// flipping pair, and it asks how many joysticks the old interface has.
void testHostWindows(const stdfs::path &tmp) {
    using reluva::x86::Cpu;
    reluva::nfs::GameFolders folders;
    folders.install = tmp;
    reluva::nfs::GameHost::Options options;
    options.program = "nfs2sen.exe";
    options.saveFolder = tmp / "saves";
    reluva::nfs::GameHost host(folders, options);
    Cpu &cpu = host.cpu();
    auto &process = host.process();
    auto code = [&](const std::vector<uint8_t> &bytes) {
        const uint32_t at = process.memory().alloc(uint32_t(bytes.size()));
        std::copy(bytes.begin(), bytes.end(), cpu.memory().begin() + at);
        return at;
    };
    auto le = [](std::vector<uint8_t> &out, uint32_t v) {
        for (int i = 0; i < 4; ++i)
            out.push_back(uint8_t(v >> (8 * i)));
    };
    auto call = [&](const char *dll, const char *name, const std::vector<uint32_t> &args) {
        uint32_t result = 0;
        CHECK(!cpu.call(process.provided(dll, name), args, result));
        return result;
    };
    auto text = [&](const std::string &s) {
        const uint32_t at = process.memory().alloc(uint32_t(s.size() + 1));
        cpu.writeString(at, s, uint32_t(s.size() + 1));
        return at;
    };

    CHECK(call("WINMM.dll", "joyGetNumDevs", {}) == 0);

    // A window whose procedure answers 1 to everything.
    const uint32_t wndProc = code({0xb8, 1, 0, 0, 0, 0xc2, 0x10, 0}); // mov eax, 1; ret 16
    const uint32_t wc = process.memory().alloc(40);
    cpu.write32(wc + 4, wndProc);
    cpu.write32(wc + 36, text("NFS2"));
    call("USER32.dll", "RegisterClassA", {wc});
    const uint32_t window =
        call("USER32.dll", "CreateWindowExA", {0, text("NFS2"), text("NFS2"), 0, 0, 0, 640, 480, 0, 0, 0, 0});
    CHECK(window != 0);

    // The hook counts the keys it's given, and keeps them (1) or passes them on (0).
    const uint32_t counter = process.memory().alloc(4);
    const uint32_t keep = process.memory().alloc(4);
    std::vector<uint8_t> hook = {0xff, 0x05}; // inc dword [counter]
    le(hook, counter);
    hook.push_back(0xa1); // mov eax, [keep]
    le(hook, keep);
    hook.insert(hook.end(), {0xc2, 0x0c, 0}); // ret 12
    call("USER32.dll", "SetWindowsHookExA", {2, code(hook), 0, 0});
    const uint32_t msg = process.memory().alloc(28);
    CHECK(host.queueKey("down", true));
    CHECK(call("USER32.dll", "PeekMessageA", {msg, 0, 0, 0, 1}) == 1);
    CHECK(cpu.read32(counter) == 1 && cpu.read32(msg + 4) == 0x100 && cpu.read32(msg + 8) == 0x28);
    cpu.write32(keep, 1);
    CHECK(host.queueKey("down", false));
    CHECK(call("USER32.dll", "PeekMessageA", {msg, 0, 0, 0, 1}) == 0); // kept by the hook
    CHECK(cpu.read32(counter) == 2);

    // A flipping pair: drawing into the front shows once the writing stops
    // (4 ms of the clock, at a change of threads), once for several
    // Unlocks; a Flip shows at once.
    int frames = 0;
    host.onFrame = [&](const reluva::Surface &) { ++frames; };
    const uint32_t out = process.memory().alloc(4);
    call("DDRAW.dll", "DirectDrawCreate", {0, out, 0});
    const uint32_t ddraw = cpu.read32(out);
    auto method = [&](uint32_t object, int index, std::vector<uint32_t> args) {
        args.insert(args.begin(), object);
        uint32_t result = 0;
        CHECK(!cpu.call(cpu.read32(cpu.read32(object) + 4 * uint32_t(index)), args, result));
        return result;
    };
    const uint32_t desc = process.memory().alloc(108);
    cpu.write32(desc, 108);
    cpu.write32(desc + 4, 0x21);                  // DDSD_CAPS, DDSD_BACKBUFFERCOUNT
    cpu.write32(desc + 20, 1);                    // one back buffer
    cpu.write32(desc + 104, 0x200 | 0x10 | 0x8);  // primary, flip, complex
    CHECK(method(ddraw, 6, {desc, out, 0}) == 0); // CreateSurface
    const uint32_t front = cpu.read32(out);
    for (int strip = 0; strip < 3; ++strip) {
        CHECK(method(front, 25, {0, desc, 1, 0}) == 0); // Lock
        CHECK(method(front, 32, {0}) == 0);             // Unlock
    }
    CHECK(frames == 0);
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    host.process().onSlice(cpu);
    host.process().onSlice(cpu);
    CHECK(frames == 1);
    CHECK(method(front, 25, {0, desc, 1, 0}) == 0 && method(front, 32, {0}) == 0);
    CHECK(method(front, 11, {0, 1}) == 0 && frames == 2); // Flip
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    host.process().onSlice(cpu);
    CHECK(frames == 2); // the Flip showed it
    // Written without a pause of 4 ms (NFS II SE's network lobby): shown
    // all the same, within 25 ms. Natives come between the writes, as the
    // lobby's polling of the link does.
    for (int i = 0; i < 12 && frames == 2; ++i) {
        CHECK(method(front, 25, {0, desc, 1, 0}) == 0 && method(front, 32, {0}) == 0);
        std::this_thread::sleep_for(std::chrono::milliseconds(3));
    }
    CHECK(frames == 3);
}

// Exercise the guest ABI itself: DirectInputCreateA, CreateDevice and
// GetDeviceState, including the reserved H-pattern and clutch buttons.
void testGuestTransmission(const stdfs::path &tmp) {
    using namespace reluva;
    nfs::GameFolders folders;
    folders.install = tmp;
    nfs::GameHost::Options options;
    options.program = "nfs2sen.exe";
    options.saveFolder = tmp / "saves";
    options.joystick = "Reluva transmission test";
    nfs::GameHost host(folders, options);
    auto &cpu = host.cpu();
    auto &process = host.process();
    const uint32_t out = process.memory().alloc(4);
    uint32_t result = 0;
    CHECK(!cpu.call(process.provided("DINPUT.dll", "DirectInputCreateA"), {0, 0x500, out, 0}, result));
    CHECK(result == 0);
    const uint32_t input = cpu.read32(out);
    auto method = [&](uint32_t object, int index, std::vector<uint32_t> args) {
        args.insert(args.begin(), object);
        uint32_t value = 0;
        CHECK(!cpu.call(cpu.read32(cpu.read32(object) + 4 * uint32_t(index)), args, value));
        return value;
    };
    const uint32_t guid = process.memory().alloc(16);
    cpu.write32(guid, 0x52e1a000);
    CHECK(method(input, 3, {guid, out, 0}) == 0);
    const uint32_t device = cpu.read32(out);
    const uint32_t caps = process.memory().alloc(44);
    cpu.write32(caps, 44);
    CHECK(method(device, 3, {caps}) == 0);
    CHECK(cpu.read32(caps + 12) == 5);
    CHECK(cpu.read32(caps + 16) == 12);
    CHECK(cpu.read32(caps + 20) == 1);
    const uint32_t state = process.memory().alloc(84);
    constexpr GamepadButton kOrder[] = {kPadSouth,         kPadEast, kPadWest,  kPadNorth,    kPadLeftShoulder,
                                        kPadRightShoulder, kPadBack, kPadStart, kPadLeftStick};
    auto read = [&](const GamepadState &pad) {
        host.setJoystick(pad);
        cpu.write32(state + 80, 0x12345678);
        CHECK(method(device, 9, {80, state}) == 0);
        CHECK(cpu.read32(state + 80) == 0x12345678);
    };
    for (int gear = 0; gear < 9; ++gear) {
        GamepadState pad;
        pad.buttons = (1u << kOrder[gear]) | (1u << kPadRightStick) | (1u << kPadGuide) | (1u << kPadUp);
        pad.virtualButtons = 1u << 11;
        read(pad);
        for (int b = 0; b < 12; ++b)
            CHECK(cpu.read8(state + 48 + b) == ((b == gear || b >= 9) ? 0x80 : 0));
        CHECK(cpu.read32(state + 32) == 0);
    }
    GamepadState neutral;
    read(neutral);
    for (int b = 0; b < 32; ++b)
        CHECK(cpu.read8(state + 48 + b) == 0);
    CHECK(cpu.read32(state + 32) == 0xffffffffu);
    CHECK(cpu.read32(state) == 32768);
    neutral.virtualButtons = 1u << 11;
    read(neutral);
    CHECK(cpu.read8(state + 59) == 0x80);
    for (int b = 0; b < 11; ++b)
        CHECK(cpu.read8(state + 48 + b) == 0);
}

// The sound as NFS III's eacsnd.dll makes it: its mix streamed into a
// looping buffer, 3D sounds in hardware buffers of their own, and silence
// where the game fell behind.
void testSound(const stdfs::path &tmp) {
    using namespace reluva;
    nfs::GameFolders folders;
    folders.install = tmp;
    nfs::GameHost::Options options;
    options.saveFolder = tmp / "saves";
    nfs::GameHost host(folders, options);
    auto &cpu = host.cpu();
    auto &process = host.process();
    uint32_t clock = 1000;
    process.milliseconds = [&] { return clock; };
    const uint32_t out = process.memory().alloc(32);
    auto method = [&](uint32_t object, int index, std::vector<uint32_t> args) {
        args.insert(args.begin(), object);
        uint32_t value = 0;
        CHECK(!cpu.call(cpu.read32(cpu.read32(object) + 4 * uint32_t(index)), args, value));
        return value;
    };
    uint32_t result = 1;
    CHECK(!cpu.call(process.provided("DSOUND.dll", "DirectSoundCreate"), {0, out, 0}, result) && result == 0);
    const uint32_t device = cpu.read32(out);
    CHECK(method(device, 6, {0, 2}) == 0); // SetCooperativeLevel
    const uint32_t caps = process.memory().alloc(96);
    cpu.write32(caps, 96);
    CHECK(method(device, 4, {caps}) == 0 && cpu.read32(caps + 0x2c) != 0); // 3D buffers in hardware

    // Of 16 bits at 22050 Hz: `channels`, 0 for the primary buffer.
    const uint32_t desc = process.memory().alloc(20);
    const uint32_t format = process.memory().alloc(18);
    auto buffer = [&](uint32_t flags, uint32_t bytes, uint16_t channels) {
        cpu.write32(desc, 20);
        cpu.write32(desc + 4, flags);
        cpu.write32(desc + 8, bytes);
        cpu.write32(desc + 16, channels ? format : 0);
        cpu.write16(format, 1);
        cpu.write16(format + 2, channels);
        cpu.write32(format + 4, 22050);
        cpu.write32(format + 8, 44100u * channels);
        cpu.write16(format + 12, uint16_t(2 * channels));
        cpu.write16(format + 14, 16);
        CHECK(method(device, 3, {desc, out, 0}) == 0);
        return cpu.read32(out);
    };
    auto query = [&](uint32_t object, uint32_t iid) {
        const uint32_t id = process.memory().alloc(16);
        cpu.write32(id, iid);
        cpu.write32(id + 4, 0x11ce4981);
        cpu.write32(id + 8, 0x200021a5);
        cpu.write32(id + 12, 0x60e50baf);
        CHECK(method(object, 0, {id, out}) == 0);
        return cpu.read32(out);
    };
    auto write = [&](uint32_t object, uint32_t offset, uint32_t bytes, const std::function<int16_t(uint32_t)> &sample) {
        CHECK(method(object, 11, {offset, bytes, out, out + 4, out + 8, out + 12, 0}) == 0); // Lock
        const uint32_t parts[] = {cpu.read32(out), cpu.read32(out + 4), cpu.read32(out + 8), cpu.read32(out + 12)};
        for (uint32_t i = 0; i < bytes / 2; ++i)
            cpu.write16(2 * i < parts[1] ? parts[0] + 2 * i : parts[2] + 2 * i - parts[1], uint16_t(sample(i)));
        CHECK(method(object, 19, {parts[0], parts[1], parts[2], parts[3]}) == 0); // Unlock
    };
    auto hear = [&](int frames = 2205) { // a tenth of a second
        std::vector<int16_t> heard(size_t(frames) * 2);
        host.soundStream()->read(heard.data(), frames, 22050);
        clock += uint32_t(frames * 10 / 220.5);
        return heard;
    };

    const uint32_t primary = buffer(0x11, 0, 0); // PRIMARYBUFFER, CTRL3D
    CHECK(query(primary, 0x279afa84) != 0);      // the listener
    CHECK(method(primary, 12, {0, 0, 1}) == 0);

    // 0.4 seconds, a quarter written each tenth of a second behind the
    // play cursor: heard as it's written, frame for frame.
    constexpr uint32_t kQuarter = 2205 * 4;
    const uint32_t mix = buffer(0xe0, 4 * kQuarter, 2); // CTRLFREQUENCY, CTRLPAN, CTRLVOLUME
    uint32_t written = 0;
    auto next = [&](uint32_t bytes) {
        write(mix, written % (4 * kQuarter), bytes,
              [&](uint32_t i) { return int16_t(100 + (written / 2 + i) % 20000); });
        written += bytes;
    };
    next(4 * kQuarter);
    CHECK(method(mix, 12, {0, 0, 1}) == 0); // Play, looping
    uint32_t played = 0;
    bool same = true;
    for (int tenth = 0; tenth < 12; ++tenth) {
        for (const int16_t v : hear())
            same = same && v == int16_t(100 + played++ % 20000);
        next(kQuarter);
    }
    CHECK(same && host.soundStats().stale == 0 && host.soundStats().blocks > 400);
    // The game stalls: what it wrote ahead plays, then silence.
    for (int tenth = 0; tenth < 4; ++tenth)
        hear();
    const std::vector<int16_t> stalled = hear();
    CHECK(std::all_of(stalled.begin(), stalled.end(), [](int16_t v) { return v == 0; }));
    CHECK(host.soundStats().staleAudible > 0);
    CHECK(method(mix, 18, {}) == 0); // Stop

    // A 3D sound as iSNDdirectplay3d plays it, again while it's playing.
    const uint32_t sound = buffer(0xb4, 22050, 1); // LOCHARDWARE, CTRL3D, CTRLFREQUENCY, CTRLVOLUME
    write(sound, 0, 22050, [](uint32_t) { return int16_t(8000); });
    CHECK(method(device, 5, {sound, out}) == 0); // DuplicateSoundBuffer
    const uint32_t again = cpu.read32(out);
    auto place = [&](uint32_t object, float x, uint32_t volume) {
        const uint32_t where = query(object, 0x279afa86);
        uint32_t at = 0;
        std::memcpy(&at, &x, 4);
        CHECK(method(object, 17, {22050}) == 0 && method(where, 19, {at, 0, 0, 0}) == 0);
        CHECK(method(object, 15, {volume}) == 0 && method(object, 12, {0, 0, 0}) == 0);
        method(where, 2, {});
    };
    auto near = [](int a, int b) { return std::abs(a - b) <= 2; };
    place(sound, 1, 0);
    std::vector<int16_t> heard = hear();
    CHECK(near(heard[200], 800) && near(heard[201], 8000)); // to the right
    place(again, -1, uint32_t(-602));
    heard = hear();
    CHECK(near(heard[200], 800 + 4000) && near(heard[201], 8000 + 400));
    method(again, 2, {});
    CHECK(near(hear()[200], 800));
    for (int tenth = 0; tenth < 3; ++tenth)
        heard = hear();
    CHECK(heard.back() == 0 && method(sound, 9, {out}) == 0 && cpu.read32(out) == 0); // it's ended
}

// A renderer is told from the game's other DLLs by its exports: NFS III's
// softtria.dll decorates THRASH's names, so matching only the plain ones
// would miss its renderer.
void testThrashDetection() {
    auto dll = [](std::initializer_list<const char *> names) {
        PeImage image;
        for (const char *name : names)
            image.exports.push_back({name, uint32_t(image.exports.size() + 1), 0x1000, {}});
        return image;
    };
    CHECK(reluva::nfs::isThrashRenderer(dll({"DllMain", "_THRASH_init@0"})));
    CHECK(reluva::nfs::isThrashRenderer(dll({"THRASH_init"})));
    CHECK(!reluva::nfs::isThrashRenderer(dll({"DirectXSetupA", "DirectXSetupGetVersion"}))); // dsetup.dll
    CHECK(!reluva::nfs::isThrashRenderer(dll({"iSNDdirectstart_", "iSNDdllversion_"})));     // eacsnd.dll
    CHECK(!reluva::nfs::isThrashRenderer(dll({})));
}

// The host's own VERSION.dll, which nfs3.exe reads its version through
// (net.md) and the records were made with: the size twice the resource's,
// a text copied into the second half at the root's length past its
// structure, its NUL counted, Latin-1 with '?' for the rest, and the root's
// 52 bytes in place. The shared one (common.unit.version_dll) differs.
void testVersion(const stdfs::path &tmp) {
    using reluva::x86::Cpu;
    reluva::FixedFileInfo fixed;
    fixed.fileVersionMs = 0x00020000;
    const std::vector<uint8_t> resource = reluva::makeVersionResource(
        fixed, 0x0409, 0x04b0, {{"FileVersion", "27, 2.0"}, {"ProductName", "Need\xe2\x84\xa2 \xc3\xa9 \xe2\x82\xac"}});
    reluva::test::TestPe pe;
    pe.version = resource;
    const std::vector<uint8_t> file = reluva::test::writePe(pe);
    std::ofstream(tmp / "ver.dll", std::ios::binary)
        .write(reinterpret_cast<const char *>(file.data()), std::streamsize(file.size()));
    reluva::nfs::GameFolders folders;
    folders.install = tmp;
    reluva::nfs::GameHost::Options options;
    options.saveFolder = tmp / "saves";
    reluva::nfs::GameHost host(folders, options);
    Cpu &cpu = host.cpu();
    auto &process = host.process();
    auto call = [&](const char *name, const std::vector<uint32_t> &args) {
        uint32_t result = 0;
        CHECK(!cpu.call(process.provided("VERSION.dll", name), args, result));
        return result;
    };
    auto text = [&](const std::string &s) {
        const uint32_t at = process.memory().alloc(uint32_t(s.size() + 1));
        cpu.writeString(at, s, uint32_t(s.size() + 1));
        return at;
    };
    const uint32_t path = text("C:\\ver.dll");
    const uint32_t handle = process.memory().alloc(4);
    cpu.write32(handle, 0x1234);
    const uint32_t size = call("GetFileVersionInfoSizeA", {path, handle});
    CHECK(size == 2 * resource.size() && cpu.read32(handle) == 0);
    process.setLastError(0x1234);
    CHECK(call("GetFileVersionInfoSizeA", {text("C:\\none.dll"), 0}) == 0 && process.lastError() == 0x1234);

    const uint32_t block = process.memory().alloc(size);
    for (uint32_t i = 0; i < size; ++i)
        cpu.write8(block + i, 0xaa);
    CHECK(call("GetFileVersionInfoA", {path, 0, size, block}) == 1);
    bool same = true;
    for (uint32_t i = 0; i < size; ++i)
        same &= cpu.read8(block + i) == (i < resource.size() ? resource[i] : 0xaa);
    CHECK(same);

    const uint32_t out = process.memory().alloc(8);
    auto query = [&](const std::string &sub) {
        cpu.write32(out, 0);
        cpu.write32(out + 4, 0);
        return call("VerQueryValueA", {block, text(sub), out, out + 4});
    };
    CHECK(query("\\") == 1 && cpu.read32(out) == block + 40 && cpu.read32(out + 4) == 52);
    CHECK(cpu.read32(block + 40) == reluva::FixedFileInfo::kSignature && cpu.read32(block + 48) == 0x00020000);
    const auto translation = reluva::findVersionValue(resource, "\\VarFileInfo\\Translation");
    CHECK(translation && query("\\VarFileInfo\\Translation") == 1);
    CHECK(translation && cpu.read32(out) == block + translation->offset && cpu.read32(out + 4) == 4);
    CHECK(cpu.read32(cpu.read32(out)) == 0x04b00409);
    const auto name = reluva::findVersionValue(resource, "\\StringFileInfo\\040904b0\\ProductName");
    CHECK(name && query("\\STRINGFILEINFO\\040904B0\\productname") == 1);
    CHECK(name && cpu.read32(out) == block + uint32_t(resource[0] | resource[1] << 8) + name->node);
    CHECK(cpu.string(cpu.read32(out)) == "Need? \xe9 ?" && cpu.read32(out + 4) == 10);
    CHECK(query("\\StringFileInfo\\040904b0\\FileVersion") == 1 && cpu.string(cpu.read32(out)) == "27, 2.0");
    CHECK(cpu.read32(out + 4) == 8);
    CHECK(query("\\StringFileInfo\\040904b0\\Comments") == 0 && cpu.read32(out) == 0);

    // A program importing them is given these, not the stand-ins every
    // process has, and nothing else of VERSION.dll's is there till imported.
    reluva::test::TestPe program;
    program.dll = false;
    program.base = 0x00400000;
    program.imports = {{"VERSION.dll", {"GetFileVersionInfoSizeA", "GetFileVersionInfoA", "VerQueryValueA"}}};
    CHECK(!process.provides("VERSION.dll", "VerQueryValueW") && !process.provides("VERSION.dll", "VerLanguageNameA"));
    const reluva::x86::Win32Process::Module *exe = nullptr;
    CHECK(!process.load("game.exe", reluva::test::writePe(program), exe) && exe);
    if (exe)
        for (const reluva::PeImage::Import &f : exe->image.imports[0].functions)
            CHECK(cpu.read32(exe->base + f.iatRva) == process.provided("VERSION.dll", f.name));
}

} // namespace

static const reluva::test::Suite
    kSuite("nfs.unit.host", {
                                {"force effects", [](const stdfs::path &) { testForceEffects(); }},
                                {"thrash fog", [](const stdfs::path &) { testThrashFog(); }},
                                {"flat picture", [](const stdfs::path &) { testFlatPicture(); }},
                                {"thrash direct3d", [](const stdfs::path &) { testThrashDirect3D(); }},
                                {"thrash blend", [](const stdfs::path &) { testThrashBlend(); }},
                                {"thrash detection", [](const stdfs::path &) { testThrashDetection(); }},
                                {"windows", [](const stdfs::path &tmp) { testHostWindows(tmp); }},
                                {"sound", [](const stdfs::path &tmp) { testSound(tmp); }},
                                {"guest transmission", [](const stdfs::path &tmp) { testGuestTransmission(tmp); }},
                                {"version", [](const stdfs::path &tmp) { testVersion(tmp); }},
                            });
