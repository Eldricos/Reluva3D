// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <memory>

namespace reluva::x86 {

class Win32Process;

/**
 * D3DX9, Direct3D 9's utility library (d3dx9_NN.dll), as far as it needs
 * no Direct3D 9 device: its version check, the matrix helpers a program of
 * 2006 calls, projecting a point, and the size and format of a texture file
 * in memory (docs/common/x86/d3dx9.md). What makes textures, effects or
 * meshes needs a device, and isn't stood in for yet.
 */
class D3dx9 {
public:
    /**
     * Stands in for d3dx9_<version>.dll in `process`, whose
     * D3DX_SDK_VERSION is its number in the name.
     */
    explicit D3dx9(Win32Process &process, uint32_t version = 27);
    ~D3dx9();
    D3dx9(const D3dx9 &) = delete;
    D3dx9 &operator=(const D3dx9 &) = delete;

private:
    struct State;
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
