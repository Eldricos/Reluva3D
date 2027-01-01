// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "backends/platform/sdl3/sdl_post.h"

#include "common/crt.h"
#include "common/picture_adjust.h"

#include "backends/graphics/sdl3/sdl_shader.h"
#include "backends/graphics/sdl3/shaders/smooth.h"
#include "backends/platform/sdl3/shaders/post.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>

namespace reluva {

SDL_GPUShader *SdlPost::shader(const unsigned char *spirv, size_t spirvSize, const char *msl, int samplers) const {
    const GpuShaderCode code = gpuShaderCode(SDL_GetGPUShaderFormats(_device), spirv, spirvSize, msl);
    if (code.format == SDL_GPU_SHADERFORMAT_INVALID)
        return nullptr;
    SDL_GPUShaderCreateInfo info{};
    info.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    info.num_samplers = Uint32(samplers);
    info.num_uniform_buffers = 1;
    info.format = code.format;
    info.code = code.code;
    info.code_size = code.size;
    info.entrypoint = code.entrypoint;
    return SDL_CreateGPUShader(_device, &info);
}

SDL_GPURenderState *SdlPost::samplerState(SDL_Renderer *renderer, SDL_GPUShader *shader, SDL_Texture *bound,
                                          SDL_Texture *also) const {
    SDL_GPUTextureSamplerBinding bindings[2] = {};
    int count = 0;
    for (SDL_Texture *t : {bound, also}) {
        if (!t)
            continue;
        bindings[count].texture = static_cast<SDL_GPUTexture *>(
            SDL_GetPointerProperty(SDL_GetTextureProperties(t), SDL_PROP_TEXTURE_GPU_TEXTURE_POINTER, nullptr));
        bindings[count].sampler = _sampler;
        if (!bindings[count++].texture)
            return nullptr;
    }
    // SDL binds a state's samplers after the texture drawn's, so these are 1 on.
    SDL_GPURenderStateCreateInfo state{};
    state.fragment_shader = shader;
    state.num_sampler_bindings = count;
    state.sampler_bindings = bindings;
    return SDL_CreateGPURenderState(renderer, &state);
}

SDL_GPURenderState *SdlPost::postState(SDL_Renderer *renderer, SDL_Texture *glow) const {
    return samplerState(renderer, _shader, glow);
}

SdlPost::SourceUniforms SdlPost::sourceUniforms(const DisplayOptions &options, int field, const SDL_FRect &source,
                                                float w, float h, float texelsPerPixel, bool looked) {
    const float pixels = texelsPerPixel > 0 ? texelsPerPixel : 1;
    // At 100, nine tenths of last frame's light kept a frame (guessed: a
    // slow phosphor's look at 60 frames a second).
    return {{float(options.composite) / 100.0f, float(options.persistence) / 100.0f * 0.9f,
             options.interlace ? 1.0f : 0.0f, float(field)},
            {source.x / w, source.y / h, source.w / w, source.h / h},
            {pixels / w, pixels / h, std::max(1.0f, std::floor(source.h / pixels + 0.5f)),
             options.voodooLook && !looked ? 1.0f : 0.0f}};
}

SDL_Texture *SdlPost::drawSource(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_FRect &source,
                                 const DisplayOptions &options, const Picture &picture) {
    const int w = std::max(1, int(std::ceil(source.w)));
    const int h = std::max(1, int(std::ceil(source.h)));
    SDL_Texture *const target = SDL_GetRenderTarget(renderer);
    if (!_kept[0] || w != _keptW || h != _keptH) {
        for (int i = 0; i < 2; ++i) {
            if (_keptState[i])
                SDL_DestroyGPURenderState(_keptState[i]);
            _keptState[i] = nullptr;
            if (_kept[i])
                SDL_DestroyTexture(_kept[i]);
            _kept[i] = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_TARGET, w, h);
            if (!_kept[i])
                continue;
            SDL_SetTextureBlendMode(_kept[i], SDL_BLENDMODE_NONE);
            // A new size starts from black, nothing to fade from.
            SDL_SetRenderTarget(renderer, _kept[i]);
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);
        }
        SDL_SetRenderTarget(renderer, target);
        for (int i = 0; i < 2; ++i)
            if (_kept[0] && _kept[1])
                _keptState[i] = samplerState(renderer, _sourceShader, _kept[1 - i]);
        _keptW = _keptState[0] && _keptState[1] ? w : 0;
        _keptH = _keptW ? h : 0;
        if (!_keptW)
            return nullptr;
    } else if (!picture.fresh) {
        return _kept[_newest];
    }
    _field = 1 - _field;
    const int into = 1 - _newest;
    const SourceUniforms u = sourceUniforms(options, _field, source, float(texture->w), float(texture->h),
                                            picture.texelsPerPixel, picture.looked);
    SDL_SetGPURenderStateFragmentUniforms(_keptState[into], 0, &u, sizeof(u));
    SDL_BlendMode blend = SDL_BLENDMODE_NONE;
    SDL_GetTextureBlendMode(texture, &blend);
    SDL_ScaleMode scale = SDL_SCALEMODE_LINEAR;
    SDL_GetTextureScaleMode(texture, &scale);
    // The result's texels fall on the picture's own, so linear changes
    // none of them; the composite's taps between them it blends.
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);
    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR);
    SDL_SetRenderTarget(renderer, _kept[into]);
    SDL_SetGPURenderState(renderer, _keptState[into]);
    SDL_RenderTexture(renderer, texture, &source, nullptr);
    SDL_SetGPURenderState(renderer, nullptr);
    SDL_SetRenderTarget(renderer, target);
    SDL_SetTextureBlendMode(texture, blend);
    SDL_SetTextureScaleMode(texture, scale);
    _newest = into;
    return _kept[into];
}

SDL_Texture *SdlPost::smoothEdges(SDL_Renderer *renderer, SDL_Texture *texture, SDL_Texture *smoothable, bool fresh) {
    if (!_smoothShaders[0] || !_smoothShaders[1] || !_smoothShaders[2])
        return nullptr;
    if (!_smoothed[0] || _smoothed[0]->w != texture->w || _smoothed[0]->h != texture->h) {
        for (int i = 0; i < 3; ++i) {
            if (_smoothStates[i])
                SDL_DestroyGPURenderState(_smoothStates[i]);
            _smoothStates[i] = nullptr;
            if (_smoothed[i])
                SDL_DestroyTexture(_smoothed[i]);
            _smoothed[i] =
                SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_TARGET, texture->w, texture->h);
            if (!_smoothed[i])
                return nullptr;
            SDL_SetTextureBlendMode(_smoothed[i], SDL_BLENDMODE_NONE);
        }
        _smoothMask = 0;
        _smoothedOnce = false;
    }
    if (!fresh && _smoothedOnce)
        return _smoothed[2];
    if (_smoothMask != SDL_GetTextureProperties(smoothable) || !_smoothStates[0]) {
        for (int i = 0; i < 3; ++i)
            if (_smoothStates[i])
                SDL_DestroyGPURenderState(_smoothStates[i]);
        // The edges read the mask, the blend the weights and the mask, after the texture drawn.
        _smoothStates[0] = samplerState(renderer, _smoothShaders[0], smoothable);
        SDL_GPURenderStateCreateInfo weights{};
        weights.fragment_shader = _smoothShaders[1];
        _smoothStates[1] = SDL_CreateGPURenderState(renderer, &weights);
        _smoothStates[2] = samplerState(renderer, _smoothShaders[2], _smoothed[1], smoothable);
        _smoothMask =
            _smoothStates[0] && _smoothStates[1] && _smoothStates[2] ? SDL_GetTextureProperties(smoothable) : 0;
        if (!_smoothMask)
            return nullptr;
        // The blend's brightness curve is the stage's, so none of its own.
        const float params[4] = {1, 0, 0, 0};
        for (SDL_GPURenderState *s : _smoothStates)
            SDL_SetGPURenderStateFragmentUniforms(s, 0, params, sizeof(params));
    }
    SDL_Texture *const target = SDL_GetRenderTarget(renderer);
    SDL_BlendMode blend = SDL_BLENDMODE_NONE;
    SDL_GetTextureBlendMode(texture, &blend);
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);
    SDL_Texture *const from[3] = {texture, _smoothed[0], texture};
    for (int i = 0; i < 3; ++i) {
        SDL_SetRenderTarget(renderer, _smoothed[i]);
        SDL_SetGPURenderState(renderer, _smoothStates[i]);
        SDL_RenderTexture(renderer, from[i], nullptr, nullptr);
        SDL_SetGPURenderState(renderer, nullptr);
    }
    SDL_SetRenderTarget(renderer, target);
    SDL_SetTextureBlendMode(texture, blend);
    _smoothedOnce = true;
    return _smoothed[2];
}

std::unique_ptr<SdlPost> SdlPost::create(SDL_Renderer *renderer, SDL_GPUDevice *device) {
    if (!renderer || !device)
        return nullptr;
    std::unique_ptr<SdlPost> post(new SdlPost);
    post->_device = device;
    post->_shader =
        post->shader(shaders::kPostFragmentSpirv, sizeof(shaders::kPostFragmentSpirv), shaders::kPostFragmentMsl, 2);
    post->_blurShader =
        post->shader(shaders::kBlurFragmentSpirv, sizeof(shaders::kBlurFragmentSpirv), shaders::kBlurFragmentMsl, 1);
    post->_sourceShader = post->shader(shaders::kSourceFragmentSpirv, sizeof(shaders::kSourceFragmentSpirv),
                                       shaders::kSourceFragmentMsl, 2);
    post->_smoothShaders[0] =
        post->shader(shaders::kEdgesFragmentSpirv, sizeof(shaders::kEdgesFragmentSpirv), shaders::kEdgesFragmentMsl, 2);
    post->_smoothShaders[1] = post->shader(shaders::kWeightsFragmentSpirv, sizeof(shaders::kWeightsFragmentSpirv),
                                           shaders::kWeightsFragmentMsl, 1);
    post->_smoothShaders[2] = post->shader(shaders::kSmoothFragmentSpirv, sizeof(shaders::kSmoothFragmentSpirv),
                                           shaders::kSmoothFragmentMsl, 3);
    SDL_GPUSamplerCreateInfo sampler{};
    sampler.min_filter = SDL_GPU_FILTER_LINEAR;
    sampler.mag_filter = SDL_GPU_FILTER_LINEAR;
    sampler.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    sampler.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sampler.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sampler.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    post->_sampler = SDL_CreateGPUSampler(device, &sampler);
    post->_black = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, 1, 1);
    if (post->_black) {
        const uint32_t black = 0;
        SDL_UpdateTexture(post->_black, nullptr, &black, 4);
    }
    if (post->_shader && post->_blurShader && post->_sourceShader && post->_sampler && post->_black) {
        post->_state = post->postState(renderer, post->_black);
        SDL_GPURenderStateCreateInfo blur{};
        blur.fragment_shader = post->_blurShader;
        post->_across = SDL_CreateGPURenderState(renderer, &blur);
        post->_down = SDL_CreateGPURenderState(renderer, &blur);
    }
    if (!post->_state || !post->_across || !post->_down) {
        SDL_Log("No GPU post stage: %s", SDL_GetError());
        return nullptr;
    }
    return post;
}

SdlPost::~SdlPost() {
    for (SDL_GPURenderState *s : {_state, _glowState, _across, _down, _keptState[0], _keptState[1], _smoothStates[0],
                                  _smoothStates[1], _smoothStates[2]})
        if (s)
            SDL_DestroyGPURenderState(s);
    for (SDL_Texture *t : {_black, _glowA, _glowB, _kept[0], _kept[1], _smoothed[0], _smoothed[1], _smoothed[2]})
        if (t)
            SDL_DestroyTexture(t);
    for (SDL_GPUShader *s : _smoothShaders)
        if (s)
            SDL_ReleaseGPUShader(_device, s);
    if (_sampler)
        SDL_ReleaseGPUSampler(_device, _sampler);
    if (_blurShader)
        SDL_ReleaseGPUShader(_device, _blurShader);
    if (_sourceShader)
        SDL_ReleaseGPUShader(_device, _sourceShader);
    if (_shader)
        SDL_ReleaseGPUShader(_device, _shader);
}

void SdlPost::glowSize(const SDL_FRect &source, float texelsPerPixel, int &w, int &h) {
    const float pixels = texelsPerPixel > 0 ? texelsPerPixel : 1;
    w = std::max(1, int(std::ceil(source.w / pixels / 2)));
    h = std::max(1, int(std::ceil(source.h / pixels / 2)));
}

bool SdlPost::drawGlow(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_FRect &source, float texelsPerPixel) {
    int w = 0;
    int h = 0;
    glowSize(source, texelsPerPixel, w, h);
    if (!_glowB || w != _glowW || h != _glowH) {
        for (SDL_Texture *&t : {std::ref(_glowA), std::ref(_glowB)}) {
            if (t)
                SDL_DestroyTexture(t);
            t = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_TARGET, w, h);
            if (t) {
                SDL_SetTextureBlendMode(t, SDL_BLENDMODE_NONE);
                SDL_SetTextureScaleMode(t, SDL_SCALEMODE_LINEAR);
            }
        }
        if (_glowState)
            SDL_DestroyGPURenderState(_glowState);
        _glowState = _glowA && _glowB ? postState(renderer, _glowB) : nullptr;
        _glowW = _glowState ? w : 0;
        _glowH = _glowState ? h : 0;
    }
    if (!_glowState)
        return false;
    SDL_Texture *const target = SDL_GetRenderTarget(renderer);
    SDL_BlendMode blend = SDL_BLENDMODE_NONE;
    SDL_GetTextureBlendMode(texture, &blend);
    SDL_ScaleMode scale = SDL_SCALEMODE_LINEAR;
    SDL_GetTextureScaleMode(texture, &scale);
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);
    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR);
    // Across, from the picture: a tap each two of its pixels, which the
    // sampler blends in pairs, so all are counted; down, each glow texel.
    const float tw = float(texture->w);
    const float th = float(texture->h);
    const float pixels = texelsPerPixel > 0 ? texelsPerPixel : 1;
    const BlurUniforms across{{2 * pixels / tw, 0, 1, 0},
                              {(source.x + 0.5f) / tw, (source.y + 0.5f) / th, (source.x + source.w - 0.5f) / tw,
                               (source.y + source.h - 0.5f) / th}};
    const BlurUniforms down{{0, 1.0f / float(h), 0, 0},
                            {0.5f / float(w), 0.5f / float(h), 1 - 0.5f / float(w), 1 - 0.5f / float(h)}};
    SDL_SetGPURenderStateFragmentUniforms(_across, 0, &across, sizeof(across));
    SDL_SetGPURenderStateFragmentUniforms(_down, 0, &down, sizeof(down));
    SDL_SetRenderTarget(renderer, _glowA);
    SDL_SetGPURenderState(renderer, _across);
    SDL_RenderTexture(renderer, texture, &source, nullptr);
    SDL_SetRenderTarget(renderer, _glowB);
    SDL_SetGPURenderState(renderer, _down);
    SDL_RenderTexture(renderer, _glowA, nullptr, nullptr);
    SDL_SetGPURenderState(renderer, nullptr);
    SDL_SetRenderTarget(renderer, target);
    SDL_SetTextureBlendMode(texture, blend);
    SDL_SetTextureScaleMode(texture, scale);
    return true;
}

bool SdlPost::wanted(const DisplayOptions &options) {
    return options.shaderScaling || options.scanlines > 0 || options.brightness != 100 || options.contrast != 100 ||
           options.colourVision != DisplayOptions::ColourVision::kOff || options.mask > 0 || options.vignette > 0 ||
           options.convergence > 0 || options.curvature > 0 || options.corners > 0 || glows(options) ||
           sources(options);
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
    const bool vision = options.colourVision != DisplayOptions::ColourVision::kOff;
    const std::array<float, 9> m = colourVisionMatrix(options.colourVision);
    return {{scaleX, scaleY, float(picture.linesPerRow) / texels, float(options.convergence) / 100.0f * texels},
            {scaling, float(options.scanlines) / 100.0f, float(options.brightness) / 100.0f,
             float(options.contrast) / 100.0f},
            {float(options.mask) / 100.0f, float(int(options.maskType)), float(options.vignette) / 100.0f, 0},
            {dest.x, dest.y, dest.w, dest.h},
            {source.x / textureW, source.y / textureH, source.w / textureW, source.h / textureH},
            // At 100, corners a fifth of the picture's height across (guessed).
            {crt::bulge(options.curvature), float(options.corners) / 100.0f * 0.2f * dest.h, 0, 0},
            {float(options.bloom) / 100.0f, float(options.halation) / 100.0f, 0, 0},
            {m[0], m[1], m[2], vision ? 1.0f : 0.0f, m[3], m[4], m[5], 0, m[6], m[7], m[8], 0},
            {0, 0, 0, 0},
            {}};
}

SDL_ScaleMode SdlPost::sampling(const DisplayOptions &options) {
    return options.pixels == DisplayOptions::Pixels::kNearest ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR;
}

void SdlPost::draw(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_FRect &source, const SDL_FRect &dest,
                   const DisplayOptions &options, const Picture &picture) {
    // The source pass's result stands in for the picture from here; where
    // it can't be made, the picture's drawn without it.
    SDL_FRect from = source;
    if (picture.smoothable)
        if (SDL_Texture *smoothed = smoothEdges(renderer, texture, picture.smoothable, picture.fresh))
            texture = smoothed;
    if (sources(options))
        if (SDL_Texture *kept = drawSource(renderer, texture, source, options, picture)) {
            texture = kept;
            from = {0, 0, float(kept->w), float(kept->h)};
        }
    drawPicture(renderer, texture, from, dest, options, picture);
}

void SdlPost::drawPicture(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_FRect &source, const SDL_FRect &dest,
                          const DisplayOptions &options, const Picture &picture) {
    Uniforms u = uniforms(options, source, dest, picture, float(texture->w), float(texture->h));
    // Where the glow can't be made, the picture's drawn without it.
    SDL_GPURenderState *const state =
        glows(options) && drawGlow(renderer, texture, source, picture.texelsPerPixel) ? _glowState : _state;
    if (state == _state)
        u.shine[0] = u.shine[1] = 0;
    if (picture.ramp) {
        u.gamma[0] = 1;
        std::copy_n(picture.ramp, 768, u.ramp);
    }
    SDL_SetGPURenderStateFragmentUniforms(state, 0, &u, sizeof(u));
    // A draw keeps the scale mode it was queued with, so it can go back.
    SDL_ScaleMode previous = SDL_SCALEMODE_LINEAR;
    SDL_GetTextureScaleMode(texture, &previous);
    SDL_SetTextureScaleMode(texture, sampling(options));
    SDL_SetGPURenderState(renderer, state);
    SDL_RenderTexture(renderer, texture, &source, &dest);
    SDL_SetGPURenderState(renderer, nullptr);
    SDL_SetTextureScaleMode(texture, previous);
}

} // namespace reluva
