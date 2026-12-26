// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/stream.h"
#include "engines/zero/battle/engagement.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::zero {

/** A battle over a network goes on by beats, each in so many equal steps. */
///@{
constexpr float kBeat = 1.0f / 30; // seconds
constexpr int kBeatSteps = 2;
///@}
/** The most people in one, as the game allows. */
constexpr size_t kMostPeople = 32;

/**
 * What a person does in a beat, as it's sent. All machines work from these
 * numbers, the sender's own too: what's rounded is rounded for everybody.
 */
struct Moves {
    int8_t forward = 0; ///< In kWays parts, as strafe is.
    int8_t strafe = 0;
    int16_t turn = 0; ///< All the beat's, in kTurns parts of a radian, as look is.
    int16_t look = 0;
    uint16_t buttons = 0; ///< The bits are in beats.cpp.
    int8_t change = 0;    ///< Each of these -1, 0 or 1, and for its beat only, as turns are.
    int8_t changeOther = 0;
    int8_t changeSeat = 0;
    uint8_t team = 1;
    uint8_t unit = 0;
    uint8_t post = kNoPost;

    static constexpr int kWays = 7;
    static constexpr int kTurns = 8192;
    static constexpr uint8_t kNoPost = 255;

    bool operator==(const Moves &) const = default;

    /** From orders whose turns are a whole beat's. */
    static Moves of(const Orders &orders);
    /** The orders for one of a beat's steps, the first being 0. */
    Orders ordersFor(int step) const;
    /** The same for a part of a beat that goes on: `share` of the turns, with what's done but once. */
    Orders ordersFor(float share, bool first) const;
    /** These in the beat after, if nothing comes from the sender: what's held stays held. */
    Moves held() const;
    /** One's own and the next's in one beat. */
    Moves with(const Moves &next) const;
    /** Writes what's different from after `before`, and reads it. @return Whether it was there whole. */
    ///@{
    void write(MemoryWriteStream &out, const Moves &before) const;
    bool read(ReadStream &in, const Moves &before);
    ///@}
};

/** One beat of a battle: who came and went, and what everybody does. */
struct Beat {
    /** Somebody who comes, or goes (without a name). */
    struct Change {
        uint8_t seat = 0;
        bool comes = false;
        uint8_t team = 1;
        std::string name; ///< UTF-8.
    };
    std::vector<Change> changes;
    bool isStill = false; ///< No time passes: more people are waited for.
    std::array<Moves, kMostPeople> moves;
};

/** Turns beats into bytes, each by what's different from the one before, and back. */
class BeatCoder {
public:
    std::vector<uint8_t> write(const Beat &beat);
    /** @return Whether it was a whole beat. */
    bool read(const std::vector<uint8_t> &data, Beat &beat);

private:
    std::array<Moves, kMostPeople> _last;
};

} // namespace reluva::zero
