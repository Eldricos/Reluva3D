// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Which of a shader's forms an SDL GPU device is given
// (backends/graphics/sdl3/sdl_shader.h), and that every header
// tools/shaders.py builds has both forms for each shader.
//
//   reluva-tests common.unit.sdl_shader

#include "backends/graphics/sdl3/sdl_shader.h"
#include "backends/graphics/sdl3/shaders/compiled.h"
#include "emulation/x86/directx/shaders/dx_kernels.h"
#include "graphics/glide/shaders/glide_kernels.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstring>
#include <filesystem>

using namespace reluva;

namespace {

const uint8_t kSpirv[] = {0x03, 0x02, 0x23, 0x07};
const char kMsl[] = "kernel void main0() {}";

void testChoice() {
    // Vulkan's SPIR-V first, even where Metal is taken too.
    for (const SDL_GPUShaderFormat accepted :
         {SDL_GPUShaderFormat(SDL_GPU_SHADERFORMAT_SPIRV), SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_MSL}) {
        const GpuShaderCode c = gpuShaderCode(accepted, kSpirv, sizeof kSpirv, kMsl);
        CHECK(c.format == SDL_GPU_SHADERFORMAT_SPIRV && c.code == kSpirv && c.size == sizeof kSpirv);
        CHECK(c.entrypoint && std::strcmp(c.entrypoint, "main") == 0);
    }
    // Metal's source, without its NUL.
    GpuShaderCode c =
        gpuShaderCode(SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_METALLIB, kSpirv, sizeof kSpirv, kMsl);
    CHECK(c.format == SDL_GPU_SHADERFORMAT_MSL && c.code == reinterpret_cast<const uint8_t *>(kMsl));
    CHECK(c.size == std::strlen(kMsl) && c.entrypoint && std::strcmp(c.entrypoint, "main0") == 0);
    // SPIR-V missing: Metal if it's taken.
    c = gpuShaderCode(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_MSL, nullptr, 0, kMsl);
    CHECK(c.format == SDL_GPU_SHADERFORMAT_MSL);
    // Neither form the device takes: Direct3D's, or Metal with no source.
    for (const GpuShaderCode none :
         {gpuShaderCode(SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_DXBC, kSpirv, sizeof kSpirv, kMsl),
          gpuShaderCode(SDL_GPU_SHADERFORMAT_MSL, kSpirv, sizeof kSpirv, nullptr),
          gpuShaderCode(SDL_GPU_SHADERFORMAT_INVALID, kSpirv, sizeof kSpirv, kMsl)})
        CHECK(none.format == SDL_GPU_SHADERFORMAT_INVALID && !none.code && !none.size && !none.entrypoint);
}

// SPIR-V's magic number, little-endian as glslang writes it, and an entry
// point spirv-cross names main0.
bool built(const uint8_t *spirv, size_t size, const char *msl) {
    return size % 4 == 0 && size > 20 && spirv[0] == 0x03 && spirv[1] == 0x02 && spirv[2] == 0x23 && spirv[3] == 0x07 &&
           std::strstr(msl, " main0(") != nullptr;
}

void testHeaders() {
    CHECK(built(shaders::kDrawVertexSpirv, sizeof shaders::kDrawVertexSpirv, shaders::kDrawVertexMsl));
    CHECK(built(shaders::kDrawFragmentSpirv, sizeof shaders::kDrawFragmentSpirv, shaders::kDrawFragmentMsl));
    CHECK(
        built(glide::shaders::kRasterizeSpirv, sizeof glide::shaders::kRasterizeSpirv, glide::shaders::kRasterizeMsl));
    CHECK(built(x86::dx::shaders::kRasterizeSpirv, sizeof x86::dx::shaders::kRasterizeSpirv,
                x86::dx::shaders::kRasterizeMsl));
    // The kernels' Metal buffers, renumbered in the order SDL binds them.
    CHECK(std::strstr(glide::shaders::kRasterizeMsl, "[[buffer(3)]]") != nullptr);
    CHECK(std::strstr(glide::shaders::kRasterizeMsl, "[[buffer(4)]]") == nullptr);
    CHECK(std::strstr(x86::dx::shaders::kRasterizeMsl, "[[buffer(4)]]") != nullptr);
}

} // namespace

static const test::Suite kSuite("common.unit.sdl_shader",
                                {{"choice", [](const std::filesystem::path &) { testChoice(); }},
                                 {"headers", [](const std::filesystem::path &) { testHeaders(); }}});
