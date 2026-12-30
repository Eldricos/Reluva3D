// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "backends/platform/sdl3/sdl_presenter.h"
#include "common/system.h"
#include "common/types.h"

#include <SDL3/SDL.h>

#include <cstdint>

namespace reluva {

class SdlBasicLook;
class SdlPost;

/**
 * The testbed's pattern (common/test_pattern.h) shown with a display
 * profile's look, as a game's picture is, for the launcher's profile
 * editor: the same presenter, post stage and basic tier, into a texture
 * of its own.
 */
class SdlLookPreview {
public:
    /** `post` and `basic` are the system's, either null where it has none; neither is owned. */
    SdlLookPreview(SDL_Renderer *renderer, SdlPost *post, SdlBasicLook *basic);
    ~SdlLookPreview();
    SdlLookPreview(const SdlLookPreview &) = delete;
    SdlLookPreview &operator=(const SdlLookPreview &) = delete;

    /**
     * The pattern at `ms` milliseconds with the options' look, filling a
     * w x h texture as a window of that size would; null where it can't be
     * made. The texture is this preview's, good until the next draw.
     */
    SDL_Texture *draw(const DisplayOptions &options, uint64_t ms, int w, int h);

private:
    SDL_Renderer *_renderer;
    SdlPresenter _presenter;
    Surface _frame;
    SDL_Texture *_picture = nullptr;
    SDL_Texture *_target = nullptr;
    int _w = 0;
    int _h = 0;
};

} // namespace reluva
