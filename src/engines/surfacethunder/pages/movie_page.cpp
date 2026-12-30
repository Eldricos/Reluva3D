// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's page of movies: the CD's Bink movies, by the shared
// decoder (src/video/bink.h), with their sound.

#include "audio/sound.h"
#include "common/events.h"
#include "engines/surfacethunder/pages/pages.h"
#include "image/image.h"
#include "video/bink.h"

#include <algorithm>
#include <cstdio>
#include <memory>
#include <string>

namespace reluva::surfacethunder {

namespace {

/** The .bik movies: Space plays or pauses, Down steps a frame while paused. */
class MoviePage : public Page {
public:
    explicit MoviePage(const ViewerData &data) : _data(data), _files(data.filesEnding({".bik"})) {}

    const char *name() const override { return "Movies"; }
    size_t count() const override { return _files.size(); }
    const char *keys() const override { return "Left/Right, Space: play or pause, Down: next frame"; }

    bool handleKey(uint32_t pressed) override {
        if (stepIndex(pressed, _files.size(), _index)) {
            stop();
            _movie.reset();
            return true;
        }
        if (pressed != ' ' && pressed != key::kDown)
            return false;
        if (!_movie && !open(_files[_index]))
            return true;
        if (pressed == ' ') {
            if (_playing)
                stop();
            else
                _startWhenUpdated = true;
            return true;
        }
        if (!_playing)
            step();
        return true;
    }

    bool update(uint64_t millis) override {
        if (_startWhenUpdated) {
            _startWhenUpdated = false;
            start(millis);
        }
        if (!_playing || !_movie)
            return false;
        // The frame the clock has reached since it started, the movie's rate a fraction.
        const uint64_t due =
            _startFrame + (millis - _startMillis) * _movie->rateNumerator() / (1000ull * _movie->rateDenominator());
        bool changed = false;
        while (_movie->frameNumber() < int64_t(due) && _playing) {
            step();
            changed = true;
        }
        return changed;
    }

    void leave() override { stop(); }

    void draw(Surface &screen) override {
        fillRect(screen, 0, 0, screen.w, screen.h, {0, 0, 0});
        const FileRef &file = _files[_index];
        std::string line = itemLine(_index, _files.size(), file);
        if (!_movie && !open(file)) {
            drawStatus(screen, line + "  " + _error);
            return;
        }
        image::Image img;
        img.w = _movie->width();
        img.h = _movie->height();
        _movie->toRgba(img.rgba);
        image::blit(screen, img, (kViewerW - img.w) / 2, (kViewerH - 14 - img.h) / 2);
        char buf[160];
        std::snprintf(buf, sizeof(buf), "  Bink '%c', %d x %d, frame %d of %u at %.2f a second%s%s", _movie->revision(),
                      _movie->width(), _movie->height(), _movie->frameNumber() + 1, _movie->frameCount(),
                      double(_movie->rateNumerator()) / _movie->rateDenominator(),
                      _sound ? (_sound->channels == 2 ? ", stereo" : ", mono") : ", silent",
                      _data.mixer ? "" : ", no sound output");
        drawStatus(screen, line + buf);
    }

private:
    bool open(const FileRef &file) {
        _error.clear();
        std::vector<uint8_t> bytes;
        auto movie = std::make_unique<bink::Movie>();
        Error err = file.read(bytes);
        if (!err)
            err = movie->open(std::move(bytes));
        // The sound whole, ahead of the pictures, so it plays as one.
        std::shared_ptr<audio::Sound> sound;
        if (!err && movie->audioRate() > 0) {
            sound = std::make_shared<audio::Sound>();
            sound->rate = movie->audioRate();
            sound->channels = movie->audioChannels();
            err = movie->decodeAllAudio(sound->samples);
        }
        bool more = true;
        if (!err)
            err = movie->nextFrame(more);
        if (err) {
            _error = err.message;
            return false;
        }
        _movie = std::move(movie);
        _sound = std::move(sound);
        return true;
    }

    void step() {
        bool more = true;
        if (Error err = _movie->nextFrame(more); err || !more)
            stop();
    }

    void start(uint64_t millis) {
        if (!_movie)
            return;
        if (_movie->frameNumber() + 1 >= int(_movie->frameCount())) {
            // From the start again: the sound with it.
            _movie->rewind();
            step();
        }
        _playing = true;
        _startMillis = millis;
        _startFrame = uint64_t(std::max(0, _movie->frameNumber()));
        if (_data.mixer && _sound && _sound->channels > 0) {
            _handle = _data.mixer->play(_sound, audio::SoundType::kMusic);
            _data.mixer->seek(_handle,
                              double(_startFrame) * _movie->rateDenominator() * _sound->rate / _movie->rateNumerator());
        }
    }

    void stop() {
        _playing = false;
        if (_data.mixer && _handle != audio::kNoSound)
            _data.mixer->stop(_handle);
        _handle = audio::kNoSound;
    }

    const ViewerData &_data;
    std::vector<FileRef> _files;
    size_t _index = 0;
    std::unique_ptr<bink::Movie> _movie;
    std::shared_ptr<audio::Sound> _sound;
    std::string _error;
    audio::SoundHandle _handle = audio::kNoSound;
    bool _playing = false;
    bool _startWhenUpdated = false;
    uint64_t _startMillis = 0;
    uint64_t _startFrame = 0;
};

} // namespace

std::unique_ptr<Page> makeMoviePage(const ViewerData &data) {
    return std::make_unique<MoviePage>(data);
}

} // namespace reluva::surfacethunder
