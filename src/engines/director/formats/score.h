// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <vector>

namespace reluva::director {

/** A member as a score or a script names it: its cast's number, and its own there. Member 0 is none. */
struct MemberRef {
    int cast = 0;
    int member = 0;
};

/** How a sprite is drawn over what is behind it. */
enum Ink : uint8_t {
    kInkCopy = 0,
    kInkMatte = 8,
    kInkBlend = 32,
    kInkBackgroundTransparent = 36,
};

/** What a channel holds in a frame. */
struct Sprite {
    MemberRef what;
    uint8_t kind = 0; ///< 16 in every one read
    uint8_t ink = 0;  ///< an Ink
    /** By their numbers in the movie's palette. */
    ///@{
    uint8_t foreground = 0;
    uint8_t background = 0;
    ///@}
    /** Where its member's registration point goes, and the size it was made with. */
    ///@{
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    ///@}
    bool stretched = false; ///< a picture has the size here; otherwise its own
    uint8_t blend = 0;      ///< from 0, solid, to 255, clear, for a sprite that blends()
    bool mixed = false;     ///< its ink is mixed with what is behind it, by `blend`
    uint32_t attached = 0;  ///< its Span, by number; 0 for none

    bool empty() const { return what.member == 0; }
    /** Whether what is behind it shows through. */
    bool blends() const { return mixed || ink == kInkBlend; }
};

/** What a frame waits for before the next one. */
struct Wait {
    enum class For { kNothing, kSeconds, kClick, kCuePoint };
    For what = For::kNothing;
    int seconds = 0;
    /** Whose cue point: a sprite channel, or -1 or -2 for sound channel 1 or 2. */
    int channel = 0;
    /** Its number, or kNextCue or kEndCue. */
    int cue = 0;
};
constexpr int kNextCue = -1;
constexpr int kEndCue = -2;
/** What it waits for, in words; empty for nothing. */
std::string describe(const Wait &wait);

/** One frame. */
struct Frame {
    MemberRef script;
    uint32_t scriptAttached = 0; ///< as a Sprite's
    int tempo = 0;               ///< frames a second; 0 to go on as before
    Wait wait;
    MemberRef transition;
    MemberRef sounds[2];         ///< sound channel 1's first, which the file has second
    MemberRef palette;           ///< cast -1 and, one lower than a bitmap has it, one of Director's own
    std::vector<Sprite> sprites; ///< the first channel's first
};

/** A script attached to a sprite or a frame. */
struct Behavior {
    MemberRef script;
    std::string settings; ///< a Lingo property list, as text; empty for none
};

/** The frames a sprite is there for without a break, and its behaviours. */
struct Span {
    int first = 0;
    int last = 0;
    int channel = 0; ///< with the six special ones counted, from 0
    std::vector<Behavior> behaviors;
};

/** A name given to a frame. */
struct Label {
    int frame = 0;
    std::string name;
};

/** What is in each channel in each frame: a movie's, or a film loop's (docs/engines/director/formats/score.md). */
class Score {
public:
    /** Reads a `VWSC` or a `SCVW`. */
    Error read(std::span<const uint8_t> data);

    /** The first is frame 1. */
    const std::vector<Frame> &frames() const { return _frames; }
    /** What a Sprite's `attached` names; null for 0. */
    const Span *span(uint32_t number) const;
    const std::map<uint32_t, Span> &spans() const { return _spans; }

    /** Puts one member in another's place wherever a channel has it, counted from 1. */
    void replace(int channel, MemberRef what, MemberRef with);

private:
    Error readFrames(std::span<const uint8_t> data);
    Error readSpans(const std::vector<std::span<const uint8_t>> &items);

    std::vector<Frame> _frames;
    std::map<uint32_t, Span> _spans;
};

/** A movie's labels, from its `VWLB`. */
Error readLabels(std::span<const uint8_t> data, std::vector<Label> &out);

/** The space a film loop's pictures take, from the member's own part, by the place they have on the stage. */
struct LoopArea {
    int left = 0;
    int top = 0;
    int width = 0;
    int height = 0;
};
Error readLoopArea(std::span<const uint8_t> details, LoopArea &out);

} // namespace reluva::director
