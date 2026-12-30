// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Set for the engine and what links it by src/engines/platformer/CMakeLists.txt, from the RELUVA_PLATFORMER_EDITOR
// option.
#ifndef RELUVA_PLATFORMER_EDITOR
#error "RELUVA_PLATFORMER_EDITOR isn't set: link reluva_engine_platformer"
#endif

namespace reluva::platformer {

/**
 * Whether the level editor (editor/) is built in: on for making games, off for a Reluva that releases one with no
 * editor at all (cmake -DRELUVA_PLATFORMER_EDITOR=OFF). Without it the launcher offers no Start In, the main menu no
 * Level Editor, whatever a game's game.ini says.
 *
 * The code that opens the editor needs #if RELUVA_PLATFORMER_EDITOR, as editor/ isn't compiled; the rest uses this.
 */
inline constexpr bool kEditorBuilt = RELUVA_PLATFORMER_EDITOR != 0;

} // namespace reluva::platformer
