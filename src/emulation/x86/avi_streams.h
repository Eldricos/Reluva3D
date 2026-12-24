// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reluva::x86 {

/** One stream of an AVI file, or a wave file's only one, as AVIFile's functions count its samples. */
struct AviStream {
    /** A chunk of its data in the file. */
    struct Chunk {
        size_t at = 0;
        uint32_t size = 0;
        bool key = false; // decoded without those before it
    };

    std::shared_ptr<const std::vector<uint8_t>> file;
    uint32_t type = 0; // "vids", "auds", "mids" or "txts"
    uint32_t handler = 0;
    uint32_t flags = 0;
    uint16_t priority = 0;
    uint16_t language = 0;
    uint32_t initialFrames = 0;
    uint32_t scale = 0; // `rate` samples take `scale` seconds
    uint32_t rate = 0;
    int32_t start = 0; // the first sample's number
    uint32_t suggestedBuffer = 0;
    uint32_t quality = 0;
    uint32_t sampleSize = 0; // 0: each chunk is a sample
    std::array<int32_t, 4> frame{};
    std::string name;
    std::vector<uint8_t> format;
    std::map<uint32_t, std::vector<uint8_t>> extra; // its header's other chunks, by code
    std::vector<Chunk> chunks;

    /** How many samples it has. */
    int32_t length() const;
    /** A sample at a time in milliseconds, and back: the first that gives the sample again. */
    ///@{
    int32_t sampleAt(int32_t ms) const;
    int32_t timeOf(int32_t sample) const;
    ///@}
    /**
     * Its data from a sample on: at most `samples` of them, or, below 0, as
     * many as are together in the file. Where each chunk is a sample, one.
     * @param took how many it is
     */
    std::vector<uint8_t> read(int32_t from, int32_t samples, int32_t &took) const;
};

/** An AVI or wave file, taken apart. */
struct AviContents {
    uint32_t microsPerFrame = 0;
    uint32_t maxBytesPerSecond = 0;
    uint32_t flags = 0;
    uint32_t suggestedBuffer = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<std::shared_ptr<const AviStream>> streams;
    std::map<uint32_t, std::vector<uint8_t>> extra; // chunks of the file's own, by code

    /** Reads one; false if it isn't one. A file cut short has what's there. */
    bool read(std::vector<uint8_t> bytes);
};

} // namespace reluva::x86
