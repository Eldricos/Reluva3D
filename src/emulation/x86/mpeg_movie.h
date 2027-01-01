// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/program_movie.h"
#include "video/mpeg1_film.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace reluva::x86 {

/** An MPEG-1 film shown in the program's windows (DirectShow). */
class MpegMovie : public ProgramMovie {
public:
    /** Reads the file; false if it isn't one decoded here (video/mpeg1_film.h). */
    bool open(std::vector<uint8_t> file);

    int width() const override { return _film.width(); }
    int height() const override { return _film.height(); }
    int frames() const override { return _film.frames(); }
    double frameMs() const override { return _film.frameMs(); }
    std::shared_ptr<const audio::Sound> sound() const override { return _sound; }
    bool show(int frame) override;
    int shown() const override { return _shown; }
    const Surface &picture() const override { return _picture; }

private:
    mpeg1::Film _film;
    std::shared_ptr<const audio::Sound> _sound;
    Surface _picture;
    int _shown = -1;
};

} // namespace reluva::x86
