// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <SDL3/SDL.h>

namespace reluva {

/**
 * An 8-bit picture turned into colours by the renderer: the frame's
 * indices go up as they are, with the palette beside them, and are
 * drawn once, a texel a pixel, into the RGBA picture the presenter
 * draws from. On SDL's GPU renderer the palette is looked up in its
 * shader, so the processor neither expands nor uploads 32-bit pixels.
 */
class SdlIndexedPicture {
public:
    /**
     * Whether the renderer draws 8-bit textures itself, rather than SDL
     * converting them when they're made: the GPU renderer by its shader,
     * the software renderer by its blitter.
     */
    static bool native(SDL_Renderer *renderer);

    /** Makes a w x h index texture and a black palette; ok() says whether it could. */
    SdlIndexedPicture(SDL_Renderer *renderer, int w, int h);
    ~SdlIndexedPicture();
    SdlIndexedPicture(const SdlIndexedPicture &) = delete;
    SdlIndexedPicture &operator=(const SdlIndexedPicture &) = delete;

    bool ok() const { return _indices && _palette; }
    /** Palette entries from `start`; those past 255 are ignored. Seen at the next draw(). */
    void setColors(const Color *colors, int start, int count);
    /**
     * Uploads the frame's indices and draws them through the palette into
     * `picture`, a w x h RGBA render-target texture, whole; the renderer's
     * target is put back. False if the frame isn't w x h 8-bit or SDL
     * refused.
     */
    bool draw(const Surface &frame, SDL_Texture *picture);

private:
    SDL_Renderer *_renderer;
    SDL_Texture *_indices = nullptr;
    SDL_Palette *_palette = nullptr;
    int _w;
    int _h;
};

} // namespace reluva
