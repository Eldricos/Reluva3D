// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/game/film.h"

#include "audio/sound.h"

#include <algorithm>
#include <memory>

namespace reluva::odyssey {

Error FilmPlayer::start(std::vector<uint8_t> bytes, audio::Mixer *mixer, uint64_t nowMs) {
    stop();
    _movie = bink::Movie();
    _frame = {};
    if (Error err = _movie.open(std::move(bytes)))
        return err;
    _ended = false;
    _mixer = mixer;
    _rate = 0;
    if (_mixer && _movie.audioRate() > 0) {
        // The soundtrack decoded whole first; the frames then skip it.
        auto track = std::make_shared<audio::Sound>();
        if (!_movie.decodeAllAudio(track->samples)) {
            track->rate = _movie.audioRate();
            track->channels = _movie.audioChannels();
            _rate = track->rate;
            _sound = _mixer->play(std::move(track), audio::SoundType::kMusic);
        }
    }
    _startMs = nowMs;
    return Error::success();
}

void FilmPlayer::stop() {
    if (_mixer && _sound != audio::kNoSound)
        _mixer->stop(_sound);
    _sound = audio::kNoSound;
    _ended = true;
}

double FilmPlayer::clock(uint64_t nowMs) const {
    if (_mixer && _sound != audio::kNoSound && _mixer->isPlaying(_sound) && _rate > 0)
        return _mixer->position(_sound) / _rate;
    return double(nowMs - _startMs) / 1000.0;
}

void FilmPlayer::update(uint64_t nowMs) {
    if (_ended)
        return;
    const double t = clock(nowMs);
    const double fps = _movie.rateDenominator() ? double(_movie.rateNumerator()) / _movie.rateDenominator() : 30;
    while (!_ended && double(_movie.frameNumber() + 1) <= t * fps) {
        bool more = true;
        if (_movie.nextFrame(more) || !more) {
            stop();
        } else {
            _movie.toRgba(_frame.rgba);
            _frame.w = _movie.width();
            _frame.h = _movie.height();
        }
    }
}

void FilmPlayer::draw(Surface &target) const {
    std::fill(target.pixels.begin(), target.pixels.end(), uint8_t(0));
    for (int y = 0; y < target.h; ++y)
        for (int x = 0; x < target.w; ++x)
            target.row(y)[x * 4 + 3] = 255;
    if (_frame.w <= 0 || _frame.h <= 0)
        return;
    // Fitted whole, the scale kept (guessed: the 640 x 480 logos in an
    // 800 x 600 window).
    const float scale = std::min(float(target.w) / float(_frame.w), float(target.h) / float(_frame.h));
    const int w = int(float(_frame.w) * scale);
    const int h = int(float(_frame.h) * scale);
    const int left = (target.w - w) / 2;
    const int top = (target.h - h) / 2;
    for (int y = 0; y < h; ++y) {
        const uint8_t *src = _frame.pixel(0, std::min(_frame.h - 1, int(float(y) / scale)));
        uint8_t *row = target.row(top + y) + left * 4;
        for (int x = 0; x < w; ++x) {
            const uint8_t *p = src + std::min(_frame.w - 1, int(float(x) / scale)) * 4;
            row[x * 4] = p[0];
            row[x * 4 + 1] = p[1];
            row[x * 4 + 2] = p[2];
        }
    }
}

} // namespace reluva::odyssey
