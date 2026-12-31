// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/stream.h"
#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

namespace reluva::audio {

/**
 * LucasArts' iMUSE music (.imu; docs/common/audio/imuse.md): 16-bit
 * samples with a map of its regions and of the jumps that loop it, packed
 * in blocks (MCMP). A block is unpacked when it's read.
 */
class ImuseMusic {
public:
    /** A part of it, in frames. */
    struct Region {
        size_t start = 0;
        size_t length = 0;
    };
    /** Where it goes back, or on, instead of playing through. */
    struct Jump {
        size_t at = 0; ///< In frames, as is `to`.
        size_t to = 0;
        uint32_t hook = 0;       ///< Taken when the player's is the same (ImuseStream::setHook).
        uint32_t fadeMillis = 0; ///< What came after `at` goes on for this long, fading.
    };

    /** Reads its map and where its blocks are; they aren't unpacked yet. */
    Error load(std::vector<uint8_t> data);

    int rate() const { return _rate; }
    int channels() const { return _channels; }
    size_t frames() const { return _frames; }
    const std::vector<Region> &regions() const { return _regions; }
    const std::vector<Jump> &jumps() const { return _jumps; }

    /** One of its blocks unpacked, as samples; fails if it's damaged. */
    Error block(size_t index, std::vector<int16_t> &out) const;
    size_t blockCount() const { return _blocks.size(); }
    /** The block a frame is in, and the block's first frame. */
    size_t blockOf(size_t frame, size_t &first) const;

private:
    struct Block {
        size_t firstFrame = 0;
        size_t frames = 0;
        size_t offset = 0;
        size_t size = 0;
        bool packed = false; // as VIMA; else as it is
    };

    Error readMap(const uint8_t *map, size_t size);

    std::vector<uint8_t> _data;
    std::vector<Block> _blocks;
    int _rate = 0;
    int _channels = 0;
    size_t _frames = 0;
    size_t _dataStart = 0; // where the map counts its samples from, in bytes
    std::vector<Region> _regions;
    std::vector<Jump> _jumps;
};

/** Plays iMUSE music with its jumps: for ever, when it loops, until told to go on. */
class ImuseStream : public Stream {
public:
    /** What setHook takes to pass a loop's jump by, once. */
    static constexpr uint32_t kPlayOn = 0x80;

    explicit ImuseStream(std::shared_ptr<const ImuseMusic> music) : _music(std::move(music)) {}

    /**
     * Which jump is taken next: those with this number, or any with 0
     * unless it's kPlayOn. It's 0 again once it has had its way.
     */
    void setHook(uint32_t hook);
    /** The frame that plays next. */
    size_t position() const;
    /** Goes on from another frame at once, without a fade. */
    void moveTo(size_t frame);

    int read(int16_t *out, int samples) override;
    bool stereo() const override { return _music->channels() == 2; }
    int rate() const override { return _music->rate(); }
    bool ended() const override;

private:
    /** Reads the music from a place on, keeping the block it's in unpacked. */
    struct Reader {
        size_t frame = 0;
        size_t block = SIZE_MAX;
        size_t firstFrame = 0;
        std::vector<int16_t> samples;

        /** The sample of a channel at `frame`; 0 past the end, or if it's damaged. */
        int16_t at(const ImuseMusic &music, int channel);
    };

    /** Takes the jump there is at the frame reached, if any. */
    void jump();

    std::shared_ptr<const ImuseMusic> _music;
    mutable std::mutex _mutex;
    Reader _reader;
    Reader _fading; // what's left behind by a jump, for _fadeLeft of _fadeLength frames more
    size_t _fadeLength = 0;
    size_t _fadeLeft = 0;
    uint32_t _hook = 0;
};

} // namespace reluva::audio
