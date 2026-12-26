// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace reluva::x86 {

class Win32Process;

/**
 * Direct3D 9 (d3d9.dll) as a recording device: one adapter answering as a
 * capable card of 2006 would, and devices that keep their resources'
 * memory, so that locks give the program real pitches, and record each
 * frame's calls for a renderer or a test to read, drawing nothing
 * (docs/common/x86/direct3d9.md). LoadLibrary finds the DLL by its name
 * or in the system folder.
 */
class Direct3d9 {
public:
    /** Stands in for d3d9.dll in `process`, which has to outlive it. */
    explicit Direct3d9(Win32Process &process);
    ~Direct3d9();
    Direct3d9(const Direct3d9 &) = delete;
    Direct3d9 &operator=(const Direct3d9 &) = delete;

    /** A call made to a device, as recorded. */
    struct Call {
        std::string method;         // the IDirect3DDevice9 method's name, or the D3DX one's that told of it
        std::vector<uint32_t> args; // its argument words after `this`, as the program passed them
        // What an argument pointed to, where it says more than the pointer:
        // a matrix, a viewport, a light, constants, rectangles cleared,
        // vertices and indices drawn from the program's memory.
        std::vector<uint8_t> data;
        std::string text; // for D3DX's calls: the effect, technique or pass
    };
    /** The calls from one Present to the next. */
    struct Frame {
        std::vector<Call> calls;
        uint32_t draws = 0;
        uint32_t primitives = 0;
        uint32_t clears = 0;
    };
    /** What the program has made and drawn, over every device. */
    struct Totals {
        uint64_t frames = 0; // presented
        uint64_t draws = 0;
        uint64_t primitives = 0;
        uint32_t devices = 0;
        uint32_t textures = 0;
        uint32_t cubeTextures = 0;
        uint32_t volumeTextures = 0;
        uint32_t surfaces = 0; // made apart from a texture: render targets, depth buffers, plain surfaces
        uint32_t vertexBuffers = 0;
        uint32_t indexBuffers = 0;
        uint32_t declarations = 0;
        uint32_t vertexShaders = 0;
        uint32_t pixelShaders = 0;
        uint32_t stateBlocks = 0;
        uint32_t queries = 0;
        uint64_t textureBytes = 0; // the memory of every texture made, each level's
    };

    /** The totals so far. */
    const Totals &totals() const;
    /** The last frame presented (empty before the first), and the one being recorded now. */
    ///@{
    const Frame &lastFrame() const;
    const Frame &frame() const;
    ///@}
    /** Called once a frame is presented, with it. */
    std::function<void(const Frame &)> presented;
    /**
     * Records a call on the device that `device`, an IDirect3DDevice9
     * pointer, is: D3DX's effects tell it what they do.
     * @return False if it isn't one of this DLL's devices.
     */
    bool record(uint32_t device, Call call);

    struct State;

private:
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
