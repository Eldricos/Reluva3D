// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/render/movie_player.h"

#include "engines/newworlds/formats/paths.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>

namespace reluva::newworlds {

namespace {

std::optional<std::vector<uint8_t>> readWhole(const std::filesystem::path &p) {
    std::ifstream in(p, std::ios::binary);
    if (!in)
        return std::nullopt;
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

double fpsOf(const bink::Movie &m) {
    return m.rateDenominator() ? double(m.rateNumerator()) / m.rateDenominator() : 0;
}

} // namespace

MoviePlayer::MoviePlayer(System &sys, Surface &screen, audio::Mixer *mixer, std::filesystem::path gameDir)
    : _sys(sys), _screen(screen), _mixer(mixer), _dir(std::move(gameDir)) {
}

MoviePlayer::~MoviePlayer() {
    stop();
}

std::optional<std::filesystem::path> MoviePlayer::find(const std::filesystem::path &dir, std::string_view name) {
    if (auto p = fs::findFile(dir, "movies/" + std::string(name)))
        return p;
    return fs::findFile(dir, name);
}

int MoviePlayer::play(std::initializer_list<std::string_view> names) {
    int found = 0;
    for (std::string_view n : names)
        if (auto p = find(_dir, n)) {
            _queue.push_back(*p);
            ++found;
        }
    if (found && !_open)
        _active = startNext(_sys.getMillis());
    return found;
}

void MoviePlayer::stop() {
    _queue.clear();
    endMovie();
    _active = false;
}

void MoviePlayer::endMovie() {
    if (_mixer && _sound != audio::kNoSound)
        _mixer->stop(_sound);
    _sound = audio::kNoSound;
    _open = false;
}

bool MoviePlayer::startNext(uint64_t nowMs) {
    endMovie();
    while (!_queue.empty()) {
        const std::filesystem::path p = _queue.front();
        _queue.pop_front();
        auto bytes = readWhole(p);
        _movie = bink::Movie();
        if (!bytes || _movie.open(std::move(*bytes)))
            continue; // unreadable: on to the next
        _open = true;
        _startMs = _lastClockMs = nowMs;
        _lastClock = 0;
        _userPaused = false; // a fresh run of the player
        _rgba.assign(size_t(_movie.width()) * _movie.height() * 4, 0);
        if (_mixer && _movie.audioRate() > 0) {
            // The soundtrack decoded whole, ahead of the frames (which then
            // skip it); bad audio leaves the movie silent.
            auto track = std::make_shared<audio::Sound>();
            if (!_movie.decodeAllAudio(track->samples)) {
                track->rate = _movie.audioRate();
                track->channels = _movie.audioChannels();
                _mixer->stopType(audio::SoundType::kMusic);
                _sound = _mixer->play(std::move(track), audio::SoundType::kMusic);
                _mixer->setPaused(_sound, _focusPaused);
            }
        }
        for (int y = 0; y < _screen.h; ++y)
            std::memset(_screen.row(y), 0, size_t(_screen.pitch));
        return true;
    }
    return false;
}

// Seconds into the movie: its sound's position while it plays, else the
// time since it started (or since the sound's last reading).
double MoviePlayer::clock(uint64_t nowMs) {
    if (_mixer && _sound != audio::kNoSound && _mixer->isPlaying(_sound)) {
        _lastClock = _mixer->position(_sound) / _movie.audioRate();
        _lastClockMs = nowMs;
        return _lastClock;
    }
    return _lastClock + double(nowMs - _lastClockMs) / 1000.0;
}

void MoviePlayer::handleEvent(const Event &ev) {
    if (!_active)
        return;
    const bool was = paused();
    if (ev.type == EventType::kFocusLost)
        _focusPaused = true;
    else if (ev.type == EventType::kFocusGained)
        _focusPaused = false;
    else if (ev.type == EventType::kKeyDown && !ev.repeat) {
        if (ev.key == key::kEscape || ev.key == '.' || ev.key == key::kKpPeriod) {
            _active = startNext(_sys.getMillis());
            return;
        }
        if (ev.key == key::kSpace)
            _userPaused = !_userPaused;
        else if (ev.key == key::kReturn || ev.key == key::kKpEnter)
            _userPaused = false;
    }
    if (paused() != was) {
        // The clock holds while paused, and the sound with it.
        const uint64_t now = _sys.getMillis();
        if (paused())
            _lastClock = clock(now);
        _lastClockMs = now;
        if (_mixer && _sound != audio::kNoSound)
            _mixer->setPaused(_sound, paused());
    }
}

void MoviePlayer::update(uint64_t nowMs) {
    if (!_active || paused())
        return;
    const double t = clock(nowMs);
    const double fps = fpsOf(_movie);
    const uint32_t frames = _movie.frameCount();
    // Every frame up to the one due is decoded (each builds on the last);
    // only the last is shown.
    const uint32_t due = std::min<uint32_t>(frames, uint32_t(t * fps) + 1);
    bool fresh = false;
    while (uint32_t(_movie.frameNumber() + 1) < due) {
        bool more = false;
        if (_movie.nextFrame(more) || !more) {
            _active = startNext(nowMs); // bad data: on to the next movie
            return;
        }
        fresh = true;
    }
    if (fresh)
        draw();
    const bool soundDone = !_mixer || _sound == audio::kNoSound || !_mixer->isPlaying(_sound);
    if (uint32_t(_movie.frameNumber() + 1) >= frames && t * fps >= frames && soundDone)
        _active = startNext(nowMs);
}

void MoviePlayer::draw() {
    _movie.toRgba(_rgba);
    // Centred, cropped to the screen.
    const int w = std::min(_movie.width(), _screen.w);
    const int h = std::min(_movie.height(), _screen.h);
    const int sx = (_movie.width() - w) / 2;
    const int sy = (_movie.height() - h) / 2;
    const int dx = (_screen.w - w) / 2;
    const int dy = (_screen.h - h) / 2;
    for (int y = 0; y < h; ++y)
        std::memcpy(_screen.row(dy + y) + dx * 4, _rgba.data() + (size_t(sy + y) * _movie.width() + sx) * 4,
                    size_t(w) * 4);
}

} // namespace reluva::newworlds
