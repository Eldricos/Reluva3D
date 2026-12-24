// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "common/types.h"
#include "video/quicktime.h"

#include <filesystem>
#include <memory>
#include <vector>

namespace reluva::ishell {

/** A movie or a sound file an element plays: its length, its sound whole, and its picture at any time. */
class Clip {
public:
    /** Opens a QuickTime movie or an AIFF sound. */
    Error open(const std::filesystem::path &file);
    /** Its length in milliseconds. */
    double duration() const { return _duration; }
    /** Its picture's size; 0 without one. */
    ///@{
    int width() const { return _width; }
    int height() const { return _height; }
    ///@}
    /** Its sound, decoded; null without one. */
    std::shared_ptr<const audio::Sound> sound() const { return _sound; }
    /** Which of its frames is shown at a time in milliseconds; -1 for none. */
    int frameAt(double ms) const;
    /** A frame's picture (RGBA32), decoded if it isn't the last asked for; null for one that can't be. */
    const Surface *picture(int frame);

private:
    quicktime::Movie _movie;
    const quicktime::Track *_video = nullptr;
    std::unique_ptr<quicktime::PictureDecoder> _decoder;
    int _decoded = -1;
    int _decoderDescription = -1;
    double _duration = 0;
    int _width = 0;
    int _height = 0;
    std::shared_ptr<const audio::Sound> _sound;
};

} // namespace reluva::ishell
