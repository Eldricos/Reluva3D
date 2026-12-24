// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once
#include "common/maths.h"

#include <algorithm>
#include <cmath>

namespace reluva::layout {
/** Reserve room for both panels even at high interface scaling. */
inline float stackedLibraryHeight(float height, float scale) {
    if (!std::isfinite(height) || !std::isfinite(scale))
        return 1.0f;
    const float available = std::max(1.0f, height);
    return std::max(1.0f, std::min(available * 0.55f, std::max(80.0f * scale, available * 0.45f)));
}

/** Relative luminance of an sRGB colour. */
inline float luminance(const float *rgb) {
    auto linear = [](float v) {
        v = std::isfinite(v) ? std::clamp(v, 0.0f, 1.0f) : 0.0f;
        return v <= 0.04045f ? v / 12.92f : maths::pow((v + 0.055f) / 1.055f, 2.4f);
    };
    return 0.2126f * linear(rgb[0]) + 0.7152f * linear(rgb[1]) + 0.0722f * linear(rgb[2]);
}
/** Contrast ratio between two opaque colours. */
inline float contrast(const float *a, const float *b) {
    const auto x = luminance(a);
    const auto y = luminance(b);
    return (std::max(x, y) + 0.05f) / (std::min(x, y) + 0.05f);
}
/** Clamp initial dialog dimensions to available viewport space. */
inline float dialogExtent(float desired, float available) {
    if (!std::isfinite(desired) || !std::isfinite(available))
        return 1.0f;
    return std::max(1.0f, std::min(desired, available - 16.0f));
}

/**
 * A large window's width (Settings, Game Controls): most of the launcher's,
 * so long pages need little scrolling, but no wider than reads well.
 */
inline float largeWindowWidth(float available, float scale) {
    if (!std::isfinite(available) || !std::isfinite(scale))
        return 1.0f;
    return dialogExtent(std::min(available * 0.75f, 980.0f * std::max(0.5f, scale)), available);
}
/** A large window's height, and the most a window that fits its content grows to. */
inline float largeWindowHeight(float available) {
    if (!std::isfinite(available))
        return 1.0f;
    return dialogExtent(available * 0.88f, available);
}
/** Whether a setting's label fits beside its control, or goes above it. */
inline bool labelsBeside(float width, float scale) {
    return std::isfinite(width) && std::isfinite(scale) && width >= 520.0f * std::max(0.5f, scale);
}

/** Choose a single-pane layout when two usable panels cannot fit. */
inline bool narrow(float width, float scale) {
    return !std::isfinite(width) || !std::isfinite(scale) || width < 580.0f * std::max(0.5f, scale);
}
/** Keep grid column counts and tile dimensions within ImGui limits. */
inline int gridColumns(float width, float scale) {
    if (!std::isfinite(width) || !std::isfinite(scale))
        return 1;
    return std::clamp(static_cast<int>(std::clamp(width / (144.0f * std::max(0.5f, scale)), 1.0f, 32.0f)), 1, 32);
}
/** Keep a visible details region while allowing the actions to scroll. */
inline float actionHeight(float height, float row, float desiredRows) {
    if (!std::isfinite(height) || !std::isfinite(row) || !std::isfinite(desiredRows) || row <= 0 || desiredRows <= 0)
        return 1.0f;
    return std::max(1.0f, std::min(desiredRows * row, height - std::max(3.0f * row, height * 0.25f)));
}
} // namespace reluva::layout
