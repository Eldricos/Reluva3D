// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/game/movie.h"

#include "common/stream.h"

#include <algorithm>
#include <cstring>

namespace reluva::phoenixvr {

namespace {

constexpr int kTracks = 16;

} // namespace

Error Movie::open(const std::filesystem::path &file, int track) {
    std::vector<uint8_t> bytes;
    if (!readFile(file, bytes))
        return Error::fail("can't open " + file.filename().string());
    // The game's player looks at 16 sound tracks at most (0x43c791); past them, as past the last, none.
    if (Error err = _decoder.open(std::move(bytes), track < kTracks ? track : -1))
        return Error::fail(file.filename().string() + ": " + err.message);
    if (Error err = _decoder.decodeNextFrame())
        return Error::fail(file.filename().string() + ": " + err.message);
    _decoder.toSurface(_frame);
    return Error::success();
}

void Movie::start(audio::Mixer *mixer) {
    _mixer = mixer;
    if (!mixer || !_decoder.hasAudio()) {
        _decoder.takeAudio();
        return;
    }
    _sound = std::make_shared<audio::QueuingStream>(_decoder.audioRate(), _decoder.audioStereo());
    _sound->queue(_decoder.takeAudio());
    if (_decoder.endOfVideo())
        _sound->finish();
    _handle = mixer->play(_sound, audio::SoundType::kMusic);
}

bool Movie::step(double seconds) {
    const int due = std::min(_decoder.frameCount(), int(seconds * double(_decoder.frameRate())) + 1);
    bool changed = false;
    while (_decoder.framesDecoded() < due) {
        // A frame that won't decode leaves the picture as it was, to the end.
        if (_decoder.decodeNextFrame())
            break;
        changed = true;
        std::vector<int16_t> samples = _decoder.takeAudio();
        if (_sound)
            _sound->queue(samples);
    }
    if (changed)
        _decoder.toSurface(_frame);
    const bool last = _decoder.endOfVideo() || _decoder.framesDecoded() < due;
    if (!last)
        return true;
    if (_sound)
        _sound->finish();
    return _handle != audio::kNoSound && _mixer->isPlaying(_handle);
}

void Movie::draw(Surface &out) const {
    std::fill(out.pixels.begin(), out.pixels.end(), uint8_t(0));
    // In the middle, cut to the screen if it's larger (0x43c755).
    const int x0 = (out.w - _frame.w) / 2;
    const int y0 = (out.h - _frame.h) / 2;
    for (int y = 0; y < _frame.h; y++) {
        if (y0 + y < 0 || y0 + y >= out.h)
            continue;
        const int from = std::max(0, -x0);
        const int to = std::min(_frame.w, out.w - x0);
        if (to > from)
            std::memcpy(out.row(y0 + y) + size_t(x0 + from) * 4, _frame.row(y) + size_t(from) * 4,
                        size_t(to - from) * 4);
    }
}

void Movie::stop() {
    if (_handle != audio::kNoSound && _mixer)
        _mixer->stop(_handle);
    _handle = audio::kNoSound;
    _sound.reset();
}

} // namespace reluva::phoenixvr
