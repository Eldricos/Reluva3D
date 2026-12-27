// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/spirv.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <unordered_map>

namespace reluva::gfx::spirv {

namespace {

// The numbers of the SPIR-V specification's instructions, decorations,
// storage classes, dimensions and execution models read here.
enum Op : uint32_t {
    kOpEntryPoint = 15,
    kOpTypeBool = 20,
    kOpTypeInt = 21,
    kOpTypeFloat = 22,
    kOpTypeVector = 23,
    kOpTypeMatrix = 24,
    kOpTypeImage = 25,
    kOpTypeSampledImage = 27,
    kOpTypeArray = 28,
    kOpTypeRuntimeArray = 29,
    kOpTypeStruct = 30,
    kOpTypePointer = 32,
    kOpConstant = 43,
    kOpVariable = 59,
    kOpDecorate = 71,
    kOpMemberDecorate = 72,
};
enum Decoration : uint32_t {
    kBufferBlock = 3,
    kArrayStride = 6,
    kMatrixStride = 7,
    kBuiltIn = 11,
    kLocation = 30,
    kBinding = 33,
    kDescriptorSet = 34,
    kOffset = 35,
};
enum StorageClass : uint32_t {
    kUniformConstant = 0,
    kInput = 1,
    kUniform = 2,
    kOutput = 3,
    kPrivate = 6,
    kFunction = 7,
};
constexpr uint32_t kMagic = 0x07230203;
constexpr uint32_t kDim2D = 1;
constexpr uint32_t kDim3D = 2;
constexpr uint32_t kDimCube = 3;
constexpr uint32_t kModelVertex = 0;
constexpr uint32_t kModelFragment = 4;
// More ids than this is no shader an engine would write: refused rather
// than tables made that big.
constexpr uint32_t kMostIds = 1u << 20;
// Types nest no deeper than this in any shader here (a struct of arrays
// of structs...); deeper is refused, so a type naming itself can't loop.
constexpr int kDeepest = 16;

struct Type {
    uint32_t op = 0;
    std::vector<uint32_t> words; // its operands after the result id
};
struct Variable {
    uint32_t type; // a pointer's
    uint32_t id;
    uint32_t storage;
};
struct Decorations {
    bool builtIn = false;
    bool bufferBlock = false; // a storage buffer, in SPIR-V before 1.3's way
    bool hasLocation = false;
    bool hasBinding = false;
    bool hasSet = false;
    uint32_t location = 0;
    uint32_t binding = 0;
    uint32_t set = 0;
    uint32_t arrayStride = 0;
};

class Reader {
public:
    explicit Reader(uint32_t bound) : _types(bound), _decorations(bound), _constants(bound) {}

    Error instruction(uint32_t op, const uint32_t *w, uint32_t n) {
        // w[0] is the first operand; n operands.
        switch (op) {
        case kOpEntryPoint:
            if (n < 2)
                return bad();
            ++_entryPoints;
            _model = w[0];
            return {};
        case kOpDecorate:
            if (n < 2 || w[0] >= _types.size())
                return bad();
            decorate(_decorations[w[0]], w[1], w + 2, n - 2);
            return {};
        case kOpMemberDecorate:
            if (n < 3)
                return bad();
            if (w[2] == kOffset && n >= 4)
                _offsets[key(w[0], w[1])] = w[3];
            else if (w[2] == kMatrixStride && n >= 4)
                _matrixStrides[key(w[0], w[1])] = w[3];
            return {};
        case kOpConstant:
            if (n < 3 || w[1] >= _types.size())
                return bad();
            _constants[w[1]] = w[2];
            return {};
        case kOpVariable:
            if (n < 3 || w[0] >= _types.size() || w[1] >= _types.size())
                return bad();
            _variables.push_back({w[0], w[1], w[2]});
            return {};
        case kOpTypeBool:
        case kOpTypeInt:
        case kOpTypeFloat:
        case kOpTypeVector:
        case kOpTypeMatrix:
        case kOpTypeImage:
        case kOpTypeSampledImage:
        case kOpTypeArray:
        case kOpTypeRuntimeArray:
        case kOpTypeStruct:
        case kOpTypePointer:
            if (n < 1 || w[0] >= _types.size())
                return bad();
            _types[w[0]] = {op, std::vector<uint32_t>(w + 1, w + n)};
            return {};
        default:
            return {};
        }
    }

    Error finish(Module &out) {
        out.entryPoints = _entryPoints;
        out.stage = _model == kModelVertex     ? Stage::kVertex
                    : _model == kModelFragment ? Stage::kFragment
                                               : Stage::kOther;
        for (const Variable &v : _variables) {
            const Type *pointer = type(v.type);
            if (!pointer || pointer->op != kOpTypePointer || pointer->words.size() < 2)
                return bad();
            const Decorations &d = _decorations[v.id];
            if (v.storage == kInput) {
                if (!d.builtIn && !d.hasLocation)
                    return bad();
                if (!d.builtIn)
                    out.inputs.push_back(d.location);
                continue;
            }
            if (v.storage == kOutput || v.storage == kPrivate || v.storage == kFunction)
                continue;
            // Every other variable is something bound from outside.
            Resource r;
            r.set = d.set;
            r.binding = d.binding;
            uint32_t of = pointer->words[1];
            const Type *t = type(of);
            if (t && (t->op == kOpTypeArray || t->op == kOpTypeRuntimeArray) && !t->words.empty()) {
                r.array = true;
                of = t->words[0];
                t = type(of);
            }
            if (v.storage == kUniformConstant && t && t->op == kOpTypeSampledImage && !t->words.empty()) {
                const Type *image = type(t->words[0]);
                if (!image || image->op != kOpTypeImage || image->words.size() < 6)
                    return bad();
                const uint32_t dim = image->words[1];
                r.kind = dim == kDim2D     ? ResourceKind::kSampler2D
                         : dim == kDimCube ? ResourceKind::kSamplerCube
                         : dim == kDim3D   ? ResourceKind::kSampler3D
                                           : ResourceKind::kOther;
                // Depth 1, arrayed 1 or multisampled 1 aren't textures as
                // the renderer binds them.
                r.plain = image->words[2] != 1 && image->words[3] == 0 && image->words[4] == 0;
            } else if (v.storage == kUniform && t && t->op == kOpTypeStruct && !_decorations[of].bufferBlock) {
                r.kind = ResourceKind::kUniformBlock;
                uint64_t bytes = 0;
                if (!size(of, 0, 0, bytes) || bytes > UINT32_MAX)
                    return bad();
                r.bytes = uint32_t(bytes);
            }
            if (!d.hasSet || !d.hasBinding)
                r.kind = ResourceKind::kOther;
            out.resources.push_back(r);
        }
        return {};
    }

private:
    static Error bad() { return Error::fail("Malformed SPIR-V"); }
    static uint64_t key(uint32_t id, uint32_t member) { return uint64_t(id) << 32 | member; }

    static void decorate(Decorations &d, uint32_t what, const uint32_t *w, uint32_t n) {
        const bool value = n >= 1;
        switch (what) {
        case kBuiltIn:
            d.builtIn = true;
            break;
        case kBufferBlock:
            d.bufferBlock = true;
            break;
        case kLocation:
            d.hasLocation = value;
            d.location = value ? w[0] : 0;
            break;
        case kBinding:
            d.hasBinding = value;
            d.binding = value ? w[0] : 0;
            break;
        case kDescriptorSet:
            d.hasSet = value;
            d.set = value ? w[0] : 0;
            break;
        case kArrayStride:
            d.arrayStride = value ? w[0] : 0;
            break;
        default:
            break;
        }
    }

    const Type *type(uint32_t id) const { return id < _types.size() && _types[id].op != 0 ? &_types[id] : nullptr; }

    // The bytes a type takes in a block laid out by its decorations: a
    // struct up to its last member's end, an array its length times its
    // stride, a matrix its columns times the stride its member gives.
    bool size(uint32_t id, uint32_t matrixStride, int depth, uint64_t &out) const {
        const Type *t = type(id);
        if (!t || depth > kDeepest)
            return false;
        const std::vector<uint32_t> &w = t->words;
        switch (t->op) {
        case kOpTypeBool:
            out = 4;
            return true;
        case kOpTypeInt:
        case kOpTypeFloat:
            out = w.empty() ? 0 : w[0] / 8;
            return !w.empty();
        case kOpTypeVector: {
            uint64_t one = 0;
            if (w.size() < 2 || !size(w[0], 0, depth + 1, one))
                return false;
            out = one * w[1];
            return true;
        }
        case kOpTypeMatrix:
            out = w.size() < 2 ? 0 : uint64_t(w[1]) * matrixStride;
            return w.size() >= 2 && matrixStride > 0;
        case kOpTypeArray: {
            if (w.size() < 2 || w[1] >= _constants.size())
                return false;
            const uint32_t stride = _decorations[id].arrayStride;
            out = uint64_t(_constants[w[1]]) * stride;
            return stride > 0;
        }
        case kOpTypeStruct: {
            uint64_t end = 0;
            for (uint32_t m = 0; m < w.size(); ++m) {
                auto offset = _offsets.find(key(id, m));
                if (offset == _offsets.end())
                    return false;
                auto stride = _matrixStrides.find(key(id, m));
                uint64_t bytes = 0;
                if (!size(w[m], stride == _matrixStrides.end() ? 0 : stride->second, depth + 1, bytes))
                    return false;
                end = std::max(end, offset->second + bytes);
            }
            out = end;
            return true;
        }
        default:
            return false;
        }
    }

    std::vector<Type> _types;
    std::vector<Decorations> _decorations;
    std::vector<uint32_t> _constants;
    std::unordered_map<uint64_t, uint32_t> _offsets;
    std::unordered_map<uint64_t, uint32_t> _matrixStrides;
    std::vector<Variable> _variables;
    int _entryPoints = 0;
    uint32_t _model = UINT32_MAX;
};

} // namespace

Error read(const uint8_t *code, size_t size, Module &out) {
    out = {};
    if (!code || size < 20 || size % 4 != 0)
        return Error::fail("Not SPIR-V: " + std::to_string(size) + " bytes");
    std::vector<uint32_t> words(size / 4);
    std::memcpy(words.data(), code, size);
    if (words[0] != kMagic)
        return Error::fail("Not SPIR-V: no magic number");
    const uint32_t bound = words[3];
    if (bound == 0 || bound > kMostIds)
        return Error::fail("SPIR-V of " + std::to_string(bound) + " ids");
    Reader reader(bound);
    for (size_t at = 5; at < words.size();) {
        const uint32_t count = words[at] >> 16;
        const uint32_t op = words[at] & 0xffff;
        if (count == 0 || at + count > words.size())
            return Error::fail("SPIR-V cut short");
        if (Error err = reader.instruction(op, &words[at + 1], count - 1))
            return err;
        at += count;
    }
    return reader.finish(out);
}

} // namespace reluva::gfx::spirv
