// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "video/mpeg1_video.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace reluva::mpeg1 {

/**
 * An MPEG-1 film (docs/common/video/mpeg1.md): a program stream of a video
 * and a sound stream, or a video stream alone. Its pictures, in the order
 * they're shown, are decoded as they're asked for.
 */
class Film {
public:
    /** Whether a file is one, by how it starts. */
    static bool matches(const std::vector<uint8_t> &file);

    /** Takes a file, whole. Fails if it has no picture that can be decoded, or is MPEG-2's. */
    Error open(std::vector<uint8_t> file);

    /** Its size, how many pictures it has, and each one's milliseconds. */
    ///@{
    int width() const { return _width; }
    int height() const { return _height; }
    int frames() const { return int(_shownOrder.size()); }
    double frameMs() const { return _frameMs; }
    ///@}
    /** Its first sound stream as it's coded, MPEG audio for audio::Mp3Stream; null if it has none. */
    std::shared_ptr<const std::vector<uint8_t>> sound() const { return _sound; }

    /**
     * Decodes a picture, by its place among those shown: quickest for the
     * next or a later one, from the last that needs no other otherwise.
     * @return False if it couldn't be, leaving planes() at another.
     */
    bool decode(int frame);
    /** The picture last decoded. */
    const Planes &planes() const { return _decoder.planes(); }

private:
    struct Picture {
        size_t at = 0; // in _video, after its start code
        size_t size = 0;
        size_t sequence = 0; // in _sequences
        PictureType type = kIntra;
    };

    Error separate(std::vector<uint8_t> file);
    Error list();
    bool decodeCoded(size_t coded);

    std::vector<uint8_t> _video;
    std::shared_ptr<const std::vector<uint8_t>> _sound;
    std::vector<Sequence> _sequences;
    std::vector<Picture> _pictures;  // in the order they're coded
    std::vector<size_t> _shownOrder; // those, in the order they're shown
    int _width = 0;
    int _height = 0;
    double _frameMs = 0;

    VideoDecoder _decoder;
    size_t _sequence = SIZE_MAX; // the decoder's
    // The last I or P picture it has, and the one before it.
    size_t _newer = SIZE_MAX;
    size_t _older = SIZE_MAX;
};

} // namespace reluva::mpeg1
