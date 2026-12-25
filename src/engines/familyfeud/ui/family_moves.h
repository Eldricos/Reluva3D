// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/familyfeud/ui/stage.h"

namespace reluva::familyfeud {

/**
 * How the five behind the desk move, each picture for its time
 * (docs/engines/familyfeud/systems/screens.md).
 */
///@{
/** The others turn to the one who's asked, or, asked as a whole, to the one in the middle. */
///@{
void turnToMember(Stage &stage, int family, int member);
void turnTogether(Stage &stage, int family);
///@}
/** They're glad of a right answer, or sorry for a wrong one, and stand again. */
void react(Stage &stage, int family, bool glad);
///@}

} // namespace reluva::familyfeud
