// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/system.h"
#include "common/types.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/scene_gpu.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace reluva::factor5 {

/**
 * The game's frames in the window, as its settings have them: its 3D in
 * the frames or drawn by the graphics card (`drawing`), there larger
 * (`renderscale`) and smoothed (`antialiasing`), and the window wide
 * (`widescreen`), the 4:3 menus then in its middle.
 */
class Picture {
public:
    Picture(System &system, const std::map<std::string, std::string> &settings);
    ~Picture();
    Picture(const Picture &) = delete;
    Picture &operator=(const Picture &) = delete;

    /** Makes the window's picture, black. Without a card for the 3D, it's to be drawn in the frames. */
    Error open();
    /** Whether the graphics card draws the 3D, which has to come with the frames. After open(). */
    bool onCard() const { return _onCard; }
    /** How wide the game is to fly at 480 lines; 0 at its own 4:3. */
    int wideWidth() const { return _wide; }
    /** Shows a frame, 0xAARRGGBB, with `scene`, if any, where its alpha is less than 255. */
    Error show(const std::vector<uint32_t> &pixels, int width, int height, const x86::DirectX::Scene *scene);
    /** Puts the mouse's place and movement in `event` from the window's picture into the game's. */
    void toGame(Event &event) const;

private:
    Error resize(int width, int height);

    System &_sys;
    bool _wantCard;
    bool _onCard = false;
    int _scale;
    int _samples;
    int _wide;
    Surface _screen;
    x86::SceneGpu _scenes;
    int _margin = 0; // of the frame, at each side
};

} // namespace reluva::factor5
