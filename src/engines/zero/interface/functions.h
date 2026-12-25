// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/interface/painter.h"
#include "engines/zero/interface/screens.h"
#include "engines/zero/script/host.h"

#include <functional>
#include <string>

namespace reluva::zero {

/** What the interface's functions work with; all of it must outlive the host. */
struct InterfaceContext {
    InterfaceScreens &screens;
    InterfaceFonts &fonts;
    /** The game's text for a key, in capitals or not; the key itself if there's none. */
    std::function<std::u16string(const std::string &)> localize;
    float width = 0; ///< The screen's, in pixels.
    float height = 0;
};

/**
 * Gives the scripts the functions that make and change the interface's
 * objects, show screens and popups, and say where things are:
 * "ScriptCB_IFObj_SetPos" and the like
 * (docs/engines/zero/games/swbf/systems/interface.md).
 */
void addInterfaceFunctions(ScriptHost &host, const InterfaceContext &context);

} // namespace reluva::zero
