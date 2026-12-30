// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"

#include <SDL3/SDL.h>

#include <memory>

namespace reluva {

/**
 * The GPU post stage: the game's picture drawn into the window through a
 * fragment shader of ours (shaders/post.frag) in place of SDL's, for
 * scaling by area or in linear light, scanlines, and brightness and
 * contrast worked out on light. The one place the picture is adjusted on
 * the GPU; only SDL's GPU renderer can take it.
 */
class SdlPost {
public:
    /** For `renderer`, which runs on `device`; null where the device takes neither shader form. */
    static std::unique_ptr<SdlPost> create(SDL_Renderer *renderer, SDL_GPUDevice *device);
    ~SdlPost();
    SdlPost(const SdlPost &) = delete;
    SdlPost &operator=(const SdlPost &) = delete;

    /** Whether the options ask for anything only the stage does. */
    static bool wanted(const DisplayOptions &options);
    /** The shader's uniforms for the options and a scale (window pixels a texel). */
    struct Uniforms {
        float scale[4];
        float look[4];
    };
    static Uniforms uniforms(const DisplayOptions &options, float scaleX, float scaleY);
    /** The sampler the stage needs the texture to have for these options. */
    static SDL_ScaleMode sampling(const DisplayOptions &options);
    /** Draws `source` of `texture` into `dest` (render output pixels) through the stage. */
    void draw(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_FRect &source, const SDL_FRect &dest,
              const DisplayOptions &options);

private:
    SdlPost() = default;
    SDL_GPUDevice *_device = nullptr;
    SDL_GPUShader *_shader = nullptr;
    SDL_GPURenderState *_state = nullptr;
};

} // namespace reluva
