// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace reluva::fourxm {

/**
 * Decodes an intra frame (`ifrm`'s data after its track number) into
 * `out`, `width` x `height` pixels of RGB 5-6-5 (both multiples of 16).
 * Fails if the data is cut short.
 */
Error decodeIntraFrame(const uint8_t *data, size_t size, int width, int height, uint16_t *out);

/**
 * Dequantises and inverse-transforms one 8x8 block of an intra frame, in
 * place, as the game rounds it: coefficients in row order in, samples
 * around 0 out (luma before its +128).
 */
void inverseTransform(int32_t *block);

/**
 * Decodes a predicted frame (`pfrm`'s data after its track number, or a
 * `cfrm`'s once whole) from `previous` into `out`; `out` must hold the frame
 * before `previous`, as the frame's skipped blocks keep what is there.
 * `width` and `height` are multiples of 8. Fails if the data is cut short.
 */
Error decodePredictedFrame(const uint8_t *data, size_t size, int width, int height, const uint16_t *previous,
                           uint16_t *out);

/**
 * Decodes a sound chunk (`snd_`'s data after its track number and decoded
 * size) of 4X's ADPCM into `count` 16-bit samples per channel, interleaved
 * if `stereo`. Fails if the data is cut short.
 */
Error decodeAdpcm(const uint8_t *data, size_t size, int count, bool stereo, std::vector<int16_t> &out);

/**
 * 4X Technologies' movies (`.4xm`, a RIFF `4XMV` file), as used by The
 * Mystery of the Mummy (docs/common/video/fourxm.md).
 *
 * The picture is 16-bit, RGB 5-6-5, kept as the game's own decoder makes it;
 * the sound is 16-bit PCM or 4X's ADPCM.
 */
class Decoder {
public:
    /**
     * Reads the header and finds the frames. Fails if it isn't a 4XMV file or has no video track.
     * @param soundTrack which of the sound tracks is heard, counted in the header's order; with
     *     fewer, none is
     */
    Error open(std::vector<uint8_t> file, int soundTrack = 0);

    /** The picture's size in pixels. */
    ///@{
    int width() const { return _width; }
    int height() const { return _height; }
    ///@}
    /** Frames a second, from the header. */
    float frameRate() const { return _frameRate; }
    /** How many frames there are, and how many have been decoded. */
    ///@{
    int frameCount() const { return static_cast<int>(_frames.size()); }
    int framesDecoded() const { return _next; }
    ///@}
    /** Whether every frame has been decoded. */
    bool endOfVideo() const { return _next >= frameCount(); }

    /**
     * Decodes the next frame's picture and sound. A frame whose picture is
     * still on its way (in `cfrm` pieces) keeps the last one.
     */
    Error decodeNextFrame();
    /** The picture shown, RGB 5-6-5, `width()` x `height()`. */
    const std::vector<uint16_t> &picture() const { return _shown; }
    /** The picture shown, as RGBA8888. */
    void toSurface(Surface &out) const;

    /** Whether there's sound, and its form. */
    ///@{
    bool hasAudio() const { return _audioType >= 0; }
    int audioRate() const { return _audioRate; }
    bool audioStereo() const { return _audioChannels == 2; }
    ///@}
    /** Takes the 16-bit samples decoded so far (interleaved if stereo). */
    std::vector<int16_t> takeAudio();

private:
    struct Chunk {
        uint32_t tag;
        size_t at;
        size_t size;
    };

    Error decodeSound(const uint8_t *data, size_t size);

    std::vector<uint8_t> _file;
    int _width = 0;
    int _height = 0;
    float _frameRate = 15.0f;
    int _audioType = -1;
    int _audioChannels = 0;
    int _audioRate = 0;
    int _audioBits = 0;
    uint32_t _audioTrack = 0; // the number its `snd_` chunks start with
    std::vector<std::vector<Chunk>> _frames;
    int _next = 0;
    std::vector<uint16_t> _shown;
    std::vector<uint16_t> _other;
    // cfrm pieces, by the frame they are for.
    std::map<uint32_t, std::vector<uint8_t>> _pieces;
    std::vector<int16_t> _audio;
};

} // namespace reluva::fourxm
