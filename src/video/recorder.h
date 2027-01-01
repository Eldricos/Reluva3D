// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "image/image.h"
#include "video/avi_writer.h"

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace reluva::avi {

/**
 * Records a game's picture and sound to AVI files while it plays
 * (docs/common/video/recording.md). Frames and sound are handed over from
 * the threads that have them and coded and written on the recorder's
 * own, so the game waits for neither. A picture of another size, or a
 * file grown past Options::partBytes, starts the next file.
 */
class Recorder {
public:
    struct Options {
        std::filesystem::path directory;
        /** Files are `stem`.avi, then `stem`-2.avi and on. */
        std::string stem;
        Writer::Codec codec = Writer::Codec::kMjpeg;
        int quality = 85; ///< a JPEG's, 1-100
        uint32_t fps = 30;
        int audioRate = 44100;
        int audioChannels = 2;
        uint64_t partBytes = uint64_t(1) << 30;
        /** Frames waiting to be coded past which the next is dropped. */
        size_t queuedFrames = 8;
    };
    /** What a recording made, once stopped. */
    struct Result {
        std::vector<std::filesystem::path> files;
        uint32_t frames = 0;  ///< with the repeats
        uint32_t dropped = 0; ///< frames the recorder couldn't keep up with
        std::string error;    ///< empty if it all went
    };

    Recorder() = default;
    Recorder(const Recorder &) = delete;
    Recorder &operator=(const Recorder &) = delete;
    ~Recorder();

    /** Starts a recording; nothing's written until the first frame. */
    Error start(const Options &options);
    /** Whether one is going. Any thread. */
    bool recording() const;
    /** Whether a picture at `timeUs` would be kept, so one needn't be read for nothing. */
    bool wants(uint64_t timeUs) const;
    /**
     * A picture shown `timeUs` microseconds into the recording, by its
     * clock. It's this frame's picture from its time until the next one's;
     * more pictures than frames keep the first in each frame's time.
     */
    void frame(image::Image picture, uint64_t timeUs);
    /**
     * Sound as the player hears it: `frames` frames of `channels`
     * interleaved samples, at Options::audioRate. Channels past the
     * recording's are left out; a mono one is heard in both. Any thread.
     */
    void sound(const int16_t *samples, size_t frames, int channels);
    /** Writes what's waiting, finishes the files, and says what was made. */
    Result stop();

private:
    struct Item {
        bool isVideo = false;
        image::Image picture;
        uint32_t index = 0; // the frame it's shown at
        std::vector<int16_t> samples;
    };

    void run();
    void write(Item &item);
    Error openPart(int width, int height);
    void closePart();

    mutable std::mutex _mutex;
    std::condition_variable _wake;
    std::deque<Item> _queue;
    size_t _queuedVideo = 0;
    bool _running = false;
    bool _stopping = false;
    std::thread _thread;
    Options _options;
    Result _result;
    int64_t _nextIndex = 0;     // under _mutex: the first frame not yet given a picture
    int64_t _droppedIndex = -1; // under _mutex: the last frame counted as dropped

    // The recorder's thread's.
    Writer _writer;
    int _part = 0;
    uint32_t _firstIndex = 0; // the first picture's frame, where the sound starts
    uint32_t _partFrom = 0;   // the first frame in this file
    uint32_t _written = 0;    // frames written, all files
    uint64_t _soundFrames = 0;
    std::filesystem::path _partPath;
    std::vector<int16_t> _pending; // sound before the first picture
};

} // namespace reluva::avi
