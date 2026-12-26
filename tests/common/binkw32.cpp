// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// binkw32.dll's stand-in (docs/common/x86/bink.md): a movie written here
// opened, timed, decoded and copied out as a program plays one through
// Direct3D 9.
//
//   reluva-tests common.unit.binkw32

#include "emulation/x86/bink.h"

#include "audio/mixer.h"
#include "common/stream.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "tests/support/test.h"
#include "video/bink.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;

namespace {

constexpr const char *kDll = "binkw32.dll";

// A Bink file of `frames` frames at 25 a second, 20 x 10, its video data
// zeros, with one track of a silent audio block on the first frame if
// `sound`.
std::vector<uint8_t> makeMovie(uint32_t frames, bool sound) {
    std::vector<uint8_t> f = {'B', 'I', 'K', 'i'};
    auto u32 = [&](uint32_t v) {
        for (int i = 0; i < 4; i++)
            f.push_back(uint8_t(v >> (8 * i)));
    };
    auto u16 = [&](uint16_t v) { f.push_back(uint8_t(v)), f.push_back(uint8_t(v >> 8)); };
    u32(0), u32(frames), u32(512), u32(frames), u32(20), u32(10), u32(25), u32(1), u32(0), u32(sound ? 1 : 0);
    if (sound) {
        u16(0), u16(2);            // the track's largest decoded size
        u16(22050), u16(1u << 12); // rate; DCT, mono
        u32(1);                    // its ID
    }
    const size_t index = f.size();
    for (uint32_t i = 0; i <= frames; ++i)
        u32(0);
    // An audio packet: the 1,920 bytes it decodes to, then a block of
    // zeros, which is silence.
    std::vector<uint8_t> block(4 + 32, 0);
    block[0] = uint8_t(1920 & 0xff), block[1] = uint8_t(1920 >> 8);
    for (uint32_t i = 0; i < frames; ++i) {
        const uint32_t at = uint32_t(f.size());
        for (int b = 0; b < 4; b++)
            f[index + 4 * i + size_t(b)] = uint8_t((at | (i == 0 ? 1 : 0)) >> (8 * b));
        if (sound) {
            const std::vector<uint8_t> packet = i == 0 ? block : std::vector<uint8_t>{};
            u32(uint32_t(packet.size()));
            f.insert(f.end(), packet.begin(), packet.end());
        }
        f.insert(f.end(), 64, 0);
    }
    const uint32_t end = uint32_t(f.size());
    for (int b = 0; b < 4; b++)
        f[index + 4 * frames + size_t(b)] = uint8_t(end >> (8 * b));
    return f;
}

struct Program {
    x86::Cpu cpu{48u << 20, 2 * x86::Cpu::kUsualNatives};
    x86::Win32Process process{cpu};
    audio::Mixer mixer{22050};
    x86::Bink bink{process, &mixer};
    uint32_t clock = 0;

    explicit Program(const std::filesystem::path &folder) {
        x86::Win32Process::Drive c;
        c.root = folder;
        process.addDrive(c);
        process.milliseconds = [this] { return clock; };
    }
    uint32_t call(const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0xffffffffu;
        CHECK(!cpu.call(process.standIn(kDll, name), args, r));
        return r;
    }
    uint32_t text(const std::string &s) {
        const uint32_t at = process.memory().alloc(uint32_t(s.size()) + 1);
        cpu.writeString(at, s, uint32_t(s.size()) + 1);
        return at;
    }
};

void testFrames(const std::filesystem::path &tmp) {
    const std::vector<uint8_t> file = makeMovie(3, false);
    CHECK(writeFile(tmp / "intro.bik", file));
    Program p(tmp);
    CHECK(p.call("_BinkOpen@8", {p.text("C:\\missing.bik"), 0x2000}) == 0);
    const uint32_t bink = p.call("_BinkOpen@8", {p.text("intro.bik"), 0x2000});
    CHECK(bink != 0);
    // Width, Height, Frames, FrameNum.
    CHECK(p.cpu.read32(bink) == 20 && p.cpu.read32(bink + 4) == 10 && p.cpu.read32(bink + 8) == 3);
    CHECK(p.cpu.read32(bink + 12) == 1);

    // Each frame is due 40 milliseconds after the last, from the first wait.
    p.clock = 1000;
    CHECK(p.call("_BinkWait@4", {bink}) == 0);
    CHECK(p.call("_BinkDoFrame@4", {bink}) == 0);
    p.call("_BinkNextFrame@4", {bink});
    CHECK(p.cpu.read32(bink + 12) == 2);
    p.clock = 1039;
    CHECK(p.call("_BinkWait@4", {bink}) == 1);
    p.clock = 1040;
    CHECK(p.call("_BinkWait@4", {bink}) == 0);

    // The frame as the decoder gives it: 32-bit BGRA at a pitch, and YUY2.
    bink::Movie movie;
    CHECK(!movie.open(file));
    bool more = true;
    CHECK(!movie.nextFrame(more) && more);
    std::vector<uint8_t> rgba;
    movie.toRgba(rgba, bink::Movie::Rgb::kBinkw32);
    const uint32_t pitch = 100;
    const uint32_t buffer = p.process.memory().alloc(pitch * 12);
    CHECK(p.call("_BinkCopyToBuffer@28", {bink, buffer, pitch, 12, 0, 0, x86::Bink::k32A | 0x80000000u}) == 0);
    bool same = true;
    for (uint32_t y = 0; y < 10; ++y)
        for (uint32_t x = 0; x < 20; ++x) {
            const uint8_t *from = &rgba[(y * 20 + x) * 4];
            const uint32_t at = buffer + y * pitch + x * 4;
            same = same && p.cpu.read8(at) == from[2] && p.cpu.read8(at + 1) == from[1] &&
                   p.cpu.read8(at + 2) == from[0] && p.cpu.read8(at + 3) == 255;
        }
    CHECK(same && p.cpu.read8(buffer + 80) == 0); // nothing past the movie's width
    CHECK(p.call("_BinkCopyToBuffer@28", {bink, buffer, pitch, 12, 1, 2, x86::Bink::kYuy2}) == 0);
    const uint32_t yuy2 = buffer + 2 * pitch + 2;
    CHECK(p.cpu.read8(yuy2) == movie.decodedPlane(0)[0] && p.cpu.read8(yuy2 + 1) == movie.decodedPlane(1)[0] &&
          p.cpu.read8(yuy2 + 3) == movie.decodedPlane(2)[0]);
    // The frame of zeros is green alone: 565 keeps green's top 6 bits.
    CHECK(rgba[0] == 0 && rgba[1] > 0 && rgba[2] == 0);
    CHECK(p.call("_BinkCopyToBuffer@28", {bink, buffer, pitch, 12, 0, 0, x86::Bink::k565}) == 0);
    CHECK(p.cpu.read16(buffer) == (rgba[1] >> 2) << 5);
    CHECK(p.call("_BinkCopyToBuffer@28", {bink, buffer, pitch, 12, 0, 0, 12}) == 1); // 664: not copied

    // Past the last frame, it starts again at 1, due a frame after the last.
    p.call("_BinkNextFrame@4", {bink});
    p.call("_BinkNextFrame@4", {bink});
    CHECK(p.cpu.read32(bink + 12) == 1);
    p.clock = 1000 + 3 * 40 - 1;
    CHECK(p.call("_BinkWait@4", {bink}) == 1);
    p.clock = 1000 + 3 * 40;
    CHECK(p.call("_BinkWait@4", {bink}) == 0 && p.call("_BinkDoFrame@4", {bink}) == 0);
    p.call("_BinkClose@4", {bink});
    CHECK(p.call("_BinkWait@4", {bink}) == 0 &&
          p.call("_BinkCopyToBuffer@28", {bink, buffer, pitch, 12, 0, 0, 3}) == 1);
}

void testSurfaces(const std::filesystem::path &tmp) {
    Program p(tmp);
    // A surface whose GetDesc (its 13th method) gives a format.
    uint32_t format = 0;
    const uint32_t getDesc = p.process.provide("test.dll", "GetDesc", [&](x86::Cpu &c) {
        c.write32(c.arg(1), format);
        c.reg[x86::Cpu::EAX] = 0;
        return 8u;
    });
    const uint32_t table = p.process.memory().alloc(13 * 4);
    p.cpu.write32(table + 12 * 4, getDesc);
    const uint32_t surface = p.process.memory().alloc(4);
    p.cpu.write32(surface, table);
    const std::vector<std::pair<uint32_t, uint32_t>> types = {
        {21, x86::Bink::k32A},  {22, x86::Bink::k32},           {20, x86::Bink::k24},     {23, x86::Bink::k565},
        {25, x86::Bink::k5551}, {0x32595559, x86::Bink::kYuy2}, {50, x86::Bink::kUnknown}};
    for (const auto &[d3d, bink] : types) {
        format = d3d;
        CHECK(p.call("_BinkDX9SurfaceType@4", {surface}) == bink);
    }
    CHECK(p.call("_BinkDX9SurfaceType@4", {0}) == x86::Bink::kUnknown);
}

void testSound(const std::filesystem::path &tmp) {
    CHECK(writeFile(tmp / "talk.bik", makeMovie(2, true)));
    Program p(tmp);
    // No sound system: silent.
    uint32_t bink = p.call("_BinkOpen@8", {p.text("talk.bik"), 0});
    CHECK(bink && !p.mixer.isTypePlaying(audio::SoundType::kEffects));
    p.call("_BinkClose@4", {bink});
    const uint32_t open = p.process.standIn(kDll, "_BinkOpenDirectSound@4");
    CHECK(p.call("_BinkSetSoundSystem@8", {open, 0x1234}) == 1);
    bink = p.call("_BinkOpen@8", {p.text("talk.bik"), 0});
    CHECK(bink && p.mixer.isTypePlaying(audio::SoundType::kEffects));
    CHECK(p.call("_BinkDoFrame@4", {bink}) == 0);
    p.call("_BinkSetVolume@12", {bink, 0, 16384});
    p.call("_BinkClose@4", {bink});
    CHECK(!p.mixer.isTypePlaying(audio::SoundType::kEffects));
}

} // namespace

static const test::Suite kSuite("common.unit.binkw32",
                                {
                                    {"frames", testFrames},
                                    {"surfaces", [](const std::filesystem::path &tmp) { testSurfaces(tmp); }},
                                    {"sound", testSound},
                                });
