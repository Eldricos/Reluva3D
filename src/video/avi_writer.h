// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "image/image.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <vector>

namespace reluva::avi {

/**
 * Writes a Video for Windows file (docs/common/video/recording.md): one
 * video stream of uncompressed or Motion JPEG frames at a fixed rate, and
 * one of 16-bit PCM sound, interleaved as they come, with an idx1 index.
 * An AVI 1.0 file, whose 32-bit sizes the caller keeps it well inside.
 */
class Writer {
public:
    enum class Codec {
        kUncompressed, ///< 24-bit DIB, bottom row first
        kMjpeg,        ///< each frame a baseline JPEG ("MJPG")
    };
    struct Format {
        int width = 0;
        int height = 0;
        uint32_t fps = 30;
        Codec codec = Codec::kMjpeg;
        int audioRate = 44100;
        int audioChannels = 2; ///< 0: no sound stream
    };

    ~Writer();

    /** Creates `path`, its headers to be finished by close(). */
    Error open(const std::filesystem::path &path, const Format &format);
    /** Whether a file is open. */
    bool isOpen() const { return _out.is_open(); }
    const Format &format() const { return _format; }

    /**
     * The next frame, already coded (frameData); an empty one shows the
     * frame before for another frame's time.
     */
    Error video(const std::vector<uint8_t> &data);
    /** Sound frames of format().audioChannels interleaved samples. */
    Error audio(const int16_t *samples, size_t frames);
    /** Writes the index, finishes the headers and closes the file. */
    Error close();

    /** The file's size so far, bytes. */
    uint64_t size() const { return _size; }
    /** Video frames written, the empty ones too. */
    uint32_t frames() const { return _frames; }
    /** Sound frames written. */
    uint64_t audioFrames() const { return _audioFrames; }

    /** A picture as the format's codec stores it: a DIB's rows or a JPEG. */
    static std::vector<uint8_t> frameData(const image::Image &picture, Codec codec, int quality = 85);

private:
    struct Entry {
        uint32_t id;
        uint32_t flags;
        uint32_t offset;
        uint32_t size;
    };

    Error chunk(uint32_t id, const uint8_t *data, size_t size, bool keyframe);
    void put32(uint32_t value);
    void put16(uint16_t value);
    void patch32(uint64_t at, uint32_t value);

    std::ofstream _out;
    std::filesystem::path _path;
    Format _format;
    std::vector<Entry> _index;
    uint64_t _size = 0;
    uint64_t _moviAt = 0; // where the movi list's "movi" is, which idx1 counts from
    uint64_t _riffSizeAt = 0;
    uint64_t _moviSizeAt = 0;
    uint64_t _totalFramesAt = 0;
    uint64_t _videoLengthAt = 0;
    uint64_t _audioLengthAt = 0;
    uint64_t _videoBufferAt = 0;
    uint32_t _frames = 0;
    uint64_t _audioFrames = 0;
    uint32_t _largest = 0;
    bool _failed = false;
};

} // namespace reluva::avi
