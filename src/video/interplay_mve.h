// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/stream.h"
#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace reluva::mve {

/**
 * Interplay's movies (`.mve`), 8-bit with a palette and 16-bit PCM or
 * delta-coded sound (docs/common/video/interplay-mve.md). The later films
 * of 15-bit colour aren't read.
 */
class Decoder {
public:
    /**
     * Reads up to the first picture, for the size, the time a frame takes
     * and the sound's kind; the decoder keeps the stream. Fails if it isn't
     * an MVE film or its colours aren't 8-bit.
     */
    Error open(std::unique_ptr<SeekableReadStream> stream);

    /** The picture's size in pixels. */
    ///@{
    int width() const { return _width; }
    int height() const { return _height; }
    ///@}
    /** Time per frame in microseconds. */
    uint32_t frameMicros() const { return _frameMicros; }
    /** How many pictures have been shown so far. */
    int framesDecoded() const { return _frames; }
    /** Whether the last has been: a film's length isn't written in it. */
    bool endOfVideo() const { return _ended; }

    /**
     * Decodes up to the next picture shown, with the sound on the way.
     * At the film's end, endOfVideo() turns true and the picture stays.
     */
    Error decodeNextFrame();
    /** The picture shown, a palette index a pixel, `width()` by `height()`; empty before the first. */
    const std::vector<uint8_t> &picture() const { return _shown; }
    /** The colours it is shown in: 256 of red, green and blue, 0 to 255. */
    const uint8_t *palette() const { return _palette; }
    /** The picture shown, as RGBA8888. */
    void toSurface(Surface &out) const;

    /** Whether there's sound, and its form. */
    ///@{
    bool hasAudio() const { return _audioRate > 0; }
    int audioRate() const { return _audioRate; }
    bool audioStereo() const { return _audioStereo; }
    ///@}
    /** Takes the 16-bit samples decoded so far (interleaved if stereo). */
    std::vector<int16_t> takeAudio();

private:
    Error runOp(int type, int version, const uint8_t *data, size_t size);
    Error setVideoBuffers(const uint8_t *data, size_t size, int version);
    Error setAudio(const uint8_t *data, size_t size, int version);
    Error addAudio(const uint8_t *data, size_t size, bool silence);
    Error decodePicture(const uint8_t *data, size_t size);
    void setColors(const uint8_t *data, size_t size);
    void setPackedColors(const uint8_t *data, size_t size);
    bool readChunk();

    std::unique_ptr<SeekableReadStream> _stream;
    std::vector<uint8_t> _chunk; // being run
    size_t _at = 0;              // the next instruction in it
    bool _ended = false;
    int _frames = 0;
    uint32_t _frameMicros = 0;
    int _width = 0;
    int _height = 0;
    std::vector<uint8_t> _current; // decoded into, over the picture before last
    std::vector<uint8_t> _last;
    std::vector<uint8_t> _codings; // the next picture's, 4 bits a block
    std::vector<uint8_t> _shown;
    uint8_t _palette[768] = {};
    int _audioRate = 0;
    bool _audioStereo = false;
    bool _audioPacked = false;
    bool _audioBytes = false; // 8-bit samples
    std::vector<int16_t> _audio;
};

/** Whether `data` starts as an MVE film: its first 20 bytes. */
bool isMve(const uint8_t *data, size_t size);

} // namespace reluva::mve
