// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/engine.h"
#include "engines/idtech3/client/page.h"
#include "engines/idtech3/formats/shader.h"
#include "engines/idtech3/games.h"

#include "common/archive.h"
#include "common/system.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace reluva::idtech3 {

/**
 * A game run: its files mounted, its settings, and its pages (the Start
 * page, single player, Holomatch's menus and play) until the player
 * leaves.
 *
 * Esc a page doesn't take goes back to the Start page, and Esc there
 * leaves. A mod chosen in the menus mounts the files again and builds the
 * pages anew. The data viewer adds its developer tools: one choice on the
 * Start page, after which Ctrl+Tab steps through every page until the
 * Start page is shown again.
 */
class Session : public Engine {
public:
    /** The pages shown, the Start page first. */
    using Pages = std::vector<std::unique_ptr<Page>>;

    /**
     * Adds the developer tools' pages; called each time the pages are
     * built. Only reluva-viewer has them, so reluva passes none.
     */
    using ToolPages = std::function<void(PageContext &ctx, Pages &pages)>;

    /** The game `target` names; Elite Force for an id this engine doesn't know. */
    Session(System &system, GameTarget target, ToolPages tools = {});

    /**
     * Mounts the game's files (the Expansion Pack and the mod as its
     * settings say) and shows its pages until the player leaves.
     * @return An error if the files or the graphics can't be started.
     */
    Error run() override;

private:
    Error mountFiles(const std::string &mod, const std::vector<std::string> &skip, std::vector<std::string> &warnings);
    void startSettings(PageContext &ctx);
    Error runPages(PageContext &ctx, const std::string &resume, std::string &switchedFrom);

    System &_sys;
    GameTarget _target;
    ToolPages _tools;
    const GameInfo _game; // with its release's own details
    SearchSet _files;
    ShaderLibrary _shaders;
    Surface _screen;
};

} // namespace reluva::idtech3
