// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <string>
#include <variant>
#include <vector>

namespace reluva::ui {

/** A control Dear ImGui drew: what a test finds it by, and where to press it. */
struct Item {
    uint32_t id = 0;
    /** As given to ImGui, with any "##" or "###" part. */
    std::string label;
    /** Its rectangle, in the window's pixels. */
    float x0 = 0;
    float y0 = 0;
    float x1 = 0;
    float y1 = 0;
    bool disabled = false;
};

/**
 * Turns the recording of the current ImGui context's controls on or off,
 * through Dear ImGui's hooks for a test engine (IMGUI_ENABLE_TEST_ENGINE).
 * Off, which it is unless a test turns it on, the hooks aren't called.
 */
void recordItems(bool on);

/** The controls drawn since the last call, in the order they were drawn. */
std::vector<Item> takeItems();

/** `label` as shown: without its "##" or "###" part. */
std::string shownLabel(const std::string &label);

/**
 * The id ImGui gives a control, for one drawn with no label it reports (a
 * combo box's, say): its window's title, then each ID pushed, a text or a
 * number, then its own label, as ImGui hashes them.
 *
 * @param path {"###mods", "##profile"}, or {"Import profile", 0, "##copy"}.
 */
uint32_t itemId(const std::vector<std::variant<std::string, int>> &path);

} // namespace reluva::ui
