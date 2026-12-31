// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Movies page: the CD's movies the card games play, with their sound.
//   Left/Right: previous/next (it plays at once)   Home/End: first/last
//   Space or Enter: play again or stop

#include "engines/hasbroclassic/pages/pages.h"

#include "audio/stream.h"
#include "common/events.h"
#include "common/stream.h"
#include "common/text.h"
#include "video/smacker.h"

namespace reluva::hasbroclassic {

namespace {

class MoviePage : public Page {
public:
    MoviePage(Surface &screen, GameFiles &files, audio::Mixer *mixer) : _screen(screen), _files(files), _mixer(mixer) {}

    const char *name() const override { return "Movies"; }
    size_t count() const override { return _files.movies().size(); }

    void activate(uint64_t nowMs) override {
        start(nowMs);
        draw();
    }

    void deactivate() override { stop(); }

    void handleKey(uint32_t key, uint64_t nowMs) override {
        if (key == key::kSpace || key == key::kReturn) {
            if (_running)
                stop();
            else
                start(nowMs);
        } else if (moveBy(key, key::kLeft, key::kRight, 1, int(count()), _current)) {
            start(nowMs);
        } else {
            return;
        }
        draw();
    }

    void update(uint64_t nowMs) override {
        if (!_running)
            return;
        const int due = int((nowMs - _start) * 1000 / _movie->frameMicros());
        bool changed = false;
        while (_movie->currentFrame() < due) {
            if (_movie->endOfVideo()) {
                if (due >= _movie->frameCount())
                    stop();
                break;
            }
            if (!_movie->decodeNextFrame()) {
                _error = "frame " + std::to_string(_movie->currentFrame() + 1) + " doesn't read";
                stop();
                break;
            }
            queueSound();
            changed = true;
        }
        if (changed || !_running)
            draw();
    }

    std::string title() const override { return "Classic Card Games movies: " + path(); }

private:
    const std::string &path() const { return _files.movies()[size_t(_current)]; }

    void start(uint64_t nowMs) {
        stop();
        _error.clear();
        std::vector<uint8_t> bytes;
        if (Error e = _files.read(path(), bytes)) {
            _error = e.message;
            return;
        }
        _movie = std::make_unique<smacker::Decoder>();
        if (!_movie->load(std::make_unique<MemoryReadStream>(std::move(bytes))) || _movie->frameMicros() == 0) {
            _error = "it doesn't read as a Smacker movie";
            _movie.reset();
            return;
        }
        if (_mixer && _movie->hasAudio()) {
            _sound = std::make_shared<audio::QueuingStream>(_movie->audioRate(), _movie->audioStereo());
            _playing = _mixer->play(_sound, audio::SoundType::kSpeech);
        }
        _start = nowMs;
        _running = true;
    }

    void queueSound() {
        const std::vector<int16_t> samples = _movie->takeAudio();
        if (!_sound)
            return;
        _sound->queue(samples);
        if (_movie->endOfVideo())
            _sound->finish();
    }

    void stop() {
        if (_mixer && _playing != audio::kNoSound)
            _mixer->stop(_playing);
        _playing = audio::kNoSound;
        _sound.reset();
        _running = false;
    }

    void draw() {
        fillRect(_screen, 0, 0, kPageW, kPictureH, {0, 0, 0});
        const std::string where = path() + "   " + std::to_string(_current + 1) + "/" + std::to_string(count());
        if (!_movie) {
            drawInfo(_screen, where, _error);
            return;
        }
        const Surface &frame = _movie->surface();
        const int x0 = (kPageW - frame.w) / 2;
        const int y0 = (kPictureH - frame.h) / 2;
        for (int y = 0; _movie->currentFrame() >= 0 && y < frame.h; ++y)
            for (int x = 0; x < frame.w; ++x) {
                const uint8_t *c = _movie->palette() + size_t(frame.row(y)[x]) * 3;
                fillRect(_screen, x0 + x, y0 + y, 1, 1, {c[0], c[1], c[2]});
            }
        drawInfo(_screen, where,
                 text::format("%d by %d, frame %d of %d, %.1f s, %s   %s", _movie->width(), _movie->height(),
                              _movie->currentFrame() + 1, _movie->frameCount(),
                              _movie->frameCount() * double(_movie->frameMicros()) / 1e6,
                              _movie->hasAudio() ? "with sound" : "no sound",
                              _error.empty() ? (_running ? "playing" : "stopped") : _error.c_str()));
    }

    Surface &_screen;
    GameFiles &_files;
    audio::Mixer *_mixer;
    int _current = 0;
    std::unique_ptr<smacker::Decoder> _movie;
    std::shared_ptr<audio::QueuingStream> _sound;
    audio::SoundHandle _playing = audio::kNoSound;
    std::string _error;
    bool _running = false;
    uint64_t _start = 0;
};

} // namespace

std::unique_ptr<Page> makeMoviePage(Surface &screen, GameFiles &files, audio::Mixer *mixer) {
    return std::make_unique<MoviePage>(screen, files, mixer);
}

} // namespace reluva::hasbroclassic
