// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Direct3D 8's shaders: programs given as tokens (d3d8types.h's D3DSIO_
// and D3DSP_), read into instructions and run here on the processor.

#pragma once

#include "emulation/x86/cpu.h"

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace reluva::x86::dx {

/** A shader's register. */
using ShaderValue = std::array<float, 4>;

/** Shaders' tokens taken from the process one by one, and kept. */
class ShaderTokens {
public:
    ShaderTokens(const Cpu &c, uint32_t at) : _cpu(&c), _at(at) {}
    /** The next one; nothing past the process's memory, or after as many as no shader has. */
    std::optional<uint32_t> next();
    /** The next instruction's opcode token, after any comments. */
    std::optional<uint32_t> nextInstruction();
    /** Those taken so far. */
    const std::vector<uint32_t> &taken() const { return _taken; }

private:
    const Cpu *_cpu;
    uint32_t _at;
    std::vector<uint32_t> _taken;
};

/** A register an instruction reads, and how (a source parameter token). */
struct ShaderSource {
    uint8_t file = 0;      // D3DSHADER_PARAM_REGISTER_TYPE
    uint8_t modifier = 0;  // D3DSHADER_PARAM_SRCMOD_TYPE
    bool relative = false; // the address register added to its number
    uint16_t index = 0;
    std::array<uint8_t, 4> swizzle{};

    explicit ShaderSource(uint32_t token = 0);
};

/** The register an instruction writes, and how (a destination parameter token). */
struct ShaderTarget {
    uint8_t file = 0;
    uint8_t mask = 0; // a bit for each of x, y, z and w
    bool saturate = false;
    int8_t shift = 0; // the result times two to this
    uint16_t index = 0;

    explicit ShaderTarget(uint32_t token = 0);
};

/** A constant a shader's own `def` gives. */
struct ShaderConstant {
    uint32_t index = 0;
    ShaderValue value{};
};

/** A vertex shader of version 1.0 or 1.1. */
class VertexShader {
public:
    static constexpr uint32_t kInputs = 16;
    static constexpr uint32_t kConstants = 96;
    using Constants = std::array<ShaderValue, kConstants>;

    /** What it makes of a vertex; what it doesn't write is as here (undefined in Direct3D). */
    struct Output {
        ShaderValue position{};
        std::array<ShaderValue, 2> colors{ShaderValue{1, 1, 1, 1}, ShaderValue{0, 0, 0, 0}};
        std::array<ShaderValue, 8> coordinates;
        float fog = 1; // 1 for none
        float pointSize = 0;
        Output() { coordinates.fill({0, 0, 0, 1}); }
    };

    /** The shader whose tokens are at `at`; nothing if it isn't one, or does what its version can't. */
    static std::optional<VertexShader> read(const Cpu &c, uint32_t at);
    /** Runs it on a vertex. */
    void run(const std::array<ShaderValue, kInputs> &inputs, const Constants &constants, Output &out) const;

    std::vector<uint32_t> tokens;
    std::vector<ShaderConstant> defined;
    bool writesPointSize = false;

private:
    struct Instruction {
        uint32_t op = 0;
        ShaderTarget to;
        std::array<ShaderSource, 3> from;
    };
    static bool allows(const Instruction &in, uint32_t sources);
    std::vector<Instruction> _instructions;
};

} // namespace reluva::x86::dx
