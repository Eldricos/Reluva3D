// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/xwing/formats/mission.h"

#include <map>
#include <string>

namespace reluva::xwing {

/** The craft's names by number, as SHIPLIST.TXT has them. */
using CraftNames = std::map<int, std::string>;

/** A mission's numbers in words, for the data viewer; what isn't known stays a number. */
///@{
std::string describe(const Mission &mission, const Mission::Trigger &trigger, const CraftNames &craft);
/** Empty where it's always so. */
std::string describe(const Mission &mission, const Mission::Triggers &triggers, const CraftNames &craft);
/** Two pairs, one of them enough with `either`. */
std::string describe(const Mission &mission, const std::array<Mission::Triggers, 2> &pairs, bool either,
                     const CraftNames &craft);
/** Of the group it belongs to. */
std::string describe(const Mission::Group::Goal &goal);
std::string describe(const Mission &mission, const Mission::Order &order, const CraftNames &craft);
///@}

} // namespace reluva::xwing
