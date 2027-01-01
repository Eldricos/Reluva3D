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
        float texelsPerPixel = 1;    ///< the texture's texels a picture pixel (a 3D frame's render scale)
        int linesPerRow = 1;         ///< the tube's lines a picture line (crt::linesPerRow)
        bool fresh = true;           ///< a new frame's, so the source pass steps; else its last result again
        const float *ramp = nullptr; ///< a gamma ramp (SdlPresenter::setRamp's 768 values); null: none
        /**
         * Edge smoothing's mask, at the picture's size: red 1 where a pixel
         * may be smoothed (System::setFrameMask); null: no smoothing.
         */
        SDL_Texture *smoothable = nullptr;
        bool looked = false; ///< the frame has its renderer's look (System::setFrameLooked): none added
    };
    /** The shader's uniforms. */
    struct Uniforms {
        float scale[4];
        float look[4];
        float crt[4];
        float dest[4];
        float from[4];
        float shape[4];
        float shine[4];
        float vision[12]; ///< the colour-vision matrix's rows; w of the first: 1 where it's on
        float gamma[4];   ///< x: 1 where ramp is applied
        float ramp[768];  ///< red's 256 values out, green's, blue's
    };
    // SDL's GPU renderer gave the shader no more than the first 4 KiB of
    // them on lavapipe: past that, they read as 0 (seen, not traced).
    static_assert(sizeof(Uniforms) <= 4096);
    /** The blur shader's uniforms, for one way of the glow's blur. */
    struct BlurUniforms {
        float stride[4];
        float bounds[4];
    };
    /** The source pass's uniforms. */
    struct SourceUniforms {
        float frame[4];
        float from[4];
        float pixel[4];
    };
    /** Whether the options want the source pass: what's done to the picture before it's drawn. */
    static bool sources(const DisplayOptions &options) {
        return options.composite > 0 || options.persistence > 0 || options.interlace || options.voodooLook;
    }
    /**
     * For the options and a frame's field (0, 1), passing `source` (texels)
     * of a texture w x h; `looked` as Picture's.
     */
    static SourceUniforms sourceUniforms(const DisplayOptions &options, int field, const SDL_FRect &source, float w,
                                         float h, float texelsPerPixel, bool looked = false);
    /** Whether the options want the glow, which takes the stage two passes more. */
    static bool glows(const DisplayOptions &options) { return options.bloom > 0 || options.halation > 0; }
    /**
     * The glow's size, its texels: half the picture's pixels each way (`source` in the texture's texels),
     * which with the blur's reach spreads it about a dozen of the picture's.
     */
    static void glowSize(const SDL_FRect &source, float texelsPerPixel, int &w, int &h);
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
    SDL_GPUShader *shader(const unsigned char *spirv, size_t spirvSize, const char *msl, int samplers) const;
    SDL_GPURenderState *postState(SDL_Renderer *renderer, SDL_Texture *glow) const;
    /** The picture's draw through the post shader, the source pass done. */
    void drawPicture(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_FRect &source, const SDL_FRect &dest,
                     const DisplayOptions &options, const Picture &picture);
    // A state of `shader` binding `bound`, and `also` if given, after the texture drawn.
    SDL_GPURenderState *samplerState(SDL_Renderer *renderer, SDL_GPUShader *shader, SDL_Texture *bound,
                                     SDL_Texture *also = nullptr) const;
    /**
     * The source pass's result for `source` of `texture`, stepped on a fresh
     * frame, as a texture the picture's size; null where it can't be made.
     */
    SDL_Texture *drawSource(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_FRect &source,
                            const DisplayOptions &options, const Picture &picture);
    /**
     * The whole of `texture` with its edges smoothed (the passes of
     * SdlGpuRenderer's, shaders/smooth.h), where `smoothable` lets; done
     * again on a fresh frame. Null where it can't be made.
     */
    SDL_Texture *smoothEdges(SDL_Renderer *renderer, SDL_Texture *texture, SDL_Texture *smoothable, bool fresh);
    /** Blurs `source` of `texture` into _glowB; false where the textures can't be made. */
    bool drawGlow(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_FRect &source, float texelsPerPixel);

    SDL_GPUDevice *_device = nullptr;
    SDL_GPUShader *_shader = nullptr;
    SDL_GPUShader *_blurShader = nullptr;
    SDL_GPUSampler *_sampler = nullptr;       // the glow's: linear, clamped
    SDL_Texture *_black = nullptr;            // the glow where there is none, as the shader always samples one
    SDL_GPURenderState *_state = nullptr;     // with _black
    SDL_GPURenderState *_glowState = nullptr; // with _glowB, made with it
    SDL_GPURenderState *_across = nullptr;
    SDL_GPURenderState *_down = nullptr;
    SDL_Texture *_glowA = nullptr; // across
    SDL_Texture *_glowB = nullptr; // then down: the glow
    int _glowW = 0;
    int _glowH = 0;
    SDL_GPUShader *_sourceShader = nullptr;
    SDL_Texture *_kept[2] = {};             // the source pass's results, each the other's last
    SDL_GPURenderState *_keptState[2] = {}; // drawing into _kept[i], from _kept[1 - i]
    int _keptW = 0;
    int _keptH = 0;
    int _newest = 0; // which of _kept is the last result
    int _field = 0;
    // Edge smoothing's passes (edges, weights, the blend), their results,
    // and the mask the edges' state was made with.
    SDL_GPUShader *_smoothShaders[3] = {};
    SDL_Texture *_smoothed[3] = {};
    SDL_GPURenderState *_smoothStates[3] = {};
    SDL_PropertiesID _smoothMask = 0; // the mask's, as a texture's address may be a later one's
    bool _smoothedOnce = false;       // _smoothed[2] holds a frame's result
};

} // namespace reluva
