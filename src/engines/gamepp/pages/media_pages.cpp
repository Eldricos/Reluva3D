// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's pages of the files outside the archives: the cut
// scenes and the music.

#include "engines/gamepp/pages/viewers.h"

#include "common/text.h"
#include "graphics/font.h"

#include <algorithm>
#include <cstring>
#include <utility>

namespace reluva::gamepp {

namespace {

constexpr Color kGrey{150, 150, 150};
constexpr Color kRed{255, 120, 120};
constexpr int kLine = font::kLineHeight + 2;
constexpr int kTop = 3 * kLine; // under the page's title
constexpr int kMargin = 8;

void box(Surface &screen, int x, int y, int w, int h, Color c) {
    for (int row = std::max(y, 0); row < std::min(y + h, screen.h); ++row)
        for (int column = std::max(x, 0); column < std::min(x + w, screen.w); ++column) {
            uint8_t *p = screen.row(row) + size_t(column) * 4;
            p[0] = c.r;
            p[1] = c.g;
            p[2] = c.b;
        }
}

std::string minutes(double seconds) {
    return text::format("%d:%05.2f", int(seconds) / 60, seconds - int(seconds) / 60 * 60);
}

} // namespace

Error MoviePage::open(const std::string &name) {
    deactivate();
    _sound.clear();
    _damaged.clear();
    std::vector<uint8_t> data;
    if (Error err = _ctx.files.readMovie(name, data))
        return err;
    if (Error err = _movie.load(std::move(data)))
        return err;
    nextFrame();
    return Error::success();
}

void MoviePage::nextFrame() {
    _damaged = _movie.decodeNextFrame().message;
    const std::vector<int16_t> more = _movie.takeAudio();
    _sound.insert(_sound.end(), more.begin(), more.end());
}

void MoviePage::deactivate() {
    if (_stream)
        _ctx.mixer->stop(_playing);
    _stream.reset();
    _started = false;
}

void MoviePage::play() {
    _started = true;
    _startMs = _nowMs;
    _startFrame = _movie.currentFrame();
    if (!_ctx.mixer || !_movie.hasAudio())
        return;
    // The sound from where the picture is.
    const uint64_t frames = uint64_t(_startFrame) * _movie.frameMicros() / 1000 * uint64_t(_movie.audioRate()) / 1000;
    _queued = std::min(size_t(frames) * (_movie.audioStereo() ? 2 : 1), _sound.size());
    _stream = std::make_shared<audio::QueuingStream>(_movie.audioRate(), _movie.audioStereo());
    _playing = _ctx.mixer->play(_stream, audio::SoundType::kMusic);
}

void MoviePage::handle(const Event &ev) {
    if (ev.type != EventType::kKeyDown || !error().empty())
        return;
    if (ev.key == ' ' && _started)
        deactivate();
    else if (ev.key == ' ' && !_movie.endOfVideo())
        play();
    else if (ev.key == '.' && !_started && !_movie.endOfVideo())
        nextFrame();
}

void MoviePage::draw(uint64_t nowMs) {
    _nowMs = nowMs;
    if (_started) {
        // Every frame is made from the last, so all that are due are decoded.
        const uint64_t due = uint64_t(_startFrame) + (nowMs - _startMs) * 1000 / _movie.frameMicros();
        while (uint64_t(_movie.currentFrame()) < due && !_movie.endOfVideo())
            nextFrame();
        if (_stream) {
            _stream->queue({_sound.begin() + std::ptrdiff_t(_queued), _sound.end()});
            _queued = _sound.size();
        }
        if (uint64_t(_movie.currentFrame()) < due)
            deactivate();
    }
    const Surface &picture = _movie.surface();
    const int x = (kScreenW - picture.w) / 2;
    const int y = (kScreenH - picture.h) / 2;
    for (int row = std::max(0, -y); row < std::min(picture.h, kScreenH - y); ++row)
        std::memcpy(_ctx.screen.row(y + row) + size_t(std::max(x, 0)) * 4,
                    picture.row(row) + size_t(std::max(-x, 0)) * 4, size_t(std::min(picture.w, kScreenW)) * 4);
    const double second = 1e-6 * _movie.frameMicros();
    text(kMargin, kTop,
         text::format("%dx%d, frame %d of %d, %s of %s, ", _movie.width(), _movie.height(), _movie.currentFrame() + 1,
                      _movie.frameCount(), minutes(_movie.currentFrame() * second).c_str(),
                      minutes(_movie.frameCount() * second).c_str()) +
             (!_movie.hasAudio()
                  ? "no sound"
                  : text::format("sound of %d Hz%s%s", _movie.audioRate(), _movie.audioStereo() ? ", stereo" : "",
                                 _ctx.mixer ? "" : "; no audio device to play it on")));
    if (!_damaged.empty())
        text(kMargin, kTop + kLine, "This frame: " + _damaged, kRed);
}

Error MusicPage::open(const std::string &name) {
    deactivate();
    _music = std::make_shared<audio::ImuseMusic>();
    std::vector<uint8_t> data;
    if (Error err = _ctx.files.readMusic(name, data))
        return err;
    if (Error err = _music->load(std::move(data)))
        return err;
    _stream = std::make_shared<audio::ImuseStream>(_music);
    return Error::success();
}

void MusicPage::deactivate() {
    if (_ctx.mixer)
        _ctx.mixer->stop(_playing);
    _playing = audio::kNoSound;
}

void MusicPage::handle(const Event &ev) {
    if (ev.type != EventType::kKeyDown || !error().empty())
        return;
    if (ev.key == ' ' && _ctx.mixer) {
        if (_ctx.mixer->isPlaying(_playing)) {
            deactivate();
            return;
        }
        if (_stream->ended())
            _stream = std::make_shared<audio::ImuseStream>(_music);
        _playing = _ctx.mixer->play(_stream, audio::SoundType::kMusic);
    } else if (ev.key == 'e') {
        _stream->setHook(audio::ImuseStream::kPlayOn);
    } else if (ev.key == 'k') {
        _stream->moveTo(_stream->position() + size_t(_music->rate()) * 10);
    }
}

void MusicPage::draw(uint64_t) {
    const double rate = _music->rate();
    const size_t at = _stream->position();
    text(kMargin, kTop,
         text::format("%d Hz, %d channels, %s long; at %s%s", _music->rate(), _music->channels(),
                      minutes(double(_music->frames()) / rate).c_str(), minutes(double(at) / rate).c_str(),
                      _ctx.mixer ? "" : "; no audio device to play it on"));
    // The parts side by side, the jumps below, and where it is.
    const int width = kScreenW - 2 * kMargin;
    const int top = kTop + 3 * kLine;
    const auto column = [&](size_t frame) {
        return kMargin + int(uint64_t(std::min(frame, _music->frames())) * uint64_t(width) / _music->frames());
    };
    int line = top + 60 + 2 * kLine;
    bool odd = false;
    for (const audio::ImuseMusic::Region &r : _music->regions()) {
        const int x = column(r.start);
        box(_ctx.screen, x, top, column(r.start + r.length) - x, 60, odd ? Color{70, 120, 170} : Color{100, 160, 210});
        odd = !odd;
        text(kMargin, line,
             text::format("part from %s, %s long", minutes(double(r.start) / rate).c_str(),
                          minutes(double(r.length) / rate).c_str()));
        line += kLine;
    }
    for (const audio::ImuseMusic::Jump &j : _music->jumps()) {
        const int from = column(j.at);
        const int to = column(j.to);
        box(_ctx.screen, std::min(from, to), top + 68, std::abs(from - to), 2, {230, 180, 90});
        box(_ctx.screen, to - 2, top + 64, 5, 10, {230, 180, 90});
        text(kMargin, line,
             text::format("at %s back to %s, fading for %u ms", minutes(double(j.at) / rate).c_str(),
                          minutes(double(j.to) / rate).c_str(), j.fadeMillis) +
                 (j.hook ? text::format(", when asked for %u", j.hook) : ""),
             {230, 180, 90});
        line += kLine;
    }
    if (_music->jumps().empty())
        text(kMargin, line, "doesn't loop", kGrey);
    box(_ctx.screen, column(at) - 1, top - 6, 2, 72, {255, 255, 255});
}

} // namespace reluva::gamepp
