// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"

#include <SDL3/SDL.h>

namespace reluva {

/**
 * The basic tier: what any SDL renderer can do to the game's picture with
 * render targets and blending alone. Pixels' Prescaled (a whole multiple by
 * the nearest pixel, then smoothed), and scanlines, an aperture grille's
 * mask and a vignette modulated over it. Its textures are the renderer's,
 * made when first needed; it must go before the renderer does.
 */
class SdlBasicLook {
public:
    explicit SdlBasicLook(SDL_Renderer *renderer) : _renderer(renderer) {}
    ~SdlBasicLook();
    SdlBasicLook(const SdlBasicLook &) = delete;
    SdlBasicLook &operator=(const SdlBasicLook &) = delete;

    /** The whole multiples across and down that Prescaled enlarges `source` by for `dest`. */
    static void multiples(const SDL_FRect &source, const SDL_FRect &dest, int &across, int &down);
    /**
     * Draws `source` of `texture` into `dest`: by the nearest pixel into a
     * target the whole multiples larger, then that smoothed into `dest`.
     * Without a target (none can be made), smoothed alone.
     */
    void drawPrescaled(SDL_Texture *texture, const SDL_FRect &source, const SDL_FRect &dest);
    /**
     * Modulates the options' scanlines, mask and vignette over the picture
     * at `dest`, which shows `rows` of the tube's lines from `firstRow`
     * (the picture's own, two each where it's double-scanned, however large
     * its texture).
     */
    void drawOver(const SDL_FRect &dest, float firstRow, float rows, const DisplayOptions &options);

private:
    SDL_Texture *texture(SDL_Texture *&t, int w, int h, SDL_TextureAccess access);
    SDL_Renderer *_renderer;
    SDL_Texture *_target = nullptr;
    SDL_Texture *_lines = nullptr;
    int _linesShade = -1;
    SDL_Texture *_mask = nullptr;
    int _maskShade = -1; // strength and type
    SDL_Texture *_vignette = nullptr;
    int _vignetteShade = -1;
};

} // namespace reluva
