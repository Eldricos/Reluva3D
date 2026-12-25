// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Items and platforms, which both episodes have: see docs/engines/keen/systems/galaxy-keen.md.

#include "engines/keen/galaxy/world.h"

namespace reluva::keen::galaxy {

/** What the info layer has where a platform turns back, or stops while a switch is off. */
constexpr int kBlock = 0x1f;

/** Has something face the way it goes. @param way Up, right, down or left, from 0. */
void setWay(Object &object, int way);

/** Things, each put in the level at a tile. */
///@{
/** @param number Which item: its place in ItemStates::pictures. */
void addItem(World &world, int x, int y, int number);
/** A platform that sinks under Keen. */
void addSinkingPlatform(World &world, int x, int y);
///@}

/** Moves a platform to and fro; `column` is where its blocks are when it goes up and down, in tiles from its left. */
void movePlatform(World &world, Object &platform, int column);

/** What states' functions do. */
namespace thing_actions {

/** Goes through an item's pictures. */
void itemShow(World &world, Object &item);
/** Has a platform go to and fro. */
void platformGo(World &world, Object &platform);
/** A sinking platform's three: where it belongs, going down, and going back up. */
///@{
void sinkerWait(World &world, Object &platform);
void sinkerSink(World &world, Object &platform);
void sinkerRise(World &world, Object &platform);
///@}

} // namespace thing_actions

} // namespace reluva::keen::galaxy
