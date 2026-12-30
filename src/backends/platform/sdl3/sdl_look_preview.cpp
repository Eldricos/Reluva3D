// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "backends/platform/sdl3/sdl_look_preview.h"

#include "common/test_pattern.h"

namespace reluva {

SdlLookPreview::SdlLookPreview(SDL_Renderer *renderer, SdlPost *post, SdlBasicLook *basic) : _renderer(renderer) {
    _presenter.setPost(post);
    _presenter.setBasicLook(basic);
    _presenter.setPicture(test_pattern::kWidth, test_pattern::kHeight);
}

SdlLookPreview::~SdlLookPreview() {
    if (_picture)
        SDL_DestroyTexture(_picture);
    if (_target)
        SDL_DestroyTexture(_target);
}

SDL_Texture *SdlLookPreview::draw(const DisplayOptions &options, uint64_t ms, int w, int h) {
    if (!_renderer || w <= 0 || h <= 0)
        return nullptr;
    if (!_picture) {
        _picture = SDL_CreateTexture(_renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING,
                                     test_pattern::kWidth, test_pattern::kHeight);
        if (!_picture)
            return nullptr;
        SDL_SetTextureBlendMode(_picture, SDL_BLENDMODE_NONE);
    }
    if (!_target || w != _w || h != _h) {
        if (_target)
            SDL_DestroyTexture(_target);
        _target = SDL_CreateTexture(_renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, w, h);
        _w = _target ? w : 0;
        _h = _target ? h : 0;
        if (!_target)
            return nullptr;
        // Shown a texel a pixel, so the mask's stripes stay the window's.
        SDL_SetTextureScaleMode(_target, SDL_SCALEMODE_NEAREST);
    }
    test_pattern::picture(ms, _frame);
    SDL_UpdateTexture(_picture, nullptr, _frame.pixels.data(), _frame.pitch);
    SDL_SetTextureScaleMode(_picture, SdlPresenter::scaleMode(options.pixels));
    _presenter.setOptions(options);
    SDL_Texture *const previous = SDL_GetRenderTarget(_renderer);
    SDL_SetRenderTarget(_renderer, _target);
    SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
    SDL_RenderClear(_renderer);
    _presenter.draw(_renderer, _picture);
    _presenter.endFrame();
    SDL_SetRenderTarget(_renderer, previous);
    return _target;
}

} // namespace reluva
