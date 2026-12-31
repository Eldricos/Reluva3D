// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tgb/interface/control.h"

namespace reluva::tgb {

/** Whether a control is one that scrolls, and how wide what's in it can be without going out of sight. */
///@{
bool isScroll(const Control &control);
int scrollRoom(const Control &control);
///@}

} // namespace reluva::tgb
