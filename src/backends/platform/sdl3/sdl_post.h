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
    /** What the picture is to the stage, beyond the options. */
    struct Picture {
        float texelsPerPixel = 1; ///< the texture's texels a picture pixel (a 3D frame's render scale)
        int linesPerRow = 1;      ///< the tube's lines a picture line (crt::linesPerRow)
    };
    /** The shader's uniforms. */
    struct Uniforms {
        float scale[4];
        float look[4];
        float crt[4];
        float dest[4];
        float from[4];
        float shape[4];
    };
    /** Whether the stage bends the picture, so the mouse is mapped through crt::warp. */
    static bool warps(const DisplayOptions &options) { return options.curvature > 0; }
    /** For the options, drawing `source` (texels) at `dest` (window pixels). */
    static Uniforms uniforms(const DisplayOptions &options, const SDL_FRect &source, const SDL_FRect &dest,
                             const Picture &picture, float textureW = 1, float textureH = 1);
    /** The sampler the stage needs the texture to have for these options. */
    static SDL_ScaleMode sampling(const DisplayOptions &options);
    /** Draws `source` of `texture` into `dest` (render output pixels) through the stage. */
    void draw(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_FRect &source, const SDL_FRect &dest,
              const DisplayOptions &options, const Picture &picture);

private:
    SdlPost() = default;
    SDL_GPUDevice *_device = nullptr;
    SDL_GPUShader *_shader = nullptr;
    SDL_GPURenderState *_state = nullptr;
};

} // namespace reluva
