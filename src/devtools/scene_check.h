// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "backends/platform/sdl3/sdl_system.h"
#include "common/types.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/scene_gpu.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::tool {

/**
 * A hosted game's Direct3D scenes drawn on the graphics card
 * (x86::SceneGpu), for reluva-tool: each compared with the same scene
 * drawn in software, or each shown frame drawn as a player sees it.
 * Pictures of either are written to a folder.
 */
class SceneCheck {
public:
    struct Options {
        std::filesystem::path folder; ///< Where the pictures go; empty: no check.
        bool play = false;            ///< The frames as played, not the comparison.
        int scale = 1;                ///< The card's picture this many times the game's, 1 to 4.
        int samples = 1;              ///< Multisampling, as the device has it.
    };

    ~SceneCheck();
    /** Opens a renderer, for frames of `width` by `height`, and has the program's scenes kept. */
    Error open(const Options &options, x86::DirectX &directX, int width = 640, int height = 480);
    /** A frame the program showed; of another size than open() was given, it's left out. */
    void shown(const x86::DirectX::Frame &frame);
    /** What was drawn or how much differed, in a line to print. */
    std::string summary() const;

private:
    void compare(const x86::DirectX::Scene &scene);
    void play(const x86::DirectX::Frame &frame);
    std::vector<uint8_t> shrink(const std::vector<uint8_t> &large) const;

    Options _options;
    int _width = 0;
    int _height = 0;
    bool _open = false;
    SdlSystem _window;
    x86::SceneGpu _gpu;
    Surface _overlay;
    uint64_t _frames = 0; // compared, or played
    uint64_t _scenes = 0; // played with a scene
    uint64_t _pixels = 0;
    uint64_t _differing = 0; // a channel more than a step of 16-bit colour apart
    double _worst = -1;      // the share of a frame's pixels differing
    uint64_t _worstFrame = 0;
};

} // namespace reluva::tool
