// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "common/stream.h"
#include "common/types.h"
#include "video/frame_decoder.h"

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace reluva::mov {

/**
 * QuickTime movies (.mov, docs/common/video/mov.md): the first video
 * track, its frames decoded when there's a decoder for its codec, and the
 * first sound track, read whole.
 */
class Decoder {
public:
    /**
     * Reads the movie's tables, and its sound. False if it isn't a movie
     * with a video track. One in a codec there's no decoder for loads
     * (videoCodec() says which) but doesn't decode. The decoder keeps the
     * stream, to read frames from.
     */
    bool load(std::unique_ptr<SeekableReadStream> stream);

    /** The picture's size in pixels. */
    ///@{
    int width() const { return _width; }
    int height() const { return _height; }
    ///@}
    /** The video's codec, as avi::fourcc gives it, e.g. fourcc("cvid"). */
    uint32_t videoCodec() const { return _codec; }
    /** Whether its frames decode here. */
    bool canDecode() const { return _decoder != nullptr; }
    /** How many frames there are, and the last decoded (-1 before the first). */
    ///@{
    int frameCount() const { return int(_frames.size()); }
    int currentFrame() const { return _current; }
    ///@}
    /** When a frame is shown, in seconds; the last one's end for frameCount(). */
    double frameStart(int index) const;
    /** Whether the last frame has been decoded. */
    bool endOfVideo() const { return _current + 1 >= frameCount(); }

    /**
     * Decodes the next frame; false at the end, if it can't decode, or if
     * the frame can't be read. A frame that's damaged leaves what it
     * couldn't draw as it was.
     */
    bool decodeNextFrame();
    /** A frame's bytes as stored; false if it can't be read. */
    bool readFrame(int index, std::vector<uint8_t> &out);
    /** The picture so far (RGBA32, opaque); empty unless canDecode(). */
    const Surface &surface() const;
    /** The soundtrack; empty when there's none, or in a format that isn't read. */
    const audio::Sound &sound() const { return _sound; }

private:
    using Bytes = std::span<const uint8_t>;
    struct Sample {
        int64_t offset;
        uint32_t size;
        double start;
    };
    // A run of a track's samples in the file.
    struct Chunk {
        int64_t offset;
        uint32_t samples;
    };
    static std::vector<Chunk> readChunks(Bytes table);
    void readVideo(Bytes table, Bytes description, double timeScale);
    void readSound(Bytes table, Bytes description);

    std::unique_ptr<SeekableReadStream> _stream;
    std::unique_ptr<video::FrameDecoder> _decoder;
    int _width = 0;
    int _height = 0;
    uint32_t _codec = 0;
    std::vector<Sample> _frames;
    double _end = 0; // seconds
    audio::Sound _sound;
    int _current = -1;
};

} // namespace reluva::mov
