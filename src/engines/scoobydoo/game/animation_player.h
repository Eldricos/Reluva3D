// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/scoobydoo/formats/scripts.h"

#include <cstdint>
#include <vector>

namespace reluva::scoobydoo {

/** What one of an animation's layers shows now. */
struct ShownLayer {
    ResourceRef picture;
    int x = 0;
    int y = 0;
    uint16_t layer = 0; // which of the animation's layers
};

/**
 * Plays one part of an animation over time
 * (docs/engines/scoobydoo/games/jinx/systems/scripts.md, Playing a
 * scene): from the frame with its mark, each frame for its time. A frame
 * with kind 11 goes on to the frame with that mark instead of the next;
 * a held frame stays until release(); the part ends on reaching another
 * part's first frame, or the last frame, and its layers are left as they
 * were. The cues and sounds of the frames it shows are kept for
 * takeCues() and takeSounds().
 */
class AnimationPlayer {
public:
    explicit AnimationPlayer(const ScriptAnimation &animation) : _animation(&animation) {}

    /** Starts the part at `mark`, or the first frame for 0; its layers emptied first. */
    Error play(uint16_t mark);
    /** Moves on by `ms` milliseconds. */
    void advance(uint32_t ms);
    /** Lets a held frame go on to the next. */
    void release();

    /** Whether the part has come to its end. */
    bool finished() const { return _finished; }
    /** Whether it's waiting on a held frame. */
    bool held() const;
    uint16_t mark() const { return _mark; }
    /** The frame shown now. */
    size_t frame() const { return _frame; }
    /**
     * The cues (kind 10) of the frames shown since the last call, in
     * order: the game tells whoever listens on the animation for each
     * value (0x406ef1, 0x4072e0).
     */
    std::vector<uint16_t> takeCues();
    /** The sounds (kind 9) of the frames shown since the last call, in order. */
    std::vector<ResourceRef> takeSounds();

    /** The layers shown now, from layer 0 up, each picture and point as the animation gives it. */
    std::vector<ShownLayer> shown() const;

private:
    // Shows frame `index`: its layers' changes.
    void enter(size_t index);
    // The frame after `index`: by its kind 11 if it has one, else the next.
    size_t following(size_t index) const;
    // Whether frame `index` ends the part playing.
    bool endsPart(size_t index) const;

    struct Layer {
        bool shown = false;
        ShownLayer layer;
    };
    const ScriptAnimation *_animation;
    std::vector<Layer> _layers;
    uint16_t _mark = 0;
    size_t _frame = 0;
    uint32_t _elapsed = 0; // in the frame shown, in milliseconds
    bool _released = false;
    bool _finished = true;
    std::vector<uint16_t> _cues;
    std::vector<ResourceRef> _sounds;
};

} // namespace reluva::scoobydoo
