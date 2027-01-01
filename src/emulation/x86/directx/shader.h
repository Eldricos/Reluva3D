// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Direct3D 8's shaders: programs given as tokens (d3d8types.h's D3DSIO_
// and D3DSP_), read into instructions and run here on the processor.

#pragma once

#include "emulation/x86/cpu.h"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace reluva::x86::dx {

/** A shader's register. */
using ShaderValue = std::array<float, 4>;

/** A constant a shader's own `def` gives. */
struct ShaderConstant {
    uint32_t index = 0;
    ShaderValue value{};
};

/** Shaders' tokens taken from the process one by one, and kept. */
class ShaderTokens {
public:
    /** Those at `at` in the process. */
    ShaderTokens(const Cpu &c, uint32_t at) : _cpu(&c), _at(at) {}
    /** The next one; nothing past the process's memory, or after as many as no shader has. */
    std::optional<uint32_t> next();
    /** The next instruction's opcode token, after any comments. */
    std::optional<uint32_t> nextInstruction();
    /** What follows a `def`: the constant, and its value. */
    std::optional<ShaderConstant> constant();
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

    /** The one a token names. */
    explicit ShaderSource(uint32_t token = 0);
};

/** The register an instruction writes, and how (a destination parameter token). */
struct ShaderTarget {
    uint8_t file = 0;
    uint8_t mask = 0; // a bit for each of x, y, z and w
    bool saturate = false;
    int8_t shift = 0; // the result times two to this
    uint16_t index = 0;

    /** The one a token names. */
    explicit ShaderTarget(uint32_t token = 0);
};

/** A vertex shader of version 1.0 or 1.1. */
class VertexShader {
public:
    static constexpr uint32_t kInputs = 16;
    static constexpr uint32_t kConstants = 96;
    /** The constant registers, c0 on. */
    using Constants = std::array<ShaderValue, kConstants>;
    /** Vertices run at once, at most. */
    static constexpr uint32_t kLanes = 16;
    /** A register of each vertex run at once: its components, each a vertex's. */
    using Lanes = std::array<std::array<float, kLanes>, 4>;

    /**
     * Vertices to run, and what it makes of them; what it doesn't write is
     * as run() starts it (undefined in Direct3D).
     */
    struct Batch {
        uint32_t count = 0; // vertices, at most kLanes
        std::array<Lanes, kInputs> inputs;
        Lanes position;
        std::array<Lanes, 2> colors;
        std::array<Lanes, 8> coordinates;
        std::array<float, kLanes> fog; // 1 for none
        std::array<float, kLanes> pointSize;
    };

    /** The shader whose tokens are at `at`; nothing if it isn't one, or does what its version can't. */
    static std::optional<VertexShader> read(const Cpu &c, uint32_t at);
    /**
     * Runs it on a batch's vertices: each the same as alone, the
     * instructions taken once for all.
     */
    void run(Batch &batch, const Constants &constants) const;

    std::vector<uint32_t> tokens;
    std::vector<ShaderConstant> defined;
    bool writesPointSize = false;

private:
    struct Instruction {
        uint32_t op = 0;
        uint8_t sources = 0; // registers it reads
        uint8_t rows = 0;    // a matrix's, each its own register; 0 for the others
        ShaderTarget to;
        std::array<ShaderSource, 3> from;
    };
    static bool allows(const Instruction &in, uint32_t sources);
    std::vector<Instruction> _instructions;
};

/**
 * Projected coordinates (`transformFlags` with D3DTTFF_PROJECTED) with
 * what divides them as the fourth: the last of the flags' count, or the
 * fourth as it is without one.
 */
void projectLast(ShaderValue &coordinates, uint32_t transformFlags);

struct PixelProgram;

/** What a pixel shader takes its textures' colours from. */
class PixelTextures {
public:
    virtual ~PixelTextures() = default;
    /**
     * A stage's texture at u and v or, a cube, in the direction of the
     * first three: red, green, blue and alpha, as they're filtered.
     */
    virtual ShaderValue sample(uint32_t stage, const ShaderValue &at) const = 0;
};

/** A pixel shader of version 1.0 to 1.4. */
class PixelShader {
public:
    static constexpr uint32_t kConstants = 8;
    /** The largest value a register holds, either side of 0 (D3DCAPS8's MaxPixelShaderValue). */
    static constexpr float kMostValue = 8;
    /** The constant registers, c0 on. */
    using Constants = std::array<ShaderValue, kConstants>;

    /** What it makes of a pixel. */
    struct Output {
        ShaderValue color{};
        float depth = 0; // if writesDepth
    };
    /** Where a stage's texture is sampled, for its mip level. */
    struct Lookup {
        int set = -1;         // of the vertices' coordinates; -1 where the shader works them out
        bool divided = false; // by the fourth of them
    };

    /** The shader whose tokens are at `at`; nothing if it isn't one, or does what its version can't. */
    static std::optional<PixelShader> read(const Cpu &c, uint32_t at);
    /**
     * Runs it on a pixel.
     * @param attributes Diffuse, specular and what pack made, as interpolated.
     * @return Whether the pixel is drawn (`texkill`).
     */
    bool run(const PixelProgram &program, const float *attributes, const PixelTextures &textures, Output &out) const;

    /** Whether it's of version 1.4, whose texture instructions are other ones. */
    bool latest() const { return _minor == 4; }
    /** The coordinate sets it takes, 0 to one less than this. */
    uint32_t sets() const { return _sets; }
    /** The floats pack writes, for one vertex: an even number, 20 at most. */
    uint32_t packed() const { return (_sets * _parts + 2) & ~1u; }
    /**
     * Writes the parts it takes of a vertex's coordinates, and the
     * specular colour's alpha, whose place in the vertex is the fog's.
     */
    void pack(const std::array<ShaderValue, 8> &coordinates, float specularAlpha, float *out) const;
    /** The specular alpha in what pack wrote. */
    float specularAlpha(const float *packed) const { return packed[_sets * _parts]; }
    /** A set in what pack wrote; what isn't there is 0, or 1 for the fourth. */
    ShaderValue coordinates(const float *packed, uint32_t set) const;

    std::vector<uint32_t> tokens;
    std::vector<ShaderConstant> defined;
    uint32_t stages = 0; // texture stages it samples, 0 to one less than this
    std::array<Lookup, 8> lookups;
    bool writesDepth = false;

private:
    struct Instruction {
        uint32_t op = 0;
        bool paired = false; // with the one before, neither seeing what the other writes
        ShaderTarget to;
        std::array<ShaderSource, 3> from;
    };
    bool allows(const Instruction &in, uint32_t sources) const;
    // Which coordinates and stage an instruction uses; false if it can't have them.
    bool note(const Instruction &in);

    std::vector<Instruction> _instructions;
    uint32_t _minor = 1;
    uint32_t _sets = 0;
    uint32_t _parts = 4; // floats of each set; version 1.4's 3 are x, y, and z or w (_third)
    std::array<uint8_t, 6> _third{};
};

/** A pixel shader as a draw uses it. */
struct PixelProgram {
    /** A texture stage's states it uses. */
    struct Stage {
        std::array<float, 4> bump{}; // D3DTSS_BUMPENVMAT00, 01, 10, 11
        float luminanceScale = 0;
        float luminanceOffset = 0;
        bool projected = false; // coordinates divided by the fourth (D3DTTFF_PROJECTED)
    };
    std::shared_ptr<const PixelShader> shader;
    PixelShader::Constants constants{};
    std::array<Stage, 8> stages;
};

} // namespace reluva::x86::dx
