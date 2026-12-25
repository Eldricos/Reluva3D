// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What moves by itself in episode 4: see
// docs/engines/keen/games/keen4/systems/creatures.md.

#include "engines/keen/galaxy/episode.h"

#include <span>

namespace reluva::keen::galaxy::episode4 {

/** Creatures, each put in the level at a tile. */
///@{
void addSlug(World &world, int x, int y);
void addCouncilMember(World &world, int x, int y);
void addEgg(World &world, int x, int y);
void addEagle(World &world, int x, int y);
void addMushroom(World &world, int x, int y);
void addArachnut(World &world, int x, int y);
void addSkypest(World &world, int x, int y);
void addWormouth(World &world, int x, int y);
void addThundercloud(World &world, int x, int y);
void addBerkeloid(World &world, int x, int y);
void addInchworm(World &world, int x, int y);
void addFoot(World &world, int x, int y);
void addBounder(World &world, int x, int y);
void addLick(World &world, int x, int y);
void addTreasureEater(World &world, int x, int y);
void addMimrock(World &world, int x, int y);
void addDopefish(World &world, int x, int y);
void addSchoolfish(World &world, int x, int y);
void addSprite(World &world, int x, int y);
void addPrincess(World &world, int x, int y);
///@}

/** Their states' functions. */
///@{
std::span<const Function<Action>> walkerActions();
std::span<const Function<Contact>> walkerContacts();
std::span<const Function<Action>> flierActions();
std::span<const Function<Contact>> flierContacts();
std::span<const Function<Action>> jumperActions();
std::span<const Function<Contact>> jumperContacts();
std::span<const Function<Action>> swimmerActions();
std::span<const Function<Contact>> swimmerContacts();
///@}

} // namespace reluva::keen::galaxy::episode4
