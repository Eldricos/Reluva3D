// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <memory>

namespace reluva::x86 {

class Direct3d9;
class Win32Process;

/**
 * D3DX9, Direct3D 9's utility library (d3dx9_NN.dll), as far as a program
 * of 2006 calls it: its version check, the matrix helpers, projecting a
 * point, textures made from files in memory, filled, filtered and saved,
 * and effects read from their text (docs/common/x86/d3dx9.md). Textures are
 * made through the program's device, whichever it is; meshes, fonts and
 * sprites aren't stood in for.
 */
class D3dx9 {
public:
    /**
     * Stands in for d3dx9_<version>.dll in `process`, whose
     * D3DX_SDK_VERSION is its number in the name. Effects tell `direct3d`,
     * if given, which technique and pass they begin on its devices.
     */
    explicit D3dx9(Win32Process &process, uint32_t version = 27, Direct3d9 *direct3d = nullptr);
    ~D3dx9();
    D3dx9(const D3dx9 &) = delete;
    D3dx9 &operator=(const D3dx9 &) = delete;

    /** What the program has had D3DX make. */
    struct Totals {
        uint32_t textures = 0; // of every kind, from files or not
        uint32_t texturesFromFiles = 0;
        uint32_t fills = 0; // D3DXFill*Texture's
        uint32_t texturesSaved = 0;
        uint32_t effects = 0;
        uint32_t effectsFailed = 0; // text the reader couldn't read
        uint32_t passesBegun = 0;
    };
    const Totals &totals() const;

private:
    struct State;
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
