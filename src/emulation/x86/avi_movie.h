// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "video/avi.h"
#include "video/indeo5.h"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::x86 {

class Win32Process;

/** A file of the program's, by the name it gives, read whole; false if it isn't there. */
bool readProgramFile(const Win32Process &process, const std::string &name, std::vector<uint8_t> &out);

/** An AVI movie shown in the program's windows (MciWnd, Mci, DirectShow): its pictures, by number, and its sound. */
class AviMovie {
public:
    /** Reads the file; false if it isn't a movie in a codec decoded here (video/avi.h, video/indeo5.h). */
    bool open(std::vector<uint8_t> file);

    /** Its size, frames, and milliseconds a frame. */
    ///@{
    int width() const { return _decoder->width(); }
    int height() const { return _decoder->height(); }
    int frames() const { return _decoder->frameCount(); }
    double frameMs() const { return _decoder->frameMicros() / 1000.0; }
    ///@}
    /** Its soundtrack; null when it has none. */
    std::shared_ptr<const audio::Sound> sound() const { return _sound; }

    /** Makes a frame (the nearest there is) the one drawn; whether that changed it. */
    bool show(int frame);
    /** The frame shown; -1 before the first. */
    int shown() const { return _indeo ? _indeoShown : _decoder->currentFrame(); }
    /** The frame shown, as RGBA. */
    const Surface &picture() const { return _indeo ? _indeoPicture : _decoder->surface(); }
    /** Draws the frame shown into a window: as it is, or stretched to left, top, width and height. */
    ///@{
    void draw(Win32Process &process, uint32_t window) const { draw(process, window, {0, 0, width(), height()}); }
    void draw(Win32Process &process, uint32_t window, const std::array<int, 4> &to) const;
    ///@}

private:
    bool showIndeo(int frame);

    std::shared_ptr<const std::vector<uint8_t>> _file;
    std::unique_ptr<avi::Decoder> _decoder;
    std::shared_ptr<audio::Sound> _sound;
    std::optional<video::Indeo5Decoder> _indeo; // for a film in Indeo 5, which avi::Decoder only splits into frames
    int _indeoShown = -1;
    Surface _indeoPicture;
};

} // namespace reluva::x86
