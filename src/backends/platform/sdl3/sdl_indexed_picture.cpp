// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "backends/platform/sdl3/sdl_indexed_picture.h"

#include <algorithm>

namespace reluva {

bool SdlIndexedPicture::native(SDL_Renderer *renderer) {
    const auto *formats = static_cast<const SDL_PixelFormat *>(SDL_GetPointerProperty(
        SDL_GetRendererProperties(renderer), SDL_PROP_RENDERER_TEXTURE_FORMATS_POINTER, nullptr));
    if (!formats)
        return false;
    for (; *formats != SDL_PIXELFORMAT_UNKNOWN; ++formats)
        if (*formats == SDL_PIXELFORMAT_INDEX8)
            return true;
    return false;
}

SdlIndexedPicture::SdlIndexedPicture(SDL_Renderer *renderer, int w, int h) : _renderer(renderer), _w(w), _h(h) {
    _palette = SDL_CreatePalette(256);
    _indices = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_INDEX8, SDL_TEXTUREACCESS_STREAMING, w, h);
    if (!_palette || !_indices)
        return;
    // A frame drawn before the game sets a palette is black, as the processor's expansion leaves it.
    SDL_Color black[256];
    std::fill(std::begin(black), std::end(black), SDL_Color{0, 0, 0, 255});
    SDL_SetPaletteColors(_palette, black, 0, 256);
    SDL_SetTexturePalette(_indices, _palette);
    SDL_SetTextureBlendMode(_indices, SDL_BLENDMODE_NONE);
    SDL_SetTextureScaleMode(_indices, SDL_SCALEMODE_NEAREST);
}

SdlIndexedPicture::~SdlIndexedPicture() {
    if (_indices)
        SDL_DestroyTexture(_indices);
    // The texture held its own reference to the palette; this drops ours.
    if (_palette)
        SDL_DestroyPalette(_palette);
}

void SdlIndexedPicture::setColors(const Color *colors, int start, int count) {
    if (!_palette || start < 0 || start >= 256)
        return;
    count = std::min(count, 256 - start);
    SDL_Color c[256];
    for (int i = 0; i < count; ++i)
        c[i] = {colors[i].r, colors[i].g, colors[i].b, 255};
    SDL_SetPaletteColors(_palette, c, start, count);
}

bool SdlIndexedPicture::draw(const Surface &frame, SDL_Texture *picture) {
    if (!ok() || !picture || frame.format != PixelFormat::kCLUT8 || frame.w != _w || frame.h != _h)
        return false;
    if (!SDL_UpdateTexture(_indices, nullptr, frame.pixels.data(), frame.pitch))
        return false;
    SDL_Texture *was = SDL_GetRenderTarget(_renderer);
    if (!SDL_SetRenderTarget(_renderer, picture))
        return false;
    const bool drawn = SDL_RenderTexture(_renderer, _indices, nullptr, nullptr);
    SDL_SetRenderTarget(_renderer, was);
    return drawn;
}

} // namespace reluva
