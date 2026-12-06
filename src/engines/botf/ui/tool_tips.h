// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/botf/formats/text_table.h"
#include "engines/botf/ui/assets.h"

#include <cstdint>

// The tips the game shows for its controls (docs/engines/botf/systems/screens.md,
// "The game menu").

namespace reluva::botf {

/**
 * The game's tool tips: teachtip.tdb's, keyed by the id of the widget each
 * is for, drawn by the pointer in a black box with a purple border once
 * the pointer has been on the widget a while.
 */
class ToolTips {
public:
    /**
     * How long the pointer is on a widget before its tip shows: 20 to 23
     * frames of a 30-frame recording of the game, 0.67 to 0.77 seconds.
     */
    static constexpr uint64_t kDelayMillis = 700;

    /** Reads teachtip.tdb from `assets`, which must outlive it; without it there are none. */
    void load(Assets &assets);
    /** Whether there's a tip for widget `id`. */
    bool has(int32_t id) const { return _tips.find(uint32_t(id)) != nullptr; }
    /** The widget the pointer is on at `now` (milliseconds), or 0: its tip waits from when it was first. */
    void point(int32_t id, uint64_t now);
    /**
     * The pointed widget's tip, by the pointer at (x, y) and kept on the
     * 800x600 screen, if it's been pointed at kDelayMillis by `now`;
     * nothing if it has no tip.
     */
    void draw(Surface &screen, int x, int y, uint64_t now) const;

private:
    void drawTip(Surface &screen, int32_t id, int x, int y) const;

    Assets *_assets = nullptr;
    TextTable _tips;
    int32_t _pointed = 0;
    uint64_t _since = 0; // when _pointed was first pointed at
};

} // namespace reluva::botf
