// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <SDL3/SDL_gpu.h>

#include <cstddef>
#include <cstdint>

namespace reluva {

/** A shader's code as an SDL GPU device takes it, ready for its create info. */
struct GpuShaderCode {
    SDL_GPUShaderFormat format = SDL_GPU_SHADERFORMAT_INVALID; ///< invalid: the device takes neither form
    const uint8_t *code = nullptr;
    size_t size = 0;
    const char *entrypoint = nullptr; ///< "main" in SPIR-V; spirv-cross names Metal's "main0"
};

/**
 * One of a shader's forms that tools/shaders.py builds: SPIR-V where the
 * device takes it (Vulkan), else the Metal source.
 * @param accepted what SDL_GetGPUShaderFormats gives for the device.
 * @param msl the Metal source, NUL-ended; null if there is none.
 */
GpuShaderCode gpuShaderCode(SDL_GPUShaderFormat accepted, const uint8_t *spirv, size_t spirvSize, const char *msl);

} // namespace reluva
