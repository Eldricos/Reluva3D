// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The main menu: its layout for the window's width, the `mainmenu` model
// turning behind it seen from its camera hook, and its buttons
// (systems/menus.md).

#include "engines/odyssey/formats/gui.h"
#include "engines/odyssey/gui/painter.h"
#include "engines/odyssey/render/scene.h"

#include "common/events.h"
#include "graphics/gfx3d.h"

#include <string>

namespace reluva::odyssey {

/** What the player chose on the main menu. */
enum class MainMenuChoice {
    kNone,
    kNewGame,
    kLoadGame,
    kMovies,
    kOptions,
    kExit,
};

/** The main menu, drawn in 3D with its layout over the model. */
class MainMenu {
public:
    /**
     * Reads the layout for a window `screenW` by `screenH` and the model,
     * its meshes made in `renderer` with `textures`; all must outlive it.
     * @return An error if the layout or the model doesn't read.
     */
    Error open(const kotor::Resources &resources, GUIPainter &painter, gfx::Renderer3D &renderer,
               TextureCache &textures, int screenW, int screenH);

    /** Takes the pointer's and buttons' events; what was chosen, if anything. */
    MainMenuChoice event(const Event &ev);
    /**
     * Begins a frame `seconds` after the menu opened and draws the model,
     * then the layout, when `withLayout`, on `overlay`, a surface of the
     * window's size, which it clears first. The caller ends the frame.
     */
    void draw(gfx::Renderer3D &renderer, Surface &overlay, float seconds, bool withLayout = true);

    /** The layout it took (for the record and the viewer). */
    const std::string &layoutName() const { return _layoutName; }
    /** The tag of the control under the pointer, "" for none. */
    const std::string &hovered() const { return _hovered; }

private:
    // The window's point (x, y) in the layout's pixels.
    void toLayout(int x, int y, int &lx, int &ly) const;
    std::string controlAt(int x, int y) const;

    GUIPainter *_painter = nullptr;
    GUILayout _layout;
    std::string _layoutName;
    SceneModel _model;
    int _animation = -1;
    int _hook = -1;
    int _screenW = 0;
    int _screenH = 0;
    Surface _drawn; // the layout's size, then scaled to the window
    std::string _hovered;
    std::string _pressed;
};

/** The main menu's buttons' choices, by the controls' tags (in lower case). */
MainMenuChoice mainMenuChoiceOf(const std::string &tag);

} // namespace reluva::odyssey
