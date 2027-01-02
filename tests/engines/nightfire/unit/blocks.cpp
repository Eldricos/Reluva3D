// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// James Bond 007: Nightfire's native block fits, without the game: made-up
// blocks and tables, the ends they come to and the instructions counted,
// and the stand-ins left off where the code isn't the expected. That they
// are the renderer's, bit for bit, is checked with the game
// (docs/engines/nightfire/research/texture-blocks.md).
//
//   reluva-tests nightfire.unit.blocks

#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "engines/nightfire/host/texture_blocks.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstring>
#include <limits>

using namespace reluva;
using nightfire::AlphaFitInput;
using nightfire::AlphaFitOutput;
using nightfire::ColourFitInput;
using nightfire::ColourFitOutput;

namespace {

AlphaFitInput alphaInput(uint32_t steps) {
    AlphaFitInput in;
    in.steps = steps;
    const float last = float(steps - 1);
    for (uint32_t k = 0; k < steps; ++k) {
        in.toHigh[k] = float(k) / last;
        in.fromLow[k] = 1 - in.toHigh[k];
    }
    in.wrap = 4294967296.0f;
    in.narrowest = 1.0f / 256;
    in.half = 0.5f;
    in.settled = 1.0f / 64;
    return in;
}

ColourFitInput colourInput(uint32_t steps) {
    ColourFitInput in;
    in.steps = steps;
    const float last = float(steps - 1);
    for (uint32_t k = 0; k < steps; ++k) {
        in.toHigh[k] = float(k) / last;
        in.fromLow[k] = 1 - in.toHigh[k];
    }
    in.lowStart = {1, 1, 1};
    in.wrap = 4294967296.0f;
    in.tiny = 1e-30f;
    in.flat = 1.0f / 4096;
    in.settled = 1.0f / 65536;
    in.half = 0.5f;
    in.eighth = 0.125f;
    in.minusOne = -1;
    return in;
}

uint32_t bits(float f) {
    uint32_t b;
    std::memcpy(&b, &f, 4);
    return b;
}

void testAlpha() {
    x86::Cpu::Fpu fpu;
    AlphaFitOutput out;
    AlphaFitInput in = alphaInput(8);
    in.steps = 7;
    CHECK(!nightfire::fitAlpha(in, fpu, out));

    // One alpha: the ends meet, and the fit stops before a pass. The count
    // by the routine's stretches: 18 to the first alpha, 15 each and 4
    // more for the first, 21 to the first pass, 7 in it, 34 to the end.
    in = alphaInput(8);
    in.alphas.fill(0.5f);
    fpu = {};
    CHECK(nightfire::fitAlpha(in, fpu, out));
    CHECK(out.low == 0.5f && out.high == 0.5f && !out.lastPointFitted);
    CHECK(out.instructions == 18 + 16 * 15 + 4 + 21 + 7 + 34);
    // The stack as it was, the last compare's codes (0.5 below 1) left.
    CHECK(fpu.top == 0 && fpu.tags == 0xff && (fpu.status & 0x4700) == 0x0100);

    // A compare with a NaN is unordered, C3, C2 and C0 set: here the last,
    // of the high end against the 1 it's held to.
    in = alphaInput(6);
    in.alphas.fill(0.5f);
    in.one = std::numeric_limits<float>::quiet_NaN();
    fpu = {};
    CHECK(nightfire::fitAlpha(in, fpu, out));
    CHECK((fpu.status & 0x4700) == 0x4500);

    // Half 0, half 1: the ends fit at once.
    in = alphaInput(8);
    for (uint32_t i = 0; i < 16; ++i)
        in.alphas[i] = float(i & 1);
    fpu = {};
    CHECK(nightfire::fitAlpha(in, fpu, out));
    CHECK(out.low == 0 && out.high == 1 && out.lastPointFitted);

    // Six steps leave 0 and 1 to steps of their own: with nothing between,
    // the ends are left as they start, out of order.
    in = alphaInput(6);
    for (uint32_t i = 0; i < 16; ++i)
        in.alphas[i] = float(i & 1);
    fpu = {};
    CHECK(nightfire::fitAlpha(in, fpu, out));
    CHECK(out.low == 1 && out.high == 0);

    // A spread of alphas, in 6 steps and 8, at 53 bits and 24.
    for (const uint32_t steps : {6u, 8u})
        for (const bool single : {false, true}) {
            in = alphaInput(steps);
            for (uint32_t i = 0; i < 16; ++i)
                in.alphas[i] = float((i * 7) % 16) / 17 + 0.03f;
            fpu = {};
            fpu.control = single ? 0x007f : 0x027f;
            CHECK(nightfire::fitAlpha(in, fpu, out));
            CHECK(fpu.control == (single ? 0x007f : 0x027f) && fpu.top == 0 && fpu.tags == 0xff);
            // Worked out by these fits, against a change to them; the game's
            // own blocks check them against the routines.
            const uint32_t low = steps == 6 ? (single ? 0x3c9fb5b0 : 0x3c9fb5a9) : 0x3c4a63fc;
            const uint32_t high = steps == 6 ? (single ? 0x3f6c405e : 0x3f6c405d) : (single ? 0x3f6e147b : 0x3f6e147a);
            CHECK(bits(out.low) == low && bits(out.high) == high && out.lastPointFitted);
            CHECK(out.instructions == (steps == 6 ? 1231u : 1207u));
        }
}

void testColour() {
    x86::Cpu::Fpu fpu;
    ColourFitOutput out;
    ColourFitInput in = colourInput(4);
    in.steps = 2;
    CHECK(!nightfire::fitColour(in, fpu, out));

    // One colour: the box has no size.
    in = colourInput(4);
    for (auto &c : in.colours)
        c = {0.25f, 0.5f, 0.75f};
    fpu = {};
    CHECK(nightfire::fitColour(in, fpu, out));
    CHECK(out.end == ColourFitOutput::End::kFlat && fpu.top == 0 && fpu.tags == 0xff);
    CHECK((out.low == std::array<float, 3>{0.25f, 0.5f, 0.75f}) && out.high == out.low);

    // Black and white: fitted along the box's diagonal.
    for (uint32_t i = 0; i < 16; ++i)
        in.colours[i].fill(float(i & 1));
    fpu = {};
    CHECK(nightfire::fitColour(in, fpu, out));
    CHECK(out.end == ColourFitOutput::End::kFitted && out.lastStep == 3);
    CHECK((out.low == std::array<float, 3>{0, 0, 0}) && (out.high == std::array<float, 3>{1, 1, 1}));

    // Red against green: along the other diagonal, the green ends swapped.
    for (uint32_t i = 0; i < 16; ++i)
        in.colours[i] = {float(i & 1), float(~i & 1), 0};
    fpu = {};
    CHECK(nightfire::fitColour(in, fpu, out));
    CHECK((out.low == std::array<float, 3>{0, 1, 0}) && (out.high == std::array<float, 3>{1, 0, 0}));

    // A spread of colours, in 3 colours and in 4, at 53 bits and 24.
    for (uint32_t i = 0; i < 16; ++i)
        in.colours[i] = {float((i * 5) % 16) / 16, float((i * 3) % 16) / 20 + 0.1f, float(i) / 32};
    for (const uint32_t steps : {3u, 4u})
        for (const bool single : {false, true}) {
            ColourFitInput spread = colourInput(steps);
            spread.colours = in.colours;
            fpu = {};
            fpu.control = single ? 0x007f : 0x027f;
            CHECK(nightfire::fitColour(spread, fpu, out));
            CHECK(fpu.top == 0 && fpu.tags == 0xff && out.end == ColourFitOutput::End::kFitted);
            const uint32_t low = steps == 3 ? 0x3d1af4bf : (single ? 0xbde7b6f7 : 0xbde7b6f6);
            const uint32_t high = steps == 3 ? 0x3e967f57 : (single ? 0x3eb61243 : 0x3eb61241);
            CHECK(bits(out.low[0]) == low && bits(out.high[2]) == high);
            CHECK(out.instructions == (steps == 3 ? 10348u : 11973u));
        }
}

// Code other than the renderer's is left as it is (a module moved, as the
// host moves it).
void testNotTheRenderer() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process::Module render;
    render.name = "RenderD3D.dll";
    render.base = 0x00400000u;
    render.size = 0x000a9000u;
    render.image.imageBase = 0x44000000u;
    for (const auto mode : {nightfire::TextureBlocks::Mode::kNative, nightfire::TextureBlocks::Mode::kCompare}) {
        nightfire::TextureBlocks blocks;
        CHECK(!blocks.install(cpu, render, mode, true));
        CHECK(cpu.read8(0x004453e9u) == 0 && cpu.read8(0x004456eeu) == 0);
    }
    nightfire::TextureBlocks emulated;
    CHECK(emulated.install(cpu, render, nightfire::TextureBlocks::Mode::kEmulated, true));
    CHECK(cpu.read8(0x004453e9u) == 0 && emulated.counts().native == 0);
}

const test::Suite kSuite("nightfire.unit.blocks",
                         {
                             {"alpha", [](const std::filesystem::path &) { testAlpha(); }},
                             {"colour", [](const std::filesystem::path &) { testColour(); }},
                             {"not the renderer", [](const std::filesystem::path &) { testNotTheRenderer(); }},
                         });

} // namespace
