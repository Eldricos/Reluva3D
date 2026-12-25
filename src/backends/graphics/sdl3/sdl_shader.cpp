// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "backends/graphics/sdl3/sdl_shader.h"

#include <cstring>

namespace reluva {

GpuShaderCode gpuShaderCode(SDL_GPUShaderFormat accepted, const uint8_t *spirv, size_t spirvSize, const char *msl) {
    GpuShaderCode out;
    if ((accepted & SDL_GPU_SHADERFORMAT_SPIRV) && spirv && spirvSize) {
        out.format = SDL_GPU_SHADERFORMAT_SPIRV;
        out.code = spirv;
        out.size = spirvSize;
        out.entrypoint = "main";
    } else if ((accepted & SDL_GPU_SHADERFORMAT_MSL) && msl) {
        out.format = SDL_GPU_SHADERFORMAT_MSL;
        out.code = reinterpret_cast<const uint8_t *>(msl);
        out.size = std::strlen(msl);
        out.entrypoint = "main0";
    }
    return out;
}

} // namespace reluva
