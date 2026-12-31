// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/inflate.h"
#include "common/types.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::sanm {

/**
 * Decodes the pictures of LucasArts' later SMUSH video, Bl16
 * (docs/common/video/sanm.md): 16-bit colour (RGB565), each made from the
 * two before it.
 */
class Bl16 {
public:
    /** `width` and `height` are the pictures', whole blocks of 8 wide. */
    void create(int width, int height);
    /**
     * Decodes a picture, header and all.
     * @return An error if it's damaged; its pixels so far stay.
     */
    Error decode(std::span<const uint8_t> data);
    /** The last one decoded: width * height colours. */
    std::span<const uint16_t> pixels() const { return {_shown.data(), size_t(_width) * size_t(_height)}; }

private:
    struct Blocks;

    int _width = 0;
    int _height = 0;
    // Whole blocks high. The one before the last is _before.
    std::vector<uint16_t> _current;
    std::vector<uint16_t> _last;
    std::vector<uint16_t> _before;
    std::vector<uint16_t> _shown;
    int _sequence = -1;
};

/**
 * LucasArts' later SMUSH video (.san, or packed as .znm;
 * docs/common/video/sanm.md): Bl16 pictures and VIMA sound. It's unpacked
 * and read frame by frame, so forward only.
 */
class Decoder {
public:
    /** Reads the header, unpacking the file if it's a gzip one. */
    Error load(std::vector<uint8_t> data);

    int width() const { return _width; }
    int height() const { return _height; }
    int frameCount() const { return _frameCount; }
    /** The frame last decoded; -1 before the first. */
    int currentFrame() const { return _frame; }
    uint32_t frameMicros() const { return _frameMicros; }
    bool endOfVideo() const { return _frame + 1 >= _frameCount; }

    /**
     * Decodes the next frame. After an error the picture may be damaged,
     * and the next frame can still be tried until endOfVideo().
     */
    Error decodeNextFrame();
    /** The picture, kRGBA32. */
    const Surface &surface() const { return _surface; }

    bool hasAudio() const { return _audioRate > 0; }
    int audioRate() const { return _audioRate; }
    bool audioStereo() const { return _audioStereo; }
    /** The sound decoded since the last call; it runs ahead of the picture. */
    std::vector<int16_t> takeAudio();

    /** What the file says of itself (its ANNO), if anything. */
    const std::string &annotation() const { return _annotation; }

private:
    Error read(size_t count, std::vector<uint8_t> &out);
    Error readChunk(uint32_t &tag, std::vector<uint8_t> &data);
    Error readHeader(const std::vector<uint8_t> &data);
    Error decodeAudio(std::span<const uint8_t> data);

    std::vector<uint8_t> _data; // of a file that isn't packed, read to _pos
    size_t _pos = 0;
    GzipReader _gzip;
    bool _packed = false;
    std::vector<uint8_t> _next; // the first frame, met while reading the header

    int _width = 0;
    int _height = 0;
    int _frameCount = 0;
    int _frame = -1;
    uint32_t _frameMicros = 0;
    int _audioRate = 0;
    bool _audioStereo = false;
    std::string _annotation;
    Bl16 _pictures;
    Surface _surface;
    std::vector<int16_t> _audio;
};

} // namespace reluva::sanm
