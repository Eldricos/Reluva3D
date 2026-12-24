// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Pixel shaders: what each instruction does is as Microsoft's shader
// reference has it.

#include "emulation/x86/directx/shader.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <utility>

namespace reluva::x86::dx {

namespace {

// D3DSHADER_INSTRUCTION_OPCODE_TYPE; those from kTexReg2Rgb on are 8.1's.
enum Op : uint32_t {
    kNop = 0,
    kMov = 1,
    kAdd = 2,
    kSub = 3,
    kMad = 4,
    kMul = 5,
    kDp3 = 8,
    kDp4 = 9,
    kLrp = 18,
    kTexCoord = 64, // 1.4's texcrd
    kTexKill = 65,
    kTex = 66, // 1.4's texld
    kTexBem = 67,
    kTexBemL = 68,
    kTexReg2Ar = 69,
    kTexReg2Gb = 70,
    kTexM3x2Pad = 71,
    kTexM3x2Tex = 72,
    kTexM3x3Pad = 73,
    kTexM3x3Tex = 74,
    kTexM3x3Spec = 76,
    kTexM3x3VSpec = 77,
    kCnd = 80,
    kDef = 81,
    kTexReg2Rgb = 82,
    kTexDp3Tex = 83,
    kTexM3x2Depth = 84,
    kTexDp3 = 85,
    kTexM3x3 = 86,
    kTexDepth = 87,
    kCmp = 88,
    kBem = 89,
    kPhase = 0xfffd,
    kEnd = 0xffff
};

// D3DSHADER_PARAM_REGISTER_TYPE.
enum File : uint8_t { kTemp = 0, kInput = 1, kConst = 2, kTexture = 3 };

// D3DSHADER_PARAM_SRCMOD_TYPE.
enum Modifier : uint8_t {
    kNone = 0,
    kNegated = 1,
    kBias = 2,
    kBiasNegated = 3,
    kSigned = 4,
    kSignedNegated = 5,
    kComplement = 6,
    kTwice = 7,
    kTwiceNegated = 8,
    kByZ = 9,
    kByW = 10
};

constexpr uint32_t kInputs = 2;

bool onTextures(uint32_t op) {
    return op >= kTexCoord && op <= kTexDepth && op != kCnd;
}

// How many registers an instruction reads besides its destination;
// nothing for one version 1.`minor` hasn't got.
std::optional<uint32_t> sourcesOf(uint32_t op, uint32_t minor) {
    const auto from = [minor](uint32_t least, uint32_t most, uint32_t sources) {
        return minor >= least && minor <= most ? std::optional(sources) : std::nullopt;
    };
    switch (op) {
    case kMov:
        return 1;
    case kAdd:
    case kSub:
    case kMul:
    case kDp3:
        return 2;
    case kMad:
    case kLrp:
    case kCnd:
        return 3;
    case kDp4:
        return from(2, 4, 2);
    case kCmp:
        return from(2, 4, 3);
    case kBem:
        return from(4, 4, 2);
    case kTexCoord:
    case kTex:
        return minor == 4 ? 1 : 0;
    case kTexKill:
        return 0;
    case kTexBem:
    case kTexBemL:
    case kTexReg2Ar:
    case kTexReg2Gb:
    case kTexM3x2Pad:
    case kTexM3x2Tex:
    case kTexM3x3Pad:
    case kTexM3x3Tex:
    case kTexM3x3VSpec:
        return from(0, 3, 1);
    case kTexM3x3Spec:
        return from(0, 3, 2);
    case kTexReg2Rgb:
    case kTexDp3Tex:
    case kTexDp3:
    case kTexM3x3:
        return from(2, 3, 1);
    case kTexM3x2Depth:
        return from(3, 3, 1);
    case kTexDepth:
        return from(4, 4, 0);
    default:
        return std::nullopt;
    }
}

float dot(const ShaderValue &a, const ShaderValue &b, int n) {
    float sum = 0;
    for (size_t i = 0; i < size_t(n); ++i)
        sum += a[i] * b[i];
    return sum;
}

float limited(float v, float most) {
    return v > -most ? std::min(v, most) : -most; // not a number: the least
}

float modified(float v, uint8_t modifier) {
    switch (modifier) {
    case kNegated:
        return -v;
    case kBias:
        return v - 0.5f;
    case kBiasNegated:
        return 0.5f - v;
    case kSigned:
        return 2 * v - 1;
    case kSignedNegated:
        return 1 - 2 * v;
    case kComplement:
        return 1 - v;
    case kTwice:
        return 2 * v;
    case kTwiceNegated:
        return -2 * v;
    default:
        return v;
    }
}

// 2 (N.E / N.N) N - E.
ShaderValue reflected(const ShaderValue &n, const ShaderValue &e) {
    const float length = dot(n, n, 3);
    const float k = length > 0 ? 2 * dot(n, e, 3) / length : 0;
    return {k * n[0] - e[0], k * n[1] - e[1], k * n[2] - e[2], 1};
}

} // namespace

void projectLast(ShaderValue &coordinates, uint32_t transformFlags) {
    const uint32_t count = transformFlags & 0xff;
    if ((transformFlags & 0x100) && count >= 1 && count <= 4)
        coordinates[3] = coordinates[count - 1];
}

bool PixelShader::allows(const Instruction &in, uint32_t sources) const {
    const uint32_t temps = latest() ? 6 : 2;
    const uint32_t coordinates = latest() ? 6 : 4;
    const bool textures = onTextures(in.op);
    for (uint32_t i = 0; i < sources; ++i) {
        const ShaderSource &s = in.from[i];
        if (s.relative || s.modifier > kByW || (s.modifier >= kByZ && !(latest() && textures)))
            return false;
        const bool there = s.file == kTemp      ? s.index < temps
                           : s.file == kInput   ? s.index < kInputs
                           : s.file == kConst   ? s.index < kConstants
                           : s.file == kTexture ? s.index < coordinates && (textures || !latest())
                                                : false;
        if (!there)
            return false;
    }
    if (in.to.file == kTemp)
        return in.to.index < temps && (latest() || !textures);
    return in.to.file == kTexture && in.to.index < coordinates && (!latest() || in.op == kTexKill);
}

bool PixelShader::note(const Instruction &in) {
    const uint32_t to = in.to.index;
    if (!onTextures(in.op))
        return true;
    bool samples = true;
    switch (in.op) {
    case kTexCoord:
    case kTexKill:
    case kTexM3x2Pad:
    case kTexM3x3Pad:
    case kTexDp3:
    case kTexM3x3:
        samples = false;
        break;
    case kTexM3x2Depth:
    case kTexDepth:
        samples = false;
        writesDepth = true;
        break;
    default:
        break;
    }
    if (samples)
        stages = std::max(stages, to + 1);
    if (!latest()) {
        // Rows before this one's have their own coordinates.
        const uint32_t before = in.op == kTexM3x2Tex || in.op == kTexM3x2Depth   ? 1
                                : in.op >= kTexM3x3Tex && in.op <= kTexM3x3VSpec ? 2
                                : in.op == kTexM3x3                              ? 2
                                                                                 : 0;
        if (to < before)
            return false;
        _sets = std::max(_sets, to + 1);
        if (in.op == kTex || in.op == kTexBem || in.op == kTexBemL)
            lookups[to].set = int(to);
        return true;
    }
    if (in.op == kTexDepth)
        return in.to.index == 5;
    const bool killing = in.op == kTexKill;
    if (killing ? in.to.file != kTexture : in.from[0].file != kTexture)
        return true;
    // "The same .xyz or .xyw modifier must be applied to every read of an
    // individual t(n) register" (texld): so three parts of each do.
    const uint32_t set = killing ? to : in.from[0].index;
    const bool divided = !killing && in.from[0].modifier == kByW;
    const uint8_t third = divided || (!killing && in.from[0].swizzle[2] == 3) ? 3 : 2;
    if (_third[set] && _third[set] != third)
        return false;
    _third[set] = third;
    _sets = std::max(_sets, set + 1);
    if (samples && !killing)
        lookups[to] = {int(set), divided};
    return true;
}

std::optional<PixelShader> PixelShader::read(const Cpu &c, uint32_t at) {
    constexpr size_t kMostInstructions = 64;
    ShaderTokens from(c, at);
    const uint32_t version = from.next().value_or(0);
    if (version < 0xffff0100u || version > 0xffff0104u)
        return std::nullopt;
    PixelShader shader;
    shader._minor = version & 0xff;
    shader._parts = shader.latest() ? 3 : 4;
    while (true) {
        const std::optional<uint32_t> token = from.nextInstruction();
        if (!token)
            return std::nullopt;
        Instruction in;
        in.op = *token & 0xffff;
        in.paired = *token & 0x40000000;
        if (in.op == kEnd)
            break;
        if (in.op == kNop || (in.op == kPhase && shader.latest()))
            continue;
        if (in.op == kDef) {
            const std::optional<ShaderConstant> constant = from.constant();
            if (!constant || constant->index >= kConstants)
                return std::nullopt;
            shader.defined.push_back(*constant);
            continue;
        }
        const std::optional<uint32_t> sources = sourcesOf(in.op, shader._minor);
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
        if (!shader.allows(in, *sources) || !shader.note(in) || shader._instructions.size() >= kMostInstructions)
            return std::nullopt;
        shader._instructions.push_back(in);
    }
    shader.tokens = from.taken();
    return shader;
}

void PixelShader::pack(const std::array<ShaderValue, 8> &coordinates, float specularAlpha, float *out) const {
    for (uint32_t set = 0; set < _sets; ++set) {
        *out++ = coordinates[set][0];
        *out++ = coordinates[set][1];
        if (latest()) {
            *out++ = coordinates[set][std::max<size_t>(_third[set], 2)];
        } else {
            *out++ = coordinates[set][2];
            *out++ = coordinates[set][3];
        }
    }
    *out++ = specularAlpha;
    if (packed() > _sets * _parts + 1)
        *out = 0;
}

// A stage's result is held to 0 to 1 and a register's isn't, so only the
// last instruction may make anything outside that.
std::optional<std::vector<PixelShader::StageStep>> PixelShader::asStages(const Constants &constants) const {
    constexpr uint32_t kDiffuse = 0;
    constexpr uint32_t kCurrent = 1;
    constexpr uint32_t kSampled = 2;
    std::vector<StageStep> steps;
    std::array<bool, 4> loaded{};
    bool within = true; // what r0 holds is from 0 to 1
    if (latest())
        return std::nullopt;
    for (const Instruction &in : _instructions) {
        if (in.op == kTex && steps.empty()) {
            loaded[in.to.index] = true;
            continue;
        }
        const uint32_t stage = uint32_t(steps.size());
        if (!within || stage >= 8 || in.paired || in.to.file != kTemp || in.to.index != 0 || in.to.mask != 0xf ||
            in.to.shift || onTextures(in.op))
            return std::nullopt;
        StageStep step;
        std::optional<uint32_t> constant; // a stage has one
        const uint32_t sources = sourcesOf(in.op, _minor).value_or(0);
        std::array<uint32_t, 3> args{kCurrent, kCurrent, kCurrent};
        for (uint32_t i = 0; i < sources; ++i) {
            const ShaderSource &s = in.from[i];
            if (s.modifier != kNone || s.swizzle != std::array<uint8_t, 4>{0, 1, 2, 3})
                return std::nullopt;
            if (s.file == kInput && s.index == 0) {
                args[i] = kDiffuse;
            } else if (s.file == kTemp && s.index == 0 && stage) {
                args[i] = kCurrent;
            } else if (s.file == kTexture && s.index == stage && loaded[stage]) {
                args[i] = kSampled;
            } else if (s.file == kConst && constant.value_or(s.index) == s.index) {
                args[i] = kConstantArgument;
                for (size_t k = 0; k < 4; ++k) {
                    step.constant[k] = limited(constants[s.index][k], 1);
                    within = within && step.constant[k] >= 0;
                }
                constant = s.index;
            } else {
                return std::nullopt;
            }
        }
        switch (in.op) {
        case kMov:
            step.op = 2; // SELECTARG1
            step.args = {kCurrent, args[0], kCurrent};
            break;
        case kMul:
            step.op = 4; // MODULATE
            step.args = {kCurrent, args[0], args[1]};
            break;
        case kAdd:
        case kSub:
            step.op = in.op == kAdd ? 7 : 10; // ADD, SUBTRACT
            step.args = {kCurrent, args[0], args[1]};
            within = in.to.saturate;
            break;
        case kMad:
            step.op = 25; // MULTIPLYADD, whose argument 0 is added
            step.args = {args[2], args[0], args[1]};
            within = in.to.saturate;
            break;
        case kLrp:
            step.op = 26; // LERP, by argument 0
            step.args = args;
            break;
        default:
            return std::nullopt;
        }
        within = within || in.to.saturate;
        steps.push_back(step);
    }
    return steps.empty() ? std::nullopt : std::optional(steps);
}

ShaderValue PixelShader::coordinates(const float *packed, uint32_t set) const {
    const float *t = packed + size_t(set) * _parts;
    if (!latest())
        return {t[0], t[1], t[2], t[3]};
    return _third[set] == 3 ? ShaderValue{t[0], t[1], 0, t[2]} : ShaderValue{t[0], t[1], t[2], 1};
}

bool PixelShader::run(const PixelProgram &program, const float *attributes, const PixelTextures &textures,
                      Output &out) const {
    const float *coords = attributes + 8;
    std::array<ShaderValue, 6> temps{};
    std::array<ShaderValue, 4> texels{}; // the t registers, before version 1.4
    std::array<ShaderValue, kInputs> colors{
        ShaderValue{attributes[0], attributes[1], attributes[2], attributes[3]},
        ShaderValue{attributes[4], attributes[5], attributes[6], specularAlpha(coords)}};
    for (ShaderValue &color : colors)
        for (float &v : color)
            v = std::clamp(v, 0.0f, 1.0f);

    const auto read = [&](const ShaderSource &s) {
        ShaderValue from;
        if (s.file == kTexture && latest()) {
            from = coordinates(coords, s.index);
        } else if (s.file == kConst) {
            for (size_t i = 0; i < 4; ++i)
                from[i] = limited(program.constants[s.index][i], 1);
        } else {
            from = s.file == kTemp ? temps[s.index] : s.file == kInput ? colors[s.index] : texels[s.index];
        }
        ShaderValue v;
        for (size_t i = 0; i < 4; ++i)
            v[i] = modified(from[s.swizzle[i]], s.modifier);
        if (s.modifier >= kByZ) {
            const float by = from[s.modifier == kByZ ? 2 : 3];
            if (by != 0)
                v[0] /= by, v[1] /= by;
        }
        return v;
    };
    const auto write = [&](const ShaderTarget &to, const ShaderValue &v) {
        ShaderValue &at = to.file == kTexture ? texels[to.index] : temps[to.index];
        const float scale = std::ldexp(1.0f, to.shift);
        for (size_t i = 0; i < 4; ++i)
            if (to.mask >> i & 1)
                at[i] = to.saturate ? std::clamp(limited(v[i] * scale, kMostValue), 0.0f, 1.0f)
                                    : limited(v[i] * scale, kMostValue);
    };
    // A stage's own coordinates, as `tex` samples with them.
    const auto place = [&](uint32_t stage) {
        ShaderValue t = coordinates(coords, stage);
        if (program.stages[stage].projected && t[3] != 0)
            t[0] /= t[3], t[1] /= t[3], t[2] /= t[3];
        return t;
    };

    std::array<float, 2> rows{}; // of a matrix, by the pads before its last row
    uint32_t padded = 0;
    const Instruction *held = nullptr; // written with the one paired with it
    ShaderValue heldValue{};
    for (size_t at = 0; at < _instructions.size(); ++at) {
        const Instruction &in = _instructions[at];
        const uint32_t to = in.to.index;
        const ShaderValue a = read(in.from[0]);
        ShaderValue r{};
        const auto each = [&r](const auto &f) {
            for (size_t i = 0; i < 4; ++i)
                r[i] = f(i);
        };
        // The matrix's last row, before version 1.4: the vector the rows make.
        const auto product = [&]() -> ShaderValue {
            const float last = dot(coordinates(coords, to), a, 3);
            const uint32_t n = std::exchange(padded, 0);
            return n > 1 ? ShaderValue{rows[0], rows[1], last, 1} : ShaderValue{rows[0], last, 0, 1};
        };
        const auto sampled = [&](const ShaderValue &t) { return textures.sample(to, t); };
        switch (in.op) {
        case kMov:
            r = a;
            break;
        case kAdd: {
            const ShaderValue b = read(in.from[1]);
            each([&](size_t i) { return a[i] + b[i]; });
            break;
        }
        case kSub: {
            const ShaderValue b = read(in.from[1]);
            each([&](size_t i) { return a[i] - b[i]; });
            break;
        }
        case kMul: {
            const ShaderValue b = read(in.from[1]);
            each([&](size_t i) { return a[i] * b[i]; });
            break;
        }
        case kDp3:
            r.fill(dot(a, read(in.from[1]), 3));
            break;
        case kDp4:
            r.fill(dot(a, read(in.from[1]), 4));
            break;
        case kMad:
        case kLrp:
        case kCnd:
        case kCmp: {
            const ShaderValue b = read(in.from[1]);
            const ShaderValue c = read(in.from[2]);
            each([&](size_t i) {
                return in.op == kMad   ? a[i] * b[i] + c[i]
                       : in.op == kLrp ? c[i] + a[i] * (b[i] - c[i])
                       : in.op == kCnd ? (a[i] > 0.5f ? b[i] : c[i])
                                       : (a[i] >= 0 ? b[i] : c[i]);
            });
            break;
        }
        case kBem: {
            const ShaderValue b = read(in.from[1]);
            const auto &m = program.stages[to].bump;
            r = {a[0] + m[0] * b[0] + m[2] * b[1], a[1] + m[1] * b[0] + m[3] * b[1], 0, 0};
            break;
        }
        case kTexCoord:
            if (latest()) {
                r = a;
            } else {
                r = coordinates(coords, to);
                r[3] = 1;
                for (float &v : r)
                    v = std::clamp(v, 0.0f, 1.0f);
            }
            break;
        case kTexKill: {
            const ShaderValue t = in.to.file == kTemp ? temps[to] : coordinates(coords, to);
            if (t[0] < 0 || t[1] < 0 || t[2] < 0)
                return false;
            continue;
        }
        case kTex:
            r = sampled(latest() ? a : place(to));
            break;
        case kTexBem:
        case kTexBemL: {
            const PixelProgram::Stage &stage = program.stages[to];
            const auto &m = stage.bump;
            ShaderValue t = place(to);
            t[0] += m[0] * a[0] + m[2] * a[1];
            t[1] += m[1] * a[0] + m[3] * a[1];
            r = sampled(t);
            if (in.op == kTexBemL)
                for (float &v : r)
                    v *= a[2] * stage.luminanceScale + stage.luminanceOffset;
            break;
        }
        case kTexReg2Ar:
            r = sampled({a[3], a[0], 0, 1});
            break;
        case kTexReg2Gb:
            r = sampled({a[1], a[2], 0, 1});
            break;
        case kTexReg2Rgb:
            r = sampled(a);
            break;
        case kTexM3x2Pad:
        case kTexM3x3Pad:
            rows[padded & 1] = dot(coordinates(coords, to), a, 3);
            ++padded;
            continue;
        case kTexM3x2Tex:
        case kTexM3x3Tex:
            r = sampled(product());
            break;
        case kTexM3x3Spec:
            r = sampled(reflected(product(), read(in.from[1])));
            break;
        case kTexM3x3VSpec: {
            const ShaderValue eye{coordinates(coords, to - 2)[3], coordinates(coords, to - 1)[3],
                                  coordinates(coords, to)[3], 0};
            r = sampled(reflected(product(), eye));
            break;
        }
        case kTexM3x3:
            r = product();
            break;
        case kTexDp3:
            r.fill(dot(coordinates(coords, to), a, 3));
            break;
        case kTexDp3Tex:
            r = sampled({dot(coordinates(coords, to), a, 3), 0, 0, 1});
            break;
        case kTexM3x2Depth: {
            const ShaderValue zw = product();
            out.depth = zw[1] != 0 ? zw[0] / zw[1] : 1;
            continue;
        }
        default: // kTexDepth
            out.depth = temps[to][1] != 0 ? temps[to][0] / temps[to][1] : 1;
            continue;
        }
        if (at + 1 < _instructions.size() && _instructions[at + 1].paired && !held) {
            held = &in;
            heldValue = r;
            continue;
        }
        if (held)
            write(std::exchange(held, nullptr)->to, heldValue);
        write(in.to, r);
    }
    out.color = temps[0];
    for (float &v : out.color)
        v = std::clamp(v, 0.0f, 1.0f);
    return true;
}

} // namespace reluva::x86::dx
