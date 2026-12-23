// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "graphics/font.h"

namespace reluva::yahtzee {

/** Regular labels and bold caption bars at 640×480. */
inline constexpr font::RasterFont kDialogFont{5, 8, font::Spacing::kProportional, font::Face::kDesktop};
inline constexpr font::RasterFont kDialogTitleFont{5, 8, font::Spacing::kProportional, font::Face::kDesktop,
                                                   font::Weight::kBold};

/** Classic's scorecard metrics for the guest's height −14 and default width. */
inline constexpr font::RasterFont kScoreFont{7, 10, font::Spacing::kTabular, font::Face::kDesktop};

} // namespace reluva::yahtzee
