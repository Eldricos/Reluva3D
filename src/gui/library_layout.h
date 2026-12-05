// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cmath>

namespace reluva::layout {
/** Choose a single-pane layout when two usable panels cannot fit. */
inline bool narrow(float width, float scale) {
    return width < 580.0f * std::max(0.5f, scale);
}
/** Keep grid column counts and tile dimensions within ImGui limits. */
inline int gridColumns(float width, float scale) {
    return std::clamp(static_cast<int>(std::clamp(width / (144.0f * std::max(0.5f, scale)), 1.0f, 32.0f)), 1, 32);
}
/** Keep a visible details region while allowing the actions to scroll. */
inline float actionHeight(float height, float row, float desiredRows) {
    return std::max(1.0f, std::min(desiredRows * row, height - std::max(3.0f * row, height * 0.25f)));
}
}
