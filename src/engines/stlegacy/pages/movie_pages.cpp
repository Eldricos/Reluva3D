// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's page of movies: the Bink files, decoded by Reluva's own
// decoder and converted as binkw32.dll converts them.

#include "audio/stream.h"
#include "common/text.h"
#include "engines/stlegacy/pages/pages.h"
#include "video/bink.h"

#include <algorithm>
#include <memory>
#include <string>

namespace reluva::stlegacy {

namespace {

constexpr int kGap = 8;

/**
 * Every Bink movie: its first frame on opening; Space plays it by the
 * clock, with its sound; '.' decodes the next frame, R goes back to the
 * first.
 */
class MoviePage : public ListPage {
public:
    explicit MoviePage(const ViewerData &data) : _data(data), _files(data.filesEnding(".bik")) {}

    const char *name() const override { return "Movies"; }
    size_t count() const override { return _files.size(); }
    const char *keys() const override { return "Left/Right, Space: play or stop, .: next frame, R: first frame"; }

    bool handleKey(uint32_t pressed) override {
        if (stepKey(pressed))
            return true;
        load();
        if (!_movie)
            return false;
        if (pressed == ' ') {
            if (_playing)
                stop();
            else
                _startPending = true;
            return true;
        }
        if (pressed == '.') {
            stop();
            nextFrame();
            return true;
        }
        if (pressed == 'r') {
            stop();
            _movie->rewind();
            nextFrame();
            return true;
        }
        return false;
    }

    bool update(uint64_t millis) override {
        _now = millis;
        if (_startPending && _movie) {
            _startPending = false;
            start();
        }
        if (!_playing || !_movie)
            return false;
        // The picture follows the clock: every frame due by now is decoded.
        const uint64_t due = (millis - _startMillis) * _movie->rateNumerator() /
                             (uint64_t(std::max(1u, _movie->rateDenominator())) * 1000);
        bool moved = false;
        while (_playing && uint64_t(_movie->frameNumber()) < due + uint64_t(_startFrame)) {
            nextFrame();
            moved = true;
        }
        return moved;
    }

    void leave() override { stop(); }

    void draw(Surface &screen) override {
        fillRect(screen, 0, 0, screen.w, screen.h, {0, 0, 0});
        std::string line = place(_files[_index]);
        load();
        if (!_error.empty())
            return finish(screen, line + "  " + _error, false);
        const int boxW = kViewerW - 2 * kGap;
        const int boxH = kViewerH - kStatusH - 2 * kGap;
        const float scale = fitScale(_frame.w, _frame.h, boxW, boxH, 1);
        drawScaled(screen, _frame, kGap + (boxW - int(float(_frame.w) * scale)) / 2,
                   kGap + (boxH - int(float(_frame.h) * scale)) / 2, scale, false);
        const double fps = double(_movie->rateNumerator()) / std::max(1u, _movie->rateDenominator());
        line += text::format("  Bink %c %dx%d, %u frames at %.3f a second, frame %d", _movie->revision(),
                             _movie->width(), _movie->height(), _movie->frameCount(), fps, _movie->frameNumber() + 1);
        const std::vector<bink::Movie::Track> tracks = _movie->audioTracks();
        if (tracks.empty())
            line += ", silent";
        else
            line += text::format(", %zu sound track%s, %d Hz %s", tracks.size(), tracks.size() == 1 ? "" : "s",
                                 tracks[0].rate, tracks[0].channels == 1 ? "mono" : "stereo");
        if (_playing)
            line += ", playing";
        else if (!_data.mixer)
            line += ", no sound output";
        finish(screen, line, true);
    }

private:
    void changed() override {
        stop();
        _movie.reset();
        _loaded = false;
    }

    void load() {
        if (_loaded)
            return;
        _loaded = true;
        _error.clear();
        std::vector<uint8_t> bytes;
        auto movie = std::make_unique<bink::Movie>();
        Error err = _data.files.read(_files[_index], bytes);
        if (!err)
            err = movie->open(std::move(bytes));
        if (err) {
            _error = err.message;
            return;
        }
        _movie = std::move(movie);
        nextFrame();
    }

    void nextFrame() {
        bool more = true;
        std::vector<int16_t> sound;
        if (Error err = _movie->nextFrame(more, _audio ? &sound : nullptr)) {
            _error = err.message;
            stop();
            return;
        }
        if (!more) {
            stop();
            return;
        }
        if (_audio)
            _audio->queue(sound);
        _movie->toRgba(_frame.rgba, bink::Movie::Rgb::kBinkw32);
        _frame.w = _movie->width();
        _frame.h = _movie->height();
    }

    void start() {
        if (uint32_t(_movie->frameNumber() + 1) >= _movie->frameCount())
            return;
        _playing = true;
        _startMillis = _now;
        _startFrame = _movie->frameNumber();
        if (_data.mixer && _movie->audioRate() > 0) {
            _audio = std::make_shared<audio::QueuingStream>(_movie->audioRate(), _movie->audioChannels() == 2);
            _audioHandle = _data.mixer->play(_audio, audio::SoundType::kMusic);
        }
    }

    void stop() {
        _playing = false;
        _startPending = false;
        if (_data.mixer && _audioHandle != audio::kNoSound)
            _data.mixer->stop(_audioHandle);
        _audioHandle = audio::kNoSound;
        _audio.reset();
    }

    const ViewerData &_data;
    std::vector<std::string> _files;
    bool _loaded = false;
    std::unique_ptr<bink::Movie> _movie;
    image::Image _frame;
    std::string _error;
    bool _playing = false;
    bool _startPending = false;
    uint64_t _now = 0;
    uint64_t _startMillis = 0;
    int _startFrame = 0;
    std::shared_ptr<audio::QueuingStream> _audio;
    audio::SoundHandle _audioHandle = audio::kNoSound;
};

} // namespace

std::unique_ptr<Page> makeMoviePage(const ViewerData &data) {
    return std::make_unique<MoviePage>(data);
}

} // namespace reluva::stlegacy
