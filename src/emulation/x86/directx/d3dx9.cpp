// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// D3DX9's functions that need no device, from Microsoft's documentation of
// each.

#include "emulation/x86/directx/d3dx9.h"

#include "common/bytes.h"
#include "common/maths.h"
#include "emulation/x86/win32.h"
#include "image/dds.h"

#include <array>
#include <bit>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr uint32_t kD3dSdkVersion = 32; // D3D_SDK_VERSION, Direct3D 9.0c's
constexpr uint32_t kOk = 0;
constexpr uint32_t kInvalidCall = 0x8876086c; // D3DERR_INVALIDCALL
constexpr uint32_t kInvalidData = 0x88760b59; // D3DXERR_INVALIDDATA
// D3DRESOURCETYPE
constexpr uint32_t kTexture = 3;
constexpr uint32_t kVolumeTexture = 4;
constexpr uint32_t kCubeTexture = 5;
// D3DXIMAGE_FILEFORMAT
constexpr uint32_t kFileTga = 2;
constexpr uint32_t kFileDds = 4;
// D3DFORMAT
constexpr uint32_t kR8G8B8 = 20;
constexpr uint32_t kA8R8G8B8 = 21;
constexpr uint32_t kX8R8G8B8 = 22;
constexpr uint32_t kR5G6B5 = 23;
constexpr uint32_t kX1R5G5B5 = 24;
constexpr uint32_t kA1R5G5B5 = 25;
constexpr uint32_t kA4R4G4B4 = 26;
constexpr uint32_t kA8 = 28;
constexpr uint32_t kX4R4G4B4 = 30;
constexpr uint32_t kA8B8G8R8 = 32;
constexpr uint32_t kX8B8G8R8 = 33;
constexpr uint32_t kP8 = 41;
constexpr uint32_t kL8 = 50;
constexpr uint32_t kA8L8 = 51;

using Matrix = std::array<float, 16>; // D3DXMATRIX: _11 to _44, by rows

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

// A DDS file's D3DFORMAT, by its FourCC or its masks; 0 for one D3DX has no name for.
uint32_t formatOf(const image::dds::PixelFormat &f) {
    using PF = image::dds::PixelFormat;
    if (f.flags & PF::kFourCC)
        return f.fourCC;
    const bool alpha = f.flags & PF::kAlphaPixels;
    if (f.flags & PF::kLuminance)
        return f.bits == 8 && !alpha ? kL8 : f.bits == 16 && alpha && f.r == 0xff && f.a == 0xff00 ? kA8L8 : 0;
    if (!(f.flags & PF::kRgb))
        return f.bits == 8 && f.a == 0xff ? kA8 : 0;
    const uint32_t a = alpha ? f.a : 0;
    struct Known {
        uint32_t bits;
        uint32_t r;
        uint32_t g;
        uint32_t b;
        uint32_t a;
        uint32_t format;
    };
    static constexpr Known kKnown[] = {
        {32, 0xff0000, 0xff00, 0xff, 0xff000000u, kA8R8G8B8},
        {32, 0xff0000, 0xff00, 0xff, 0, kX8R8G8B8},
        {32, 0xff, 0xff00, 0xff0000, 0xff000000u, kA8B8G8R8},
        {32, 0xff, 0xff00, 0xff0000, 0, kX8B8G8R8},
        {24, 0xff0000, 0xff00, 0xff, 0, kR8G8B8},
        {16, 0xf800, 0x07e0, 0x001f, 0, kR5G6B5},
        {16, 0x7c00, 0x03e0, 0x001f, 0, kX1R5G5B5},
        {16, 0x7c00, 0x03e0, 0x001f, 0x8000, kA1R5G5B5},
        {16, 0x0f00, 0x00f0, 0x000f, 0xf000, kA4R4G4B4},
        {16, 0x0f00, 0x00f0, 0x000f, 0, kX4R4G4B4},
    };
    for (const Known &k : kKnown)
        if (f.bits == k.bits && f.r == k.r && f.g == k.g && f.b == k.b && a == k.a)
            return k.format;
    return 0;
}

// D3DXIMAGE_INFO: Width, Height, Depth, MipLevels, Format, ResourceType, ImageFileFormat.
using ImageInfo = std::array<uint32_t, 7>;

std::optional<ImageInfo> ddsInfo(const std::vector<uint8_t> &file) {
    image::dds::Texture t;
    if (image::dds::read(file, t))
        return std::nullopt;
    const uint32_t format = formatOf(t.format);
    if (!format)
        return std::nullopt;
    const uint32_t type = t.kind == image::dds::Kind::kVolume ? kVolumeTexture
                          : t.kind == image::dds::Kind::kCube ? kCubeTexture
                                                              : kTexture;
    return ImageInfo{t.width, t.height, t.depth, t.levels, format, type, kFileDds};
}

// A TGA's, from its 18-byte header: true colour (2, 10), grey (3, 11) or
// colour-mapped (1, 9).
std::optional<ImageInfo> tgaInfo(const std::vector<uint8_t> &file) {
    if (file.size() < 18 || file[1] > 1)
        return std::nullopt;
    const uint32_t type = file[2] & ~8u;
    const uint32_t width = readLE16(&file[12]);
    const uint32_t height = readLE16(&file[14]);
    const uint32_t bits = file[16];
    const uint32_t alphaBits = file[17] & 15;
    uint32_t format = 0;
    if (type == 2) {
        format = bits == 32   ? (alphaBits ? kA8R8G8B8 : kX8R8G8B8)
                 : bits == 24 ? kR8G8B8
                 : bits == 16 ? (alphaBits ? kA1R5G5B5 : kX1R5G5B5)
                 : bits == 15 ? kX1R5G5B5
                              : 0;
    } else if (type == 3 && bits == 8) {
        format = kL8;
    } else if (type == 1 && file[1] == 1 && bits == 8) {
        format = kP8;
    }
    if (!format || !width || !height)
        return std::nullopt;
    return ImageInfo{width, height, 1, 1, format, kTexture, kFileTga};
}

} // namespace

struct D3dx9::State {
    bool muted = false;
};

D3dx9::D3dx9(Win32Process &process, uint32_t version) : _s(std::make_unique<State>()) {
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
    // (pSrcData, SrcDataSize, pSrcInfo): DDS and TGA files.
    process.provideStdcall(dll, "D3DXGetImageInfoFromFileInMemory", 3, [](Cpu &c) -> uint32_t {
        const uint32_t data = c.arg(0);
        const uint32_t size = c.arg(1);
        const uint32_t info = c.arg(2);
        if (!data || !size || !c.valid(data, size) || (info && !c.valid(info, 28)))
            return kInvalidCall;
        const std::vector<uint8_t> file(c.bytes() + data, c.bytes() + data + size);
        std::optional<ImageInfo> found = image::dds::isDds(file) ? ddsInfo(file) : tgaInfo(file);
        if (!found)
            return kInvalidData;
        if (info)
            for (uint32_t i = 0; i < found->size(); ++i)
                c.write32(info + 4 * i, (*found)[i]);
        return kOk;
    });
}

D3dx9::~D3dx9() = default;

} // namespace reluva::x86
