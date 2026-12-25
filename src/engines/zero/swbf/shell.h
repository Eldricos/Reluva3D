// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/events.h"
#include "common/types.h"
#include "engines/zero/formats/catalog.h"
#include "engines/zero/interface/screens.h"
#include "engines/zero/swbf/shell_state.h"
#include "graphics/gfx3d.h"

#include <memory>
#include <set>
#include <string>
#include <vector>

namespace reluva::zero::swbf {

/** The size the menus are drawn at. */
///@{
constexpr int kShellWidth = 800;
constexpr int kShellHeight = 600;
///@}

/**
 * The menus: the game's own scripts, from the logos to the maps chosen, with
 * the functions they call (docs/engines/zero/games/swbf/systems/interface.md).
 */
class Shell {
public:
    /**
     * All but the state must outlive it.
     * @param state What the menus before it left (leave()), or a new one.
     */
    Shell(gfx::Renderer3D &renderer, audio::Mixer &mixer, const Catalog &catalog, ShellState state);
    ~Shell();
    Shell(const Shell &) = delete;
    Shell &operator=(const Shell &) = delete;

    /** Runs the scripts that make the menus, up to the first screen. */
    Error start();
    /** What the player did. */
    void handle(const Event &event);
    /** A frame. */
    void update(float seconds);
    /** Draws it. */
    Error draw();

    /** Whether the player chose to leave. */
    bool isLeaving() const { return _state.quitting; }
    /** Whether they chose what to play; and what, in order. */
    ///@{
    bool isEntering() const { return _state.entering; }
    const std::vector<Mission> &missions() const { return _state.missions; }
    ///@}
    /** What's kept over a battle, for the menus after it; these are done with then. */
    ShellState leave();
    /** Plays its sounds, for the screen while a map loads. */
    SoundPlayer &sounds() { return _sounds; }
    /** A text of the game's by its key. */
    std::u16string localize(const std::string &key) const { return _state.localize(key); }
    /** The screens, for tests. */
    const InterfaceScreens &screens() const { return _screens; }
    /** What went wrong in the scripts, once each. */
    const std::set<std::string> &problems() const { return _host.problems(); }
    /** The scripts, for tests. */
    ScriptHost &host() { return _host; }

private:
    bool doFile(const std::string &name);
    void readDataFile(const std::string &name);
    void addFunctions();
    void learnSounds();

    gfx::Renderer3D &_renderer;
    const Catalog &_catalog;
    size_t _file = 0; // the menus' own, where names are looked for first
    ScriptHost _host;
    InterfaceScreens _screens{_host};
    InterfaceFonts _fonts;
    Assets _assets;
    InterfacePainter _painter;
    SoundPlayer _sounds;
    FilmPlayer _films;
    ShellState _state;
    std::set<std::string> _dataFiles; // read already
    ControlCode _wheel = kNoControl;  // turned this frame
};

} // namespace reluva::zero::swbf
