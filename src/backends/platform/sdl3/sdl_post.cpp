// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "backends/platform/sdl3/sdl_post.h"

#include "common/crt.h"

#include "backends/graphics/sdl3/sdl_shader.h"
#include "backends/platform/sdl3/shaders/post.h"

namespace reluva {

std::unique_ptr<SdlPost> SdlPost::create(SDL_Renderer *renderer, SDL_GPUDevice *device) {
    if (!renderer || !device)
        return nullptr;
    const GpuShaderCode code = gpuShaderCode(SDL_GetGPUShaderFormats(device), shaders::kPostFragmentSpirv,
                                             sizeof(shaders::kPostFragmentSpirv), shaders::kPostFragmentMsl);
    if (code.format == SDL_GPU_SHADERFORMAT_INVALID)
        return nullptr;
    SDL_GPUShaderCreateInfo info{};
    info.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    info.num_samplers = 1;
    info.num_uniform_buffers = 1;
    info.format = code.format;
    info.code = code.code;
    info.code_size = code.size;
    info.entrypoint = code.entrypoint;
    std::unique_ptr<SdlPost> post(new SdlPost);
    post->_device = device;
    post->_shader = SDL_CreateGPUShader(device, &info);
    if (!post->_shader) {
        SDL_Log("No GPU post stage: %s", SDL_GetError());
        return nullptr;
    }
    SDL_GPURenderStateCreateInfo state{};
    state.fragment_shader = post->_shader;
    post->_state = SDL_CreateGPURenderState(renderer, &state);
    if (!post->_state) {
        SDL_Log("No GPU post stage: %s", SDL_GetError());
        return nullptr;
    }
    return post;
}

SdlPost::~SdlPost() {
    if (_state)
        SDL_DestroyGPURenderState(_state);
    if (_shader)
        SDL_ReleaseGPUShader(_device, _shader);
}

bool SdlPost::wanted(const DisplayOptions &options) {
    return options.shaderScaling || options.scanlines > 0 || options.brightness != 100 || options.contrast != 100 ||
           options.mask > 0 || options.vignette > 0 || options.convergence > 0 || options.curvature > 0 ||
           options.corners > 0;
}

SdlPost::Uniforms SdlPost::uniforms(const DisplayOptions &options, const SDL_FRect &source, const SDL_FRect &dest,
                                    const Picture &picture, float textureW, float textureH) {
    const float scaleX = source.w > 0 ? dest.w / source.w : 1;
    const float scaleY = source.h > 0 ? dest.h / source.h : 1;
    const float texels = picture.texelsPerPixel > 0 ? picture.texelsPerPixel : 1;
    using Pixels = DisplayOptions::Pixels;
    // The stage stands in for SDL's sharp and for Prescaled, so does them
    // by area; Smoothed is in linear light only when asked, else the
    // sampler's.
    const bool sharp = options.pixels == Pixels::kSharp || options.pixels == Pixels::kPrescaled;
    const float scaling = sharp ? 1.0f : options.pixels == Pixels::kSmooth && options.shaderScaling ? 2.0f : 0.0f;
    return {{scaleX, scaleY, float(picture.linesPerRow) / texels, float(options.convergence) / 100.0f * texels},
            {scaling, float(options.scanlines) / 100.0f, float(options.brightness) / 100.0f,
             float(options.contrast) / 100.0f},
            {float(options.mask) / 100.0f, float(int(options.maskType)), float(options.vignette) / 100.0f, 0},
            {dest.x, dest.y, dest.w, dest.h},
            {source.x / textureW, source.y / textureH, source.w / textureW, source.h / textureH},
            // At 100, corners a fifth of the picture's height across (guessed).
            {crt::bulge(options.curvature), float(options.corners) / 100.0f * 0.2f * dest.h, 0, 0}};
}

SDL_ScaleMode SdlPost::sampling(const DisplayOptions &options) {
    return options.pixels == DisplayOptions::Pixels::kNearest ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR;
}

void SdlPost::draw(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_FRect &source, const SDL_FRect &dest,
                   const DisplayOptions &options, const Picture &picture) {
    const Uniforms u = uniforms(options, source, dest, picture, float(texture->w), float(texture->h));
    SDL_SetGPURenderStateFragmentUniforms(_state, 0, &u, sizeof(u));
    // A draw keeps the scale mode it was queued with, so it can go back.
    SDL_ScaleMode previous = SDL_SCALEMODE_LINEAR;
    SDL_GetTextureScaleMode(texture, &previous);
    SDL_SetTextureScaleMode(texture, sampling(options));
    SDL_SetGPURenderState(renderer, _state);
    SDL_RenderTexture(renderer, texture, &source, &dest);
    SDL_SetGPURenderState(renderer, nullptr);
    SDL_SetTextureScaleMode(texture, previous);
}

} // namespace reluva
