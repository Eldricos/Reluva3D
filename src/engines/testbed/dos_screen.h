// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/pc_speaker.h"
#include "common/types.h"

#include <vector>

namespace reluva::testbed {

/**
 * The testbed's DOS screen: what a CGA game is made of, to be looked at.
 * The card's 16 colours, the 8x8 font, and a circle that's round only when
 * the picture has its 4:3 shape.
 * @param screen A kCLUT8 surface of 320x200, coloured by cga::kColors.
 */
void drawDosScreen(Surface &screen);

/** A scale up and down on the PC's speaker. */
std::vector<audio::PCSpeaker::Note> dosTune();

} // namespace reluva::testbed
