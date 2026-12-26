// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// D3DX9's maths and version check, from Microsoft's documentation of each;
// its textures and effects are d3dx9_texture.cpp's and d3dx9_effect.cpp's.

#include "emulation/x86/directx/d3dx9.h"
#include "emulation/x86/directx/d3dx9_internal.h"

#include "common/maths.h"
#include "emulation/x86/win32.h"

#include <array>
#include <bit>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr uint32_t kD3dSdkVersion = 32; // D3D_SDK_VERSION, Direct3D 9.0c's
using Matrix = std::array<float, 16>;   // D3DXMATRIX: _11 to _44, by rows

float asFloat(uint32_t v) {
    return std::bit_cast<float>(v);
}

Matrix identity() {
    return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
}

Matrix readMatrix(const Cpu &c, uint32_t at) {
    Matrix m{};
    for (uint32_t i = 0; i < 16; ++i)
        m[i] = asFloat(c.read32(at + 4 * i));
    return m;
}

void writeMatrix(Cpu &c, uint32_t at, const Matrix &m) {
    for (uint32_t i = 0; i < 16; ++i)
        c.write32(at + 4 * i, std::bit_cast<uint32_t>(m[i]));
}

Matrix multiply(const Matrix &a, const Matrix &b) {
    Matrix out{};
    for (int r = 0; r < 4; ++r)
        for (int col = 0; col < 4; ++col)
            out[size_t(r * 4 + col)] = a[size_t(r * 4)] * b[size_t(col)] + a[size_t(r * 4 + 1)] * b[size_t(4 + col)] +
                                       a[size_t(r * 4 + 2)] * b[size_t(8 + col)] +
                                       a[size_t(r * 4 + 3)] * b[size_t(12 + col)];
    return out;
}

// The inverse by cofactors over the determinant; none if that is 0.
std::optional<Matrix> inverse(const Matrix &m, float &determinant) {
    Matrix inv{};
    const auto at = [&](int r, int col) { return m[size_t(r * 4 + col)]; };
    for (int r = 0; r < 4; ++r)
        for (int col = 0; col < 4; ++col) {
            // The 3 x 3 minor without row r and column col.
            float minor[9];
            int k = 0;
            for (int i = 0; i < 4; ++i)
                for (int j = 0; j < 4; ++j)
                    if (i != r && j != col)
                        minor[k++] = at(i, j);
            const float d = minor[0] * (minor[4] * minor[8] - minor[5] * minor[7]) -
                            minor[1] * (minor[3] * minor[8] - minor[5] * minor[6]) +
                            minor[2] * (minor[3] * minor[7] - minor[4] * minor[6]);
            // Transposed: the adjugate.
            inv[size_t(col * 4 + r)] = (r + col) % 2 ? -d : d;
        }
    determinant = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
    if (determinant == 0)
        return std::nullopt;
    for (float &v : inv)
        v /= determinant;
    return inv;
}

struct Vector {
    float x = 0;
    float y = 0;
    float z = 0;
};

Vector readVector(const Cpu &c, uint32_t at) {
    return {asFloat(c.read32(at)), asFloat(c.read32(at + 4)), asFloat(c.read32(at + 8))};
}

Vector minus(const Vector &a, const Vector &b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

Vector cross(const Vector &a, const Vector &b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

float dot(const Vector &a, const Vector &b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

// Of length 1; a vector of none stays as it is.
Vector normal(const Vector &v) {
    const float length = std::sqrt(dot(v, v));
    return length > 0 ? Vector{v.x / length, v.y / length, v.z / length} : v;
}

} // namespace

namespace d3dx9 {

namespace {

const std::vector<ComInterface::Method> kUnknown = {{"QueryInterface", 2}, {"AddRef", 0}, {"Release", 0}};

std::vector<ComInterface::Method> with(std::vector<ComInterface::Method> m) {
    m.insert(m.begin(), kUnknown.begin(), kUnknown.end());
    return m;
}

} // namespace

// The interfaces' methods in their order, and their IIDs, from d3dx9core.h
// and d3dx9effect.h as D3DX_SDK_VERSION 27 declares them; DeleteParameterBlock
// is 26's on, CloneEffect and SetRawValue 27's.
Shared::Shared(Win32Process &process, Direct3d9 *direct3d)
    : process(process), direct3d(direct3d), buffer{"ID3DXBuffer", "{8ba5fb08-5195-40e2-ac58-0d989c3a0102}",
                                                   with({{"GetBufferPointer", 0}, {"GetBufferSize", 0}})},
      effect{"ID3DXEffect", "{f6ceb4b3-4e4c-40dd-b883-8d8de5ea0cd5}",
             with({{"GetDesc", 1},
                   {"GetParameterDesc", 2},
                   {"GetTechniqueDesc", 2},
                   {"GetPassDesc", 2},
                   {"GetFunctionDesc", 2},
                   {"GetParameter", 2},
                   {"GetParameterByName", 2},
                   {"GetParameterBySemantic", 2},
                   {"GetParameterElement", 2},
                   {"GetTechnique", 1},
                   {"GetTechniqueByName", 1},
                   {"GetPass", 2},
                   {"GetPassByName", 2},
                   {"GetFunction", 1},
                   {"GetFunctionByName", 1},
                   {"GetAnnotation", 2},
                   {"GetAnnotationByName", 2},
                   {"SetValue", 3},
                   {"GetValue", 3},
                   {"SetBool", 2},
                   {"GetBool", 2},
                   {"SetBoolArray", 3},
                   {"GetBoolArray", 3},
                   {"SetInt", 2},
                   {"GetInt", 2},
                   {"SetIntArray", 3},
                   {"GetIntArray", 3},
                   {"SetFloat", 2},
                   {"GetFloat", 2},
                   {"SetFloatArray", 3},
                   {"GetFloatArray", 3},
                   {"SetVector", 2},
                   {"GetVector", 2},
                   {"SetVectorArray", 3},
                   {"GetVectorArray", 3},
                   {"SetMatrix", 2},
                   {"GetMatrix", 2},
                   {"SetMatrixArray", 3},
                   {"GetMatrixArray", 3},
                   {"SetMatrixPointerArray", 3},
                   {"GetMatrixPointerArray", 3},
                   {"SetMatrixTranspose", 2},
                   {"GetMatrixTranspose", 2},
                   {"SetMatrixTransposeArray", 3},
                   {"GetMatrixTransposeArray", 3},
                   {"SetMatrixTransposePointerArray", 3},
                   {"GetMatrixTransposePointerArray", 3},
                   {"SetString", 2},
                   {"GetString", 2},
                   {"SetTexture", 2},
                   {"GetTexture", 2},
                   {"GetPixelShader", 2},
                   {"GetVertexShader", 2},
                   {"SetArrayRange", 3},
                   {"GetPool", 1},
                   {"SetTechnique", 1},
                   {"GetCurrentTechnique", 0},
                   {"ValidateTechnique", 1},
                   {"FindNextValidTechnique", 2},
                   {"IsParameterUsed", 2},
                   {"Begin", 2},
                   {"BeginPass", 1},
                   {"CommitChanges", 0},
                   {"EndPass", 0},
                   {"End", 0},
                   {"GetDevice", 1},
                   {"OnLostDevice", 0},
                   {"OnResetDevice", 0},
                   {"SetStateManager", 1},
                   {"GetStateManager", 1},
                   {"BeginParameterBlock", 0},
                   {"EndParameterBlock", 0},
                   {"ApplyParameterBlock", 1},
                   {"DeleteParameterBlock", 1},
                   {"CloneEffect", 2},
                   {"SetRawValue", 4}})},
      com(process) {
    com.define(buffer);
    com.define(effect);
}

uint32_t Shared::call(Cpu &c, uint32_t object, int entry, const std::vector<uint32_t> &args) {
    if (!c.valid(object, 4) || !c.valid(c.read32(object) + 4 * uint32_t(entry), 4))
        return kInvalidCall;
    std::vector<uint32_t> all{object};
    all.insert(all.end(), args.begin(), args.end());
    uint32_t result = kInvalidCall;
    if (c.call(c.read32(c.read32(object) + 4 * uint32_t(entry)), all, result))
        return kInvalidCall;
    return result;
}

} // namespace d3dx9

struct D3dx9::State {
    State(Win32Process &process, Direct3d9 *direct3d) : shared(process, direct3d) {}
    bool muted = false;
    d3dx9::Shared shared;
};

D3dx9::D3dx9(Win32Process &process, uint32_t version, Direct3d9 *direct3d)
    : _s(std::make_unique<State>(process, direct3d)) {
    const std::string dll = "d3dx9_" + std::to_string(version) + ".dll";
    State *s = _s.get();
    process.provideStdcall(dll, "D3DXCheckVersion", 2,
                           [version](Cpu &c) { return c.arg(0) == kD3dSdkVersion && c.arg(1) == version ? 1u : 0u; });
    // Only the debug DLL says anything to mute; the last setting is given back.
    process.provideStdcall(dll, "D3DXDebugMute", 1, [s](Cpu &c) {
        const bool was = s->muted;
        s->muted = c.arg(0) != 0;
        return was ? 1u : 0u;
    });
    // Each matrix function returns its pOut, and may be given it as an input.
    process.provideStdcall(dll, "D3DXMatrixMultiply", 3, [](Cpu &c) {
        writeMatrix(c, c.arg(0), multiply(readMatrix(c, c.arg(1)), readMatrix(c, c.arg(2))));
        return c.arg(0);
    });
    process.provideStdcall(dll, "D3DXMatrixTranspose", 2, [](Cpu &c) {
        const Matrix m = readMatrix(c, c.arg(1));
        Matrix t{};
        for (size_t r = 0; r < 4; ++r)
            for (size_t col = 0; col < 4; ++col)
                t[col * 4 + r] = m[r * 4 + col];
        writeMatrix(c, c.arg(0), t);
        return c.arg(0);
    });
    process.provideStdcall(dll, "D3DXMatrixInverse", 3, [](Cpu &c) -> uint32_t {
        float determinant = 0;
        const std::optional<Matrix> inv = inverse(readMatrix(c, c.arg(2)), determinant);
        if (c.arg(1))
            c.write32(c.arg(1), std::bit_cast<uint32_t>(determinant));
        if (!inv)
            return 0;
        writeMatrix(c, c.arg(0), *inv);
        return c.arg(0);
    });
    process.provideStdcall(dll, "D3DXMatrixLookAtLH", 4, [](Cpu &c) {
        const Vector eye = readVector(c, c.arg(1));
        const Vector z = normal(minus(readVector(c, c.arg(2)), eye));
        const Vector x = normal(cross(readVector(c, c.arg(3)), z));
        const Vector y = cross(z, x);
        writeMatrix(
            c, c.arg(0),
            {x.x, y.x, z.x, 0, x.y, y.y, z.y, 0, x.z, y.z, z.z, 0, -dot(x, eye), -dot(y, eye), -dot(z, eye), 1});
        return c.arg(0);
    });
    process.provideStdcall(dll, "D3DXMatrixOrthoLH", 5, [](Cpu &c) {
        const float w = asFloat(c.arg(1));
        const float h = asFloat(c.arg(2));
        const float zn = asFloat(c.arg(3));
        const float zf = asFloat(c.arg(4));
        writeMatrix(c, c.arg(0), {2 / w, 0, 0, 0, 0, 2 / h, 0, 0, 0, 0, 1 / (zf - zn), 0, 0, 0, zn / (zn - zf), 1});
        return c.arg(0);
    });
    process.provideStdcall(dll, "D3DXMatrixPerspectiveLH", 5, [](Cpu &c) {
        const float w = asFloat(c.arg(1));
        const float h = asFloat(c.arg(2));
        const float zn = asFloat(c.arg(3));
        const float zf = asFloat(c.arg(4));
        writeMatrix(c, c.arg(0),
                    {2 * zn / w, 0, 0, 0, 0, 2 * zn / h, 0, 0, 0, 0, zf / (zf - zn), 1, 0, 0, zn * zf / (zn - zf), 0});
        return c.arg(0);
    });
    process.provideStdcall(dll, "D3DXMatrixPerspectiveFovLH", 5, [](Cpu &c) {
        const float fovY = asFloat(c.arg(1));
        const float aspect = asFloat(c.arg(2));
        const float zn = asFloat(c.arg(3));
        const float zf = asFloat(c.arg(4));
        const float yScale = 1 / maths::tan(fovY / 2);
        const float xScale = yScale / aspect;
        writeMatrix(c, c.arg(0),
                    {xScale, 0, 0, 0, 0, yScale, 0, 0, 0, 0, zf / (zf - zn), 1, 0, 0, -zn * zf / (zf - zn), 0});
        return c.arg(0);
    });
    // (pOut, pV, pViewport, pProjection, pView, pWorld): the point through
    // world, view and projection, over its w, then onto the viewport, as
    // D3DVIEWPORT9 maps -1..1 to its pixels and 0..1 to MinZ..MaxZ. A matrix
    // not given is taken as the identity.
    process.provideStdcall(dll, "D3DXVec3Project", 6, [](Cpu &c) {
        const auto matrix = [&](uint32_t at) { return at ? readMatrix(c, at) : identity(); };
        const Matrix m = multiply(multiply(matrix(c.arg(5)), matrix(c.arg(4))), matrix(c.arg(3)));
        const Vector v = readVector(c, c.arg(1));
        float x = v.x * m[0] + v.y * m[4] + v.z * m[8] + m[12];
        float y = v.x * m[1] + v.y * m[5] + v.z * m[9] + m[13];
        float z = v.x * m[2] + v.y * m[6] + v.z * m[10] + m[14];
        const float w = v.x * m[3] + v.y * m[7] + v.z * m[11] + m[15];
        if (w != 0)
            x /= w, y /= w, z /= w;
        if (const uint32_t vp = c.arg(2)) {
            const float left = float(c.read32(vp));
            const float top = float(c.read32(vp + 4));
            const float width = float(c.read32(vp + 8));
            const float height = float(c.read32(vp + 12));
            const float minZ = asFloat(c.read32(vp + 16));
            const float maxZ = asFloat(c.read32(vp + 20));
            x = left + (1 + x) * width / 2;
            y = top + (1 - y) * height / 2;
            z = minZ + z * (maxZ - minZ);
        }
        c.write32(c.arg(0), std::bit_cast<uint32_t>(x));
        c.write32(c.arg(0) + 4, std::bit_cast<uint32_t>(y));
        c.write32(c.arg(0) + 8, std::bit_cast<uint32_t>(z));
        return c.arg(0);
    });
    d3dx9::provideTextures(s->shared, dll);
    d3dx9::provideEffects(s->shared, dll);
}

D3dx9::~D3dx9() = default;

const D3dx9::Totals &D3dx9::totals() const {
    return _s->shared.totals;
}

} // namespace reluva::x86
