// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "backends/platform/sdl3/sdl_presenter.h"

#include "common/crt.h"

#include <algorithm>

namespace reluva {

void SdlPresenter::setPicture(int width, int height) {
    _width = std::max(0, width);
    _height = std::max(0, height);
}

PictureLayout SdlPresenter::layout(SDL_Renderer *renderer) const {
    int w = 0;
    int h = 0;
    if (!active() || !renderer || !SDL_GetCurrentRenderOutputSize(renderer, &w, &h))
        return {};
    return layoutPicture(_width, _height, w, h, _options, _gameAspect);
}

void SdlPresenter::draw(SDL_Renderer *renderer, SDL_Texture *texture) const {
    if (!texture)
        return;
    _drawn.push_back(texture);
    if (!active()) {
        SDL_RenderTexture(renderer, texture, nullptr, nullptr);
        return;
    }
    const PictureLayout l = layout(renderer);
    if (l.empty())
        return;
    // A texture larger than the picture (rendered at a scale) is cut alike.
    const float byX = float(texture->w) / float(_width);
    const float byY = float(texture->h) / float(_height);
    const SDL_FRect source{l.source.x * byX, l.source.y * byY, l.source.w * byX, l.source.h * byY};
    const SDL_FRect dest{l.dest.x, l.dest.y, l.dest.w, l.dest.h};
    // The post stage, where there is one, does Prescaled as Sharp, and its
    // own scanlines.
    const bool post = _post && (SdlPost::wanted(_options) || !_ramp.empty() || _smoothable);
    if (post)
        // The passes that step with frames take only a new frame's first
        // texture: the game's picture, not what's drawn over it; nor is
        // that smoothed.
        _post->draw(renderer, texture, source, dest, _options,
                    {byY, crt::linesPerRow(_options, _height), !_redraw && _drawn.size() == 1,
                     _ramp.empty() ? nullptr : _ramp.data(), _drawn.size() == 1 ? _smoothable : nullptr, _looked});
    else if (_basic && _options.pixels == DisplayOptions::Pixels::kPrescaled)
        _basic->drawPrescaled(texture, source, dest);
    else
        SDL_RenderTexture(renderer, texture, &source, &dest);
    // The stage draws what's blended over the picture itself.
    if (_basic && !post) {
        const float lines = float(crt::linesPerRow(_options, _height));
        _basic->drawOver(dest, float(l.source.y) * lines, float(l.source.h) * lines, _options);
    }
}

SDL_Surface *SdlPresenter::readPicture(SDL_Renderer *renderer) const {
    if (_drawn.empty())
        return nullptr;
    SDL_Texture *picture =
        SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, _drawn[0]->w, _drawn[0]->h);
    if (!picture)
        return nullptr;
    SDL_Texture *outer = SDL_GetRenderTarget(renderer);
    SDL_SetRenderTarget(renderer, picture);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    for (size_t i = 0; i < _drawn.size(); ++i) {
        SDL_Texture *t = _drawn[i];
        SDL_ScaleMode scale = SDL_SCALEMODE_NEAREST;
        SDL_BlendMode blend = SDL_BLENDMODE_NONE;
        SDL_GetTextureScaleMode(t, &scale);
        SDL_GetTextureBlendMode(t, &blend);
        SDL_SetTextureScaleMode(t, SDL_SCALEMODE_NEAREST);
        if (i == 0)
            SDL_SetTextureBlendMode(t, SDL_BLENDMODE_NONE);
        SDL_RenderTexture(renderer, t, nullptr, nullptr);
        SDL_SetTextureScaleMode(t, scale);
        SDL_SetTextureBlendMode(t, blend);
    }
    SDL_Surface *out = SDL_RenderReadPixels(renderer, nullptr);
    SDL_SetRenderTarget(renderer, outer);
    SDL_DestroyTexture(picture);
    return out;
}

void SdlPresenter::presentBlack(SDL_Renderer *renderer, int count) {
    for (int i = 0; i < count; ++i) {
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        SDL_RenderPresent(renderer);
    }
}

SDL_ScaleMode SdlPresenter::scaleMode(DisplayOptions::Pixels pixels) {
    switch (pixels) {
    case DisplayOptions::Pixels::kNearest:
    case DisplayOptions::Pixels::kPrescaled: // the prescale's; the presenter smooths the rest
        return SDL_SCALEMODE_NEAREST;
    case DisplayOptions::Pixels::kSmooth:
        return SDL_SCALEMODE_LINEAR;
    default:
        return SDL_SCALEMODE_PIXELART;
    }
}

void SdlPresenter::bend(SDL_Renderer *renderer, float &x, float &y, bool toTube) const {
    if (!_post || !SdlPost::wanted(_options) || !SdlPost::warps(_options) || !active())
        return;
    const PictureLayout l = layout(renderer);
    if (l.empty())
        return;
    float u = (x - l.dest.x) / l.dest.w * 2 - 1;
    float v = (y - l.dest.y) / l.dest.h * 2 - 1;
    if (toTube)
        crt::warp(crt::bulge(_options.curvature), u, v);
    else
        crt::unwarp(crt::bulge(_options.curvature), u, v);
    x = l.dest.x + (u + 1) / 2 * l.dest.w;
    y = l.dest.y + (v + 1) / 2 * l.dest.h;
}

void SdlPresenter::mapEvent(SDL_Renderer *renderer, SDL_Event &event) const {
    if (!active())
        return;
    const PictureLayout l = layout(renderer);
    if (l.empty())
        return;
    // The point the player sees, on a curved tube, is where it shows.
    switch (event.type) {
    case SDL_EVENT_MOUSE_MOTION:
        bend(renderer, event.motion.x, event.motion.y, true);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        bend(renderer, event.button.x, event.button.y, true);
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        bend(renderer, event.wheel.mouse_x, event.wheel.mouse_y, true);
        break;
    default:
        break;
    }
    switch (event.type) {
    case SDL_EVENT_MOUSE_MOTION:
        l.toPicture(event.motion.x, event.motion.y, event.motion.x, event.motion.y);
        event.motion.xrel /= l.scaleX();
        event.motion.yrel /= l.scaleY();
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        l.toPicture(event.button.x, event.button.y, event.button.x, event.button.y);
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        l.toPicture(event.wheel.mouse_x, event.wheel.mouse_y, event.wheel.mouse_x, event.wheel.mouse_y);
        break;
    default:
        break;
    }
}

void SdlPresenter::drawToast(SDL_Renderer *renderer, const std::string &text) {
    int w = 0;
    int h = 0;
    if (text.empty() || !SDL_GetCurrentRenderOutputSize(renderer, &w, &h) || h <= 0)
        return;
    // SDL's font is 8 pixels a character; 8 times a whole number, about
    // a thirtieth of the window's height, and a margin of half that.
    const float scale = float(std::max(1, h / 240));
    const float glyph = float(SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE);
    const float margin = glyph * scale / 2;
    const SDL_FRect box{margin, margin, (float(text.size()) * glyph + glyph) * scale, glyph * 2 * scale};
    SDL_BlendMode previous = SDL_BLENDMODE_NONE;
    SDL_GetRenderDrawBlendMode(renderer, &previous);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 176);
    SDL_RenderFillRect(renderer, &box);
    SDL_SetRenderDrawBlendMode(renderer, previous);
    SDL_SetRenderScale(renderer, scale, scale);
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderDebugText(renderer, (box.x + glyph * scale / 2) / scale, (box.y + glyph * scale / 2) / scale,
                        text.c_str());
    SDL_SetRenderScale(renderer, 1, 1);
}

void SdlPresenter::windowSize(int scale, int &width, int &height) const {
    scaledWindowSize(_width, _height, scale, _options, _gameAspect, width, height);
}

} // namespace reluva
