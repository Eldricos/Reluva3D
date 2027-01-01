// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/mpeg_movie.h"

#include "audio/mp3.h"

#include <algorithm>
#include <utility>

namespace reluva::x86 {

bool MpegMovie::open(std::vector<uint8_t> file) {
    _shown = -1;
    _sound = nullptr;
    if (_film.open(std::move(file)))
        return false;
    _picture.create(width(), height(), PixelFormat::kRGBA32);
    if (const auto coded = _film.sound()) {
        auto sound = std::make_shared<audio::Sound>();
        if (!audio::decodeMp3(*coded, *sound))
            _sound = std::move(sound);
    }
    return true;
}

bool MpegMovie::show(int frame) {
    frame = std::clamp(frame, 0, frames() - 1);
    if (frame == _shown)
        return false;
    _shown = frame;
    // The picture stays for one that can't be decoded.
    if (!_film.decode(frame))
        return false;
    mpeg1::toSurface(_film.planes(), width(), height(), _picture);
    return true;
}

} // namespace reluva::x86
