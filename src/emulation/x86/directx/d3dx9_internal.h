// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What D3DX9's files share: its state, and calls into the program's
// Direct3D 9 objects through their vtables, so that any device does.

#include "emulation/x86/com.h"
#include "emulation/x86/directx/d3dx9.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::x86 {

class Direct3d9;

namespace d3dx9 {

inline constexpr uint32_t kOk = 0;
inline constexpr uint32_t kFail = 0x80004005;            // E_FAIL
inline constexpr uint32_t kNotImplemented = 0x80004001;  // E_NOTIMPL
inline constexpr uint32_t kOutOfMemory = 0x8007000e;     // E_OUTOFMEMORY
inline constexpr uint32_t kInvalidCall = 0x8876086c;     // D3DERR_INVALIDCALL
inline constexpr uint32_t kInvalidData = 0x88760b59;     // D3DXERR_INVALIDDATA
inline constexpr uint32_t kDefault = 0xffffffffu;        // D3DX_DEFAULT
inline constexpr uint32_t kDefaultNonPow2 = 0xfffffffeu; // D3DX_DEFAULT_NONPOW2
inline constexpr uint32_t kFromFile = 0xfffffffdu;       // D3DX_FROM_FILE

// D3DRESOURCETYPE
inline constexpr uint32_t kTexture = 3;
inline constexpr uint32_t kVolumeTexture = 4;
inline constexpr uint32_t kCubeTexture = 5;

// Vtable entries of Direct3D 9's interfaces, IUnknown's three counted, from
// d3d9.h's declarations.
inline constexpr int kAddRef = 1;
inline constexpr int kRelease = 2;
inline constexpr int kDeviceCreateTexture = 23;
inline constexpr int kDeviceCreateVolumeTexture = 24;
inline constexpr int kDeviceCreateCubeTexture = 25;
inline constexpr int kResourceGetDevice = 3;
inline constexpr int kResourceGetType = 10;
inline constexpr int kTextureGetLevelCount = 13;
inline constexpr int kTextureGetLevelDesc = 17; // a 2D, cube or volume texture's
inline constexpr int kTextureLock = 19;         // LockRect, or a volume's LockBox
inline constexpr int kTextureUnlock = 20;

/** What the files of D3DX9 share, D3dx9's own. */
struct Shared {
    Shared(Win32Process &process, Direct3d9 *direct3d);
    Win32Process &process;
    Direct3d9 *direct3d; // told what effects do, if it's the program's
    ComInterface buffer;
    ComInterface effect;
    ComHost com;
    D3dx9::Totals totals;
    uint32_t effects = 0; // made, for their names in what's recorded

    /** A method of the program's COM object `object` (a pointer), by vtable entry; kInvalidCall if it faults. */
    uint32_t call(Cpu &c, uint32_t object, int entry, const std::vector<uint32_t> &args);
};

/** A colour as D3DX's filters and fills work on them: r, g, b, a, 0 to 1 for a normalized format. */
using Texel = std::array<float, 4>;

/** A face's level of a texture, locked: where its bytes are, and its size and format. */
struct Locked {
    uint32_t format = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t depth = 1;
    uint32_t pitch = 0; // a row's bytes, or a row of 4 x 4 blocks'
    uint32_t slicePitch = 0;
    uint32_t bits = 0; // the address
};

/**
 * A level's texels, read from its format: rows top to bottom, slices one
 * after another.
 * @return Nothing for a format not read.
 */
std::optional<std::vector<Texel>> readTexels(Cpu &c, const Locked &l);
/**
 * Writes texels into a level in its format, rounding each channel to the
 * nearest of its steps; DXT1, 3 and 5's blocks are made by Reluva's own
 * encoder (each block's two furthest colours, and its alpha's least and
 * most), not D3DX's.
 * @return False for a format not written.
 */
bool writeTexels(Cpu &c, const Locked &l, const std::vector<Texel> &texels);
/** The bytes of a level of `format`, w x h x d; 0 for a format not known. */
uint32_t levelBytes(uint32_t format, uint32_t width, uint32_t height, uint32_t depth);

void provideTextures(Shared &s, const std::string &dll);
void provideEffects(Shared &s, const std::string &dll);

} // namespace d3dx9
} // namespace reluva::x86
