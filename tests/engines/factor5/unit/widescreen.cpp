// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Rogue Squadron 3D's program made to fly on a wider screen: what of it is
// changed, in a memory holding only those numbers.
//
//   reluva-tests factor5.unit.widescreen

#include "engines/factor5/host/widescreen.h"

#include "tests/support/test.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <memory>
#include <utility>

using namespace reluva;
using namespace reluva::factor5;

namespace {

// Release 1.3's numbers that are changed, and nothing else of it.
std::unique_ptr<x86::Cpu> program() {
    auto cpu = std::make_unique<x86::Cpu>(8u << 20);
    for (const auto &[at, width] : {std::pair{0x60355cu, 640u}, {0x603568u, 800u}, {0x603574u, 1024u}})
        cpu->write32(at, width);
    for (const auto &[at, value] : {std::pair{0x56ec42u, 4.0f / 3},
                                    {0x5c1544u, -4.0f},
                                    {0x5c14ecu, 0.75f},
                                    {0x5bf87cu, 0.75f},
                                    {0x5bf85cu, 640.0f},
                                    {0x5bf884u, 0.003125f},
                                    {0x5c0578u, -254.0f},
                                    {0x5c0580u, -262.0f},
                                    {0x47a95bu, 0.55f}})
        cpu->write32(at, std::bit_cast<uint32_t>(value));
    for (const auto &[at, x] : {std::pair{0x47a7dfu, 166},
                                {0x47a81au, 166},
                                {0x47a8b3u, 228},
                                {0x47a9cau, -280},
                                {0x47aa11u, -282},
                                {0x47aa8du, -256},
                                {0x47aae2u, -254},
                                {0x47ab59u, -280},
                                {0x47ac2eu, -280}})
        cpu->write32(at, uint32_t(x));
    cpu->write8(0x47bc96, 0xfc);
    cpu->write8(0x47bcbe, 0xfc);
    for (const auto &[at, x] : {std::pair{0x47c6ecu, -256}, {0x47c710u, -256}, {0x47c734u, 256}, {0x47c740u, 256}})
        cpu->write16(at, uint16_t(x));
    return cpu;
}

float real(const x86::Cpu &cpu, uint32_t at) {
    return std::bit_cast<float>(cpu.read32(at));
}

bool about(float a, float b) {
    return std::abs(a - b) < 1e-4f;
}

void testShapes(const std::filesystem::path & /*tmp*/) {
    CHECK(wideWidth("16:9") == 854);
    CHECK(wideWidth("16:10") == 768);
    CHECK(wideWidth("21:9") == 1120);
    CHECK(wideWidth("off") == 0 && wideWidth("") == 0);
}

void testWidened(const std::filesystem::path & /*tmp*/) {
    const auto cpu = program();
    const auto modes = widen(*cpu, 960);
    // Each size the game offers, as wide: at 16 and 32 bits a pixel.
    CHECK(modes.size() == 6);
    if (modes.size() == 6) {
        CHECK(modes[0].width == 960 && modes[0].height == 480 && modes[0].bits == 16);
        CHECK(modes[4].width == 1200 && modes[4].height == 600 && modes[4].bits == 32);
        CHECK(modes[2].width == 1536 && modes[2].height == 768);
    }
    CHECK(cpu->read32(0x60355c) == 960 && cpu->read32(0x603568) == 1200 && cpu->read32(0x603574) == 1536);
    CHECK(about(real(*cpu, 0x56ec42), 2) && about(real(*cpu, 0x5c1544), -6) && about(real(*cpu, 0x5c14ec), 0.5f));
    // The gauges as far from the edges as they were.
    CHECK(cpu->read32(0x47a7df) == 166 + 160 && int32_t(cpu->read32(0x47a9ca)) == -280 - 160);
    CHECK(about(real(*cpu, 0x5c0578) * 960 / 640, -254 - 160));
    // The shade half as wide again.
    CHECK(int16_t(cpu->read16(0x47c6ec)) == -384 && cpu->read16(0x47c734) == 384);
}

// Another release, or one changed already, is left as it is.
void testOtherProgram(const std::filesystem::path & /*tmp*/) {
    const auto cpu = program();
    cpu->write8(0x47bcbe, 0x90);
    CHECK(widen(*cpu, 854).empty());
    CHECK(cpu->read32(0x60355c) == 640 && real(*cpu, 0x5c1544) == -4);

    const auto twice = program();
    CHECK(widen(*twice, 853).empty() && widen(*twice, 480).empty());
    CHECK(!widen(*twice, 854).empty());
    CHECK(widen(*twice, 854).empty());

    x86::Cpu small(1u << 20);
    CHECK(widen(small, 854).empty());
}

} // namespace

static const reluva::test::Suite kSuite("factor5.unit.widescreen", {
                                                                       {"shapes", testShapes},
                                                                       {"widened", testWidened},
                                                                       {"other program", testOtherProgram},
                                                                   });
