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
        in.sources = uint8_t(*sources);
        in.rows = uint8_t(rowsOf(in.op));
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

void VertexShader::run(Batch &batch, const Constants &constants) const {
    using Lane = std::array<float, kLanes>;
    const size_t n = std::min<size_t>(batch.count, kLanes);
    std::array<Lanes, kTemps> temps{};
    std::array<int64_t, kLanes> address{};
    Lanes fog;
    for (Lane &c : fog)
        c.fill(1);
    Lanes size{};
    batch.position = {};
    for (Lanes &color : batch.colors)
        for (size_t i = 0; i < 4; ++i)
            color[i].fill(&color == &batch.colors[0] ? 1.0f : 0.0f);
    for (Lanes &coordinates : batch.coordinates) {
        coordinates = {};
        coordinates[3].fill(1);
    }
    // `row` registers on from the one named (a matrix's).
    const auto read = [&](const ShaderSource &s, uint32_t row, Lanes &v) {
        if (s.file == kConst) {
            for (size_t l = 0; l < n; ++l) {
                const int64_t i = int64_t(s.index) + row + (s.relative ? address[l] : 0);
                if (i < 0 || i >= int64_t(kConstants)) {
                    for (Lane &c : v)
                        c[l] = 0;
                    continue;
                }
                const ShaderValue &from = constants[size_t(i)];
                for (size_t c = 0; c < 4; ++c)
                    v[c][l] = s.modifier ? -from[s.swizzle[c]] : from[s.swizzle[c]];
            }
            return;
        }
        const Lanes &from = s.file == kInput ? batch.inputs[s.index + row] : temps[s.index + row];
        for (size_t c = 0; c < 4; ++c) {
            const Lane &part = from[s.swizzle[c]];
            for (size_t l = 0; l < n; ++l)
                v[c][l] = s.modifier ? -part[l] : part[l];
        }
    };
    Lanes a;
    Lanes b;
    Lanes third;
    Lanes r;
    Lanes matrixRow;
    for (const Instruction &in : _instructions) {
        read(in.from[0], 0, a);
        if (!in.rows && in.sources > 1)
            read(in.from[1], 0, b);
        const auto each = [&](const auto &f) {
            for (size_t c = 0; c < 4; ++c)
                for (size_t l = 0; l < n; ++l)
                    r[c][l] = f(c, l);
        };
        // One value for all four components, from the lane's.
        const auto all = [&](const auto &f) {
            for (size_t l = 0; l < n; ++l) {
                const float v = f(l);
                for (Lane &c : r)
                    c[l] = v;
            }
        };
        // A lane's four, from the lane's.
        const auto whole = [&](const auto &f) {
            for (size_t l = 0; l < n; ++l) {
                const ShaderValue v = f(l);
                for (size_t c = 0; c < 4; ++c)
                    r[c][l] = v[c];
            }
        };
        const auto lane = [](const Lanes &v, size_t l) { return ShaderValue{v[0][l], v[1][l], v[2][l], v[3][l]}; };
        switch (in.op) {
        case kMov:
            r = a;
            break;
        case kAdd:
            each([&](size_t c, size_t l) { return a[c][l] + b[c][l]; });
            break;
        case kSub:
            each([&](size_t c, size_t l) { return a[c][l] - b[c][l]; });
            break;
        case kMad:
            read(in.from[2], 0, third);
            each([&](size_t c, size_t l) { return a[c][l] * b[c][l] + third[c][l]; });
            break;
        case kMul:
            each([&](size_t c, size_t l) { return a[c][l] * b[c][l]; });
            break;
        case kRcp:
            all([&](size_t l) { return a[0][l] != 0 ? 1 / a[0][l] : kMost; });
            break;
        case kRsq:
            all([&](size_t l) { return a[0][l] != 0 ? 1 / std::sqrt(std::fabs(a[0][l])) : kMost; });
            break;
        case kDp3:
            all([&](size_t l) { return dot(lane(a, l), lane(b, l), 3); });
            break;
        case kDp4:
            all([&](size_t l) { return dot(lane(a, l), lane(b, l), 4); });
            break;
        case kMin:
            each([&](size_t c, size_t l) { return a[c][l] < b[c][l] ? a[c][l] : b[c][l]; });
            break;
        case kMax:
            each([&](size_t c, size_t l) { return a[c][l] >= b[c][l] ? a[c][l] : b[c][l]; });
            break;
        case kSlt:
            each([&](size_t c, size_t l) { return a[c][l] < b[c][l] ? 1.0f : 0.0f; });
            break;
        case kSge:
            each([&](size_t c, size_t l) { return a[c][l] >= b[c][l] ? 1.0f : 0.0f; });
            break;
        case kExp:
            all([&](size_t l) { return maths::exp2(a[0][l]); });
            break;
        case kExpP: // the whole and the fraction apart, for a program's own approximation
            whole([&](size_t l) {
                const float integer = std::floor(a[0][l]);
                return ShaderValue{maths::exp2(integer), a[0][l] - integer, maths::exp2(a[0][l]), 1};
            });
            break;
        case kLog:
        case kLogP:
            all([&](size_t l) { return log2Of(a[0][l]); });
            break;
        case kLit:
            whole([&](size_t l) { return lit(lane(a, l)); });
            break;
        case kDst:
            whole([&](size_t l) { return ShaderValue{1, a[1][l] * b[1][l], a[2][l], b[3][l]}; });
            break;
        case kFrc:
            each([&](size_t c, size_t l) { return a[c][l] - std::floor(a[c][l]); });
            break;
        default: // a matrix, a row for each component
            r = {};
            for (uint32_t m = 0; m < in.rows; ++m) {
                read(in.from[1], m, matrixRow);
                const int parts = in.op == kM4x4 || in.op == kM4x3 ? 4 : 3;
                for (size_t l = 0; l < n; ++l)
                    r[m][l] = dot(lane(a, l), lane(matrixRow, l), parts);
            }
            break;
        }
        if (in.to.file == kAddress) {
            // Rounded down, as the first processors with vertex shaders did
            // it (NV_vertex_program's ARL). Microsoft's reference says to
            // nearest, which is later versions' way.
            constexpr float kFar = 1 << 20; // past every constant, and an int64_t holds it
            for (size_t l = 0; l < n; ++l)
                address[l] = r[0][l] >= -kFar && r[0][l] <= kFar ? int64_t(std::floor(r[0][l])) : int64_t(kFar);
            continue;
        }
        Lanes *to = nullptr;
        switch (in.to.file) {
        case kTemp:
            to = &temps[in.to.index];
            break;
        case kRasterizer:
            to = in.to.index == 0 ? &batch.position : in.to.index == 1 ? &fog : &size;
            break;
        case kColor:
            to = &batch.colors[in.to.index];
            break;
        default:
            to = &batch.coordinates[in.to.index];
            break;
        }
        for (size_t c = 0; c < 4; ++c)
            if (in.to.mask >> c & 1)
                std::copy_n(r[c].begin(), n, (*to)[c].begin());
    }
    for (size_t l = 0; l < n; ++l) {
        batch.fog[l] = std::clamp(fog[0][l], 0.0f, 1.0f);
        batch.pointSize[l] = size[0][l];
    }
    for (Lanes &color : batch.colors)
        for (Lane &c : color)
            for (size_t l = 0; l < n; ++l)
                c[l] = std::clamp(c[l], 0.0f, 1.0f);
}

} // namespace reluva::x86::dx
