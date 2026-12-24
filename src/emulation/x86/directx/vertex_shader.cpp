// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Shaders' tokens, and vertex shaders: what each instruction does is as
// Microsoft's shader reference has it, but for the address register.

#include "common/maths.h"
#include "emulation/x86/directx/shader.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>

namespace reluva::x86::dx {

namespace {

// D3DSHADER_INSTRUCTION_OPCODE_TYPE.
enum Op : uint32_t {
    kNop = 0,
    kMov = 1,
    kAdd = 2,
    kSub = 3,
    kMad = 4,
    kMul = 5,
    kRcp = 6,
    kRsq = 7,
    kDp3 = 8,
    kDp4 = 9,
    kMin = 10,
    kMax = 11,
    kSlt = 12,
    kSge = 13,
    kExp = 14,
    kLog = 15,
    kLit = 16,
    kDst = 17,
    kFrc = 19,
    kM4x4 = 20,
    kM4x3 = 21,
    kM3x4 = 22,
    kM3x3 = 23,
    kM3x2 = 24,
    kExpP = 78,
    kLogP = 79,
    kDef = 81,
    kComment = 0xfffe,
    kEnd = 0xffff
};

// D3DSHADER_PARAM_REGISTER_TYPE.
enum File : uint8_t { kTemp = 0, kInput = 1, kConst = 2, kAddress = 3, kRasterizer = 4, kColor = 5, kCoordinate = 6 };

constexpr uint32_t kTemps = 12;
constexpr float kMost = std::numeric_limits<float>::max();

// How many registers an instruction reads; nothing for one there isn't.
std::optional<uint32_t> sourcesOf(uint32_t op) {
    switch (op) {
    case kNop:
        return 0;
    case kMov:
    case kRcp:
    case kRsq:
    case kExp:
    case kLog:
    case kLit:
    case kFrc:
    case kExpP:
    case kLogP:
        return 1;
    case kAdd:
    case kSub:
    case kMul:
    case kDp3:
    case kDp4:
    case kMin:
    case kMax:
    case kSlt:
    case kSge:
    case kDst:
    case kM4x4:
    case kM4x3:
    case kM3x4:
    case kM3x3:
    case kM3x2:
        return 2;
    case kMad:
        return 3;
    default:
        return std::nullopt;
    }
}

// A matrix instruction's rows, each its own constant; 0 for the others.
uint32_t rowsOf(uint32_t op) {
    switch (op) {
    case kM4x4:
    case kM3x4:
        return 4;
    case kM4x3:
    case kM3x3:
        return 3;
    case kM3x2:
        return 2;
    default:
        return 0;
    }
}

float dot(const ShaderValue &a, const ShaderValue &b, int n) {
    float sum = 0;
    for (size_t i = 0; i < size_t(n); ++i)
        sum += a[i] * b[i];
    return sum;
}

float log2Of(float v) {
    return v != 0 ? maths::log2(std::fabs(v)) : -kMost;
}

ShaderValue lit(const ShaderValue &v) {
    constexpr float kMostPower = 127.9961f; // in 8.8 fixed point
    const float power = std::clamp(v[3], -kMostPower, kMostPower);
    return {1, v[0] > 0 ? v[0] : 0, v[0] > 0 && v[1] > 0 ? maths::pow(v[1], power) : 0, 1};
}

} // namespace

std::optional<uint32_t> ShaderTokens::next() {
    constexpr size_t kMostTokens = 0x10000;
    if (_taken.size() >= kMostTokens || !_cpu->valid(_at, 4))
        return std::nullopt;
    _taken.push_back(_cpu->read32(_at));
    _at += 4;
    return _taken.back();
}

std::optional<uint32_t> ShaderTokens::nextInstruction() {
    std::optional<uint32_t> token = next();
    while (token && (*token & 0xffff) == kComment) {
        for (uint32_t left = *token >> 16 & 0x7fff; left; --left)
            if (!next())
                return std::nullopt;
        token = next();
    }
    return token;
}

std::optional<ShaderConstant> ShaderTokens::constant() {
    const std::optional<uint32_t> to = next();
    if (!to)
        return std::nullopt;
    ShaderConstant constant{ShaderTarget(*to).index, {}};
    for (float &v : constant.value) {
        const std::optional<uint32_t> bits = next();
        if (!bits)
            return std::nullopt;
        v = std::bit_cast<float>(*bits);
    }
    return constant;
}

ShaderSource::ShaderSource(uint32_t token)
    : file(uint8_t(token >> 28 & 7)), modifier(uint8_t(token >> 24 & 0xf)), relative(token & 0x2000),
      index(uint16_t(token & 0xfff)) {
    for (uint32_t i = 0; i < 4; ++i)
        swizzle[i] = uint8_t(token >> (16 + 2 * i) & 3);
}

ShaderTarget::ShaderTarget(uint32_t token)
    : file(uint8_t(token >> 28 & 7)), mask(uint8_t(token >> 16 & 0xf)), saturate(token >> 20 & 1),
      shift(int8_t(int32_t(token << 4) >> 28)), index(uint16_t(token & 0xfff)) {
}

bool VertexShader::allows(const Instruction &in, uint32_t sources) {
    const auto readable = [](const ShaderSource &s, uint32_t rows) {
        if (s.modifier > 1 || (s.relative && s.file != kConst))
            return false;
        const uint32_t last = s.index + rows - 1;
        return s.file == kTemp    ? last < kTemps
               : s.file == kInput ? last < kInputs
                                  : s.file == kConst && last < kConstants;
    };
    const uint32_t rows = std::max(rowsOf(in.op), 1u);
    for (uint32_t i = 0; i < sources; ++i)
        if (!readable(in.from[i], i == 1 ? rows : 1))
            return false;
    if (in.to.saturate || in.to.shift)
        return false;
    switch (in.to.file) {
    case kTemp:
        return in.to.index < kTemps;
    case kAddress:
        return in.op == kMov && in.to.index == 0;
    case kRasterizer:
        return in.to.index < 3;
    case kColor:
        return in.to.index < 2;
    case kCoordinate:
        return in.to.index < 8;
    default:
        return false;
    }
}

std::optional<VertexShader> VertexShader::read(const Cpu &c, uint32_t at) {
    constexpr size_t kMostInstructions = 128;
    ShaderTokens from(c, at);
    const std::optional<uint32_t> version = from.next();
    if (version != 0xfffe0100u && version != 0xfffe0101u)
        return std::nullopt;
    VertexShader shader;
    while (true) {
        const std::optional<uint32_t> token = from.nextInstruction();
        if (!token)
            return std::nullopt;
        Instruction in;
        in.op = *token & 0xffff;
        if (in.op == kEnd)
            break;
        if (in.op == kNop)
            continue;
        if (in.op == kDef) {
            const std::optional<ShaderConstant> constant = from.constant();
            if (!constant || constant->index >= kConstants)
                return std::nullopt;
            shader.defined.push_back(*constant);
            continue;
        }
        const std::optional<uint32_t> sources = sourcesOf(in.op);
        const std::optional<uint32_t> to = sources ? from.next() : std::nullopt;
        if (!to)
            return std::nullopt;
        in.to = ShaderTarget(*to);
        for (uint32_t i = 0; i < *sources; ++i) {
            const std::optional<uint32_t> source = from.next();
            if (!source)
                return std::nullopt;
            in.from[i] = ShaderSource(*source);
        }
        if (!allows(in, *sources) || shader._instructions.size() >= kMostInstructions)
            return std::nullopt;
        shader.writesPointSize = shader.writesPointSize || (in.to.file == kRasterizer && in.to.index == 2);
        shader._instructions.push_back(in);
    }
    shader.tokens = from.taken();
    return shader;
}

void VertexShader::run(const std::array<ShaderValue, kInputs> &inputs, const Constants &constants, Output &out) const {
    std::array<ShaderValue, kTemps> temps{};
    int64_t address = 0;
    ShaderValue fog{1, 1, 1, 1};
    ShaderValue size{};
    // `row` registers on from the one named (a matrix's).
    const auto read = [&](const ShaderSource &s, uint32_t row) {
        const ShaderValue *from = nullptr;
        if (s.file == kConst) {
            const int64_t i = int64_t(s.index) + row + (s.relative ? address : 0);
            if (i < 0 || i >= int64_t(kConstants))
                return ShaderValue{};
            from = &constants[size_t(i)];
        } else {
            from = s.file == kInput ? &inputs[s.index + row] : &temps[s.index + row];
        }
        ShaderValue v;
        for (size_t i = 0; i < 4; ++i)
            v[i] = s.modifier ? -(*from)[s.swizzle[i]] : (*from)[s.swizzle[i]];
        return v;
    };
    for (const Instruction &in : _instructions) {
        const ShaderValue a = read(in.from[0], 0);
        ShaderValue b{};
        ShaderValue r{};
        const auto each = [&r](const auto &f) {
            for (size_t i = 0; i < 4; ++i)
                r[i] = f(i);
        };
        const uint32_t rows = rowsOf(in.op);
        if (!rows && sourcesOf(in.op) != 1)
            b = read(in.from[1], 0);
        switch (in.op) {
        case kMov:
            r = a;
            break;
        case kAdd:
            each([&](size_t i) { return a[i] + b[i]; });
            break;
        case kSub:
            each([&](size_t i) { return a[i] - b[i]; });
            break;
        case kMad: {
            const ShaderValue c = read(in.from[2], 0);
            each([&](size_t i) { return a[i] * b[i] + c[i]; });
            break;
        }
        case kMul:
            each([&](size_t i) { return a[i] * b[i]; });
            break;
        case kRcp:
            r.fill(a[0] != 0 ? 1 / a[0] : kMost);
            break;
        case kRsq:
            r.fill(a[0] != 0 ? 1 / std::sqrt(std::fabs(a[0])) : kMost);
            break;
        case kDp3:
            r.fill(dot(a, b, 3));
            break;
        case kDp4:
            r.fill(dot(a, b, 4));
            break;
        case kMin:
            each([&](size_t i) { return a[i] < b[i] ? a[i] : b[i]; });
            break;
        case kMax:
            each([&](size_t i) { return a[i] >= b[i] ? a[i] : b[i]; });
            break;
        case kSlt:
            each([&](size_t i) { return a[i] < b[i] ? 1.0f : 0.0f; });
            break;
        case kSge:
            each([&](size_t i) { return a[i] >= b[i] ? 1.0f : 0.0f; });
            break;
        case kExp:
            r.fill(maths::exp2(a[0]));
            break;
        case kExpP: { // the whole and the fraction apart, for a program's own approximation
            const float whole = std::floor(a[0]);
            r = {maths::exp2(whole), a[0] - whole, maths::exp2(a[0]), 1};
            break;
        }
        case kLog:
        case kLogP:
            r.fill(log2Of(a[0]));
            break;
        case kLit:
            r = lit(a);
            break;
        case kDst:
            r = {1, a[1] * b[1], a[2], b[3]};
            break;
        case kFrc:
            each([&](size_t i) { return a[i] - std::floor(a[i]); });
            break;
        default: // a matrix, a row for each component
            for (uint32_t row = 0; row < rows; ++row)
                r[row] = dot(a, read(in.from[1], row), in.op == kM4x4 || in.op == kM4x3 ? 4 : 3);
            break;
        }
        if (in.to.file == kAddress) {
            // Rounded down, as the first processors with vertex shaders did
            // it (NV_vertex_program's ARL). Microsoft's reference says to
            // nearest, which is later versions' way.
            constexpr float kFar = 1 << 20; // past every constant, and an int64_t holds it
            address = r[0] >= -kFar && r[0] <= kFar ? int64_t(std::floor(r[0])) : int64_t(kFar);
            continue;
        }
        ShaderValue *to = nullptr;
        switch (in.to.file) {
        case kTemp:
            to = &temps[in.to.index];
            break;
        case kRasterizer:
            to = in.to.index == 0 ? &out.position : in.to.index == 1 ? &fog : &size;
            break;
        case kColor:
            to = &out.colors[in.to.index];
            break;
        default:
            to = &out.coordinates[in.to.index];
            break;
        }
        for (size_t i = 0; i < 4; ++i)
            if (in.to.mask >> i & 1)
                (*to)[i] = r[i];
    }
    out.fog = std::clamp(fog[0], 0.0f, 1.0f);
    out.pointSize = size[0];
    for (ShaderValue &color : out.colors)
        for (float &v : color)
            v = std::clamp(v, 0.0f, 1.0f);
}

} // namespace reluva::x86::dx
