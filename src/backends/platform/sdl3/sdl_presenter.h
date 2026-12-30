// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/picture_layout.h"
#include "common/system.h"
#include "backends/platform/sdl3/sdl_basic_look.h"
#include "backends/platform/sdl3/sdl_post.h"

#include <SDL3/SDL.h>

#include <string>
#include <vector>

namespace reluva {

/**
 * Draws a game's picture into the window where its layout says
 * (picture_layout.h), and maps the mouse back into the picture: every
 * place a game's picture is shown goes through it, 2D and 3D alike.
 * With no picture (the launcher), it changes nothing.
 */
class SdlPresenter {
public:
    /** The game's picture, width x height; 0 x 0: none. */
    void setPicture(int width, int height);
    void setOptions(const DisplayOptions &options) { _options = options; }
    /** The GPU post stage to draw through when the options want it; null: none. */
    void setPost(SdlPost *post) { _post = post; }
    /**
     * A gamma ramp (768 values 0-1: red's, green's, blue's) the post stage
     * applies to the picture; empty: none. It takes the post stage, so
     * only where there's one.
     */
    void setRamp(std::vector<float> ramp) { _ramp = std::move(ramp); }
    /**
     * Edge smoothing's mask for the game's picture (SdlPost::Picture's);
     * null: none, and no smoothing. It takes the post stage too.
     */
    void setSmoothable(SDL_Texture *mask) { _smoothable = mask; }
    /** The basic tier to draw with (Prescaled, and what's blended over); null: none. */
    void setBasicLook(SdlBasicLook *basic) { _basic = basic; }
    /**
     * The sampler the game's texture has for Pixels: PIXELART rather than
     * nearest for sharp, the same at a whole scale, but at one that isn't,
     * each pixel as wide as the next, its edges blended.
     */
    static SDL_ScaleMode scaleMode(DisplayOptions::Pixels pixels);
    /**
     * Presents `count` black frames after a picture: with vertical sync,
     * each waits for its refresh, so they show between the picture and
     * the next (common/black_frames.h).
     */
    static void presentBlack(SDL_Renderer *renderer, int count);
    /** System::setDisplayAspect's. */
    void setGameAspect(float aspect) { _gameAspect = aspect > 0 ? aspect : 0; }
    bool active() const { return _width > 0 && _height > 0; }
    int width() const { return _width; }
    int height() const { return _height; }

    /** Where the picture goes in the renderer's output now. */
    PictureLayout layout(SDL_Renderer *renderer) const;
    /**
     * Draws `texture`, a picture of the game's or a multiple of it (the
     * 3D frame at a render scale), where the layout says.
     */
    void draw(SDL_Renderer *renderer, SDL_Texture *texture) const;
    /**
     * The game's picture as it drew it this frame: the textures draw() was
     * given since endFrame(), each whole, by the nearest pixel, the first
     * opaque and the rest blended over it, at the first's size (a 3D frame's
     * at its render scale). Null if none was drawn or it can't be read.
     * Leaves the renderer's target as it was.
     */
    SDL_Surface *readPicture(SDL_Renderer *renderer) const;
    /** The frame's presented: draw() starts the next one's picture. */
    void endFrame() {
        _drawn.clear();
        _redraw = false;
    }
    /** This frame's picture is the last one's again (a pause, a toast), so passes that step with frames don't. */
    void markRedraw() { _redraw = true; }
    /** System::setFrameLooked's. */
    void setFrameLooked(bool looked) { _looked = looked; }
    bool frameLooked() const { return _looked; }
    /**
     * A point in the window, render output pixels, moved to where the
     * tube's curvature shows it (`toTube`), or back (crt::warp, unwarp);
     * unchanged where the picture isn't bent.
     */
    void bend(SDL_Renderer *renderer, float &x, float &y, bool toTube) const;
    /** A mouse event's position, in the renderer's output pixels, into the picture's; its movement too. */
    void mapEvent(SDL_Renderer *renderer, SDL_Event &event) const;
    /**
     * Draws a shortcut's toast (ASCII) at the window's top left, over the
     * picture, in SDL's own small font scaled to the window's height.
     */
    static void drawToast(SDL_Renderer *renderer, const std::string &text);
    /** The window's size for window_scale's `scale`. */
    void windowSize(int scale, int &width, int &height) const;

private:
    int _width = 0;
    int _height = 0;
    float _gameAspect = 0;
    DisplayOptions _options;
    SdlPost *_post = nullptr;
    std::vector<float> _ramp;
    SDL_Texture *_smoothable = nullptr;
    SdlBasicLook *_basic = nullptr;
    mutable std::vector<SDL_Texture *> _drawn; // this frame's, for readPicture
    bool _redraw = false;
    bool _looked = false;
};

} // namespace reluva
