// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

namespace reluva::keen::galaxy {

struct Game;
struct World;

/**
 * Does what the program's keys for testing ask for, held with F10, of those
 * that are of no use to a player; whether one was. Only with developerMode().
 */
bool hearTestKeys(World &world);

/** Hides the game behind a DOS prompt until Escape's pressed: F9, with developerMode() too. */
void showPrompt(Game &game);

/** Ends a recording once there's no room for more of it, as its key does. */
void endFullRecording(World &world);

} // namespace reluva::keen::galaxy
