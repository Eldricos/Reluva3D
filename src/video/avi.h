// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/stream.h"
#include "common/types.h"
#include "video/frame_decoder.h"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace reluva::avi {

/** A four-character code as AVI files store it ("cvid" is fourcc("cvid")). */
constexpr uint32_t fourcc(const char (&s)[5]) {
    return uint32_t(uint8_t(s[0])) | uint32_t(uint8_t(s[1])) << 8 | uint32_t(uint8_t(s[2])) << 16 |
           uint32_t(uint8_t(s[3])) << 24;
}

/**
 * Video for Windows files (.avi, docs/common/video/avi.md): the first video
 * stream, its frames decoded when there's a decoder for its codec
 * (frame_decoder.h), and the first audio stream, read whole.
 */
class Decoder {
public:
    /**
     * Reads the file's headers and where each frame is; the sound is read
     * here too. False if it isn't an AVI with a video stream. A video in
     * another codec loads (videoCodec() says which) but doesn't decode.
     * The decoder keeps the stream, to read frames from.
     */
    bool load(std::unique_ptr<SeekableReadStream> stream);
    /** Whether load() succeeded. */
    bool isLoaded() const { return _stream != nullptr; }

    /** The picture's size in pixels. */
    ///@{
    int width() const { return _width; }
    int height() const { return _height; }
    ///@}
    /** The video stream's codec (its strh handler), e.g. fourcc("cvid"). */
    uint32_t videoCodec() const { return _videoCodec; }
    /** All its stream says of its frames, for a decoder made apart (video::makeWindowsDecoder). */
    video::FrameFormat frameFormat() const;
    /** The palette from a frame on, if the file changes it there. */
    std::optional<video::MoviePalette> newPalette(int frame) const;
    /** Whether its frames decode here. */
    bool canDecode() const { return _decoder != nullptr; }
    /** How many frames there are, and the last decoded (-1 before the first). */
    ///@{
    int frameCount() const { return int(_frames.size()); }
    int currentFrame() const { return _current; }
    ///@}
    /** Time per frame in microseconds (avih's; 1/24 s when it has none). */
    uint32_t frameMicros() const { return _frameMicros; }
    /** Whether the last frame has been decoded. */
    bool endOfVideo() const { return _current + 1 >= frameCount(); }

    /**
     * Decodes the next frame; false at the end, if it can't decode, or if
     * the frame can't be read. A frame that's damaged leaves what it
     * couldn't draw as it was.
     */
    bool decodeNextFrame();
    /** A frame's bytes as stored (for a codec not decoded here); false if it can't be read. */
    bool readFrame(int index, std::vector<uint8_t> &out);
    /** The picture so far (RGBA32, opaque); empty unless canDecode(). */
    const Surface &surface() const;

    /**
     * The soundtrack as PCM (little-endian when 16-bit, unsigned when
     * 8-bit, interleaved when stereo), and its rate, channels and bits a
     * sample; empty when there's none, or in a format that isn't read
     * (audio/wav.h). What was compressed is 16-bit.
     */
    ///@{
    bool hasAudio() const { return !_audio.empty(); }
    const std::vector<uint8_t> &audio() const { return _audio; }
    int audioRate() const { return _audioRate; }
    int audioChannels() const { return _audioChannels; }
    int audioBits() const { return _audioBits; }
    ///@}
    /** The sound stream's format tag as stored (a WAV tag, audio/wav.h); 0 with none. */
    int audioTag() const;

private:
    struct Chunk {
        uint32_t offset;
        uint32_t size;
    };
    // The colours from one entry on, from a frame on.
    struct PaletteChange {
        int frame;
        int first;
        std::vector<uint32_t> colors;
    };
    bool readList(uint32_t end, int depth);
    void readVideoFormat(uint32_t start, uint32_t size);
    void readPaletteChange(uint32_t size);
    void decodeAudio();

    std::unique_ptr<SeekableReadStream> _stream;
    std::unique_ptr<video::FrameDecoder> _decoder;
    int _width = 0;
    int _height = 0;
    uint32_t _frameMicros = 41666;
    uint32_t _videoCodec = 0;
    uint32_t _compression = 0; // strf's biCompression
    int _bits = 0;             // strf's biBitCount
    bool _topDown = false;
    video::MoviePalette _palette{};             // the first
    std::vector<PaletteChange> _paletteChanges; // in order
    std::array<uint32_t, 3> _masks{};           // of an uncompressed picture with its own (BI_BITFIELDS)
    int _streams = 0;
    int _videoStream = -1;
    int _audioStream = -1;
    std::vector<uint8_t> _audioFormat; // its strf
    int _audioRate = 0;
    int _audioChannels = 0;
    int _audioBits = 0;
    std::vector<Chunk> _frames;
    std::vector<uint8_t> _audio;
    int _current = -1;
};

} // namespace reluva::avi
