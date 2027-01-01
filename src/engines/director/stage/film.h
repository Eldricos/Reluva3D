// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/types.h"
#include "video/avi.h"

#include <cstdint>
#include <filesystem>

namespace reluva::director {

/** A digital video member's film, playing. Times are in milliseconds, of the caller's clock. */
class Film {
public:
    ~Film() { stop(); }
    Film() = default;
    Film(const Film &) = delete;
    Film &operator=(const Film &) = delete;

    /** Opens the file and begins it. Without `mixer` it's silent. */
    Error start(const std::filesystem::path &file, audio::Mixer *mixer, uint64_t now);
    /** Goes on to the frame of the time. True if that is another picture. */
    bool goOn(uint64_t now);
    /** Stops its sound. */
    void stop();

    /** The picture, which stays the last one at the end. */
    const Surface &picture() const { return _decoder.surface(); }
    bool ended(uint64_t now) const { return now >= _ends; }

private:
    avi::Decoder _decoder;
    audio::Mixer *_mixer = nullptr;
    audio::SoundHandle _sound = audio::kNoSound;
    uint64_t _began = 0;
    uint64_t _ends = 0;
};

} // namespace reluva::director
