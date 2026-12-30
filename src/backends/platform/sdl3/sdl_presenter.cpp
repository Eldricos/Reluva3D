// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "backends/platform/sdl3/sdl_presenter.h"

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
    SDL_RenderTexture(renderer, texture, &source, &dest);
}

void SdlPresenter::mapEvent(SDL_Renderer *renderer, SDL_Event &event) const {
    if (!active())
        return;
    const PictureLayout l = layout(renderer);
    if (l.empty())
        return;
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

void SdlPresenter::windowSize(int scale, int &width, int &height) const {
    scaledWindowSize(_width, _height, scale, _options, _gameAspect, width, height);
}

} // namespace reluva
