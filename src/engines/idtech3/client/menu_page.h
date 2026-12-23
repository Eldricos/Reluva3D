// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/idtech3/audio/sound_system.h"
#include "engines/idtech3/audio/sounds.h"
#include "engines/idtech3/client/console_drawer.h"
#include "engines/idtech3/client/page.h"
#include "engines/idtech3/client/joystick_input.h"
#include "engines/idtech3/client/menu_layer.h"
#include "engines/idtech3/client/server_browser.h"

#include <memory>
#include <string>
#include <vector>

namespace reluva::idtech3 {

/**
 * The Menu page (page.h): Holomatch's own menus, the game's vm/ui.qvm,
 * drawn in 3D.
 */
class MenuPage : public Page {
public:
    /** Shows nothing (count() 0) unless the game is Elite Force with a vm/ui.qvm. */
    explicit MenuPage(PageContext &ctx);
    ~MenuPage() override;
    const char *name() const override { return "Menu"; }
    size_t count() const override { return _available ? 1 : 0; }
    void activate() override;
    void deactivate() override;
    void handleEvent(const Event &ev) override;
    void update(uint64_t nowMs) override;
    bool uses3D() const override { return _renderer != nullptr; }
    bool takesKey(const Event &ev) const override;

private:
    void start();
    void checkCommands();
    // One command of the menus' or the console's; false if it isn't one
    // the page runs.
    bool runCommand(const std::string &command);
    // The console over the menus, as the original's: what it's typed
    // runs as a command.
    void consoleEvent(const Event &ev);
    void consoleCommand(const std::string &text);
    void drawConsole(uint64_t nowMs);
    void print(const std::string &text);
    // The menus' music, from the start of `intro`, then `loop` (both
    // empty: none).
    void playMusic(const std::string &intro, const std::string &loop);

    bool _available = false;
    gfx::Renderer3D *_renderer = nullptr;
    // r_mode
    int _frameW = 960;
    int _frameH = 720;
    bool _restart = false; // the menus ran vid_restart
    CvarStore &_cvars = _ctx.cvars;
    std::unique_ptr<ServerBrowser> _browser; // the server list's, once the menus start
    MenuLayer _menus{_ctx, _ctx.cvars};      // kept running while other pages are shown
    JoystickInput _joystick;                 // its keys (buttons, the arrows its axes give) for the menus
    std::string _lastCommand;                // shown for a while, to see what buttons do
    uint64_t _lastCommandMs = 0;
    Surface _overlay;
    SoundLibrary _soundLibrary{_ctx.files};
    std::unique_ptr<SoundSystem> _music; // while the page is shown
    std::string _musicIntro;             // what the menus asked for last, to pick up again
    std::string _musicLoop;
    uint64_t _shownMs = 0;
    bool _consoleOpen = false;
    ConsoleShaders _consoleShaders;
    bool _consoleShadersLoaded = false; // from the menus' shaders, since they were attached
};

} // namespace reluva::idtech3
