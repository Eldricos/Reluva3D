// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "graphics/font.h"

#include <string>
#include <string_view>
#include <vector>

namespace reluva::yahtzee {

/** Regular labels and bold caption bars at 640×480. */
inline constexpr font::RasterFont kDialogFont{5, 8, font::Spacing::kProportional, font::Face::kDesktop};
inline constexpr font::RasterFont kDialogTitleFont{5, 8, font::Spacing::kProportional, font::Face::kDesktop,
                                                   font::Weight::kBold};

/** The rows from one line of a dialog's label to the next. */
inline constexpr int kDialogLineHeight = 13;

/** A control's title as it's drawn: `&` before a letter marks it and isn't drawn, `&&` is one `&`. */
std::string captionText(std::string_view label);

/**
 * A label's lines as a dialog draws them: at its line ends, and with
 * `wrap`, wherever the next word would pass `width` pixels (a word
 * wider than that is cut between letters). With `letters`, measured
 * with them, else with setExtraLetters's.
 */
std::vector<std::string_view> textLines(std::string_view label, const font::RasterFont &raster, int width, bool wrap,
                                        const font::ExtraLetters *letters = nullptr);

/** Classic's scorecard metrics for the guest's height −14 and default width. */
inline constexpr font::RasterFont kScoreFont{7, 10, font::Spacing::kTabular, font::Face::kDesktop};

} // namespace reluva::yahtzee
