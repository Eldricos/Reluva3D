// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "video/avi.h"
#include "video/frame_decoder.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace reluva::x86 {

class Win32Process;

/** A file of the program's, by the name it gives, read whole; false if it isn't there. */
bool readProgramFile(const Win32Process &process, const std::string &name, std::vector<uint8_t> &out);

/** An AVI movie shown in the program's windows (MciWnd, Mci, DirectShow): its pictures, by number, and its sound. */
class AviMovie {
public:
    /**
     * Reads the file; false if it isn't a movie in a codec decoded here
     * (video/frame_decoder.h).
     * @param mp3 Whether sound in MP3 is heard: a machine without the
     *     decoder has the film silent.
     */
    bool open(std::vector<uint8_t> file, bool mp3 = false);

    /** Its size, frames, and milliseconds a frame. */
    ///@{
    int width() const { return _file->width(); }
    int height() const { return _file->height(); }
    int frames() const { return _file->frameCount(); }
    double frameMs() const { return _file->frameMicros() / 1000.0; }
    ///@}
    /** Its soundtrack; null when it has none. */
    std::shared_ptr<const audio::Sound> sound() const { return _sound; }

    /** Makes a frame (the nearest there is) the one drawn; whether that changed it. */
    bool show(int frame);
    /** The frame shown; -1 before the first. */
    int shown() const { return _shown; }
    /** The frame shown, as RGBA. */
    const Surface &picture() const { return _decoder->surface(); }
    /** Draws the frame shown into a window: as it is, or stretched to left, top, width and height. */
    ///@{
    void draw(Win32Process &process, uint32_t window) const { draw(process, window, {0, 0, width(), height()}); }
    void draw(Win32Process &process, uint32_t window, const std::array<int, 4> &to) const;
    ///@}

private:
    std::unique_ptr<avi::Decoder> _file;
    std::unique_ptr<video::FrameDecoder> _decoder;
    std::shared_ptr<audio::Sound> _sound;
    int _shown = -1;
};

} // namespace reluva::x86
