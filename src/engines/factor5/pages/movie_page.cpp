// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's page of the front end's movies: short loops without sound.

#include "common/events.h"
#include "engines/factor5/pages/pages.h"
#include "video/sanm.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <string>
#include <utility>

namespace reluva::factor5 {

namespace {

using Clock = std::chrono::steady_clock;

class MoviePage : public Page {
public:
    explicit MoviePage(const ViewerData &data) : _files(filesOf(data.files, {FileKind::kMovie})) {}

    const char *name() const override { return "Movies"; }
    size_t count() const override { return _files.size(); }
    const char *keys() const override { return "Left/Right: movie, Space: play, N: next picture"; }

    bool handleKey(uint32_t pressed) override {
        if (stepIndex(pressed, _files.size(), _index)) {
            _open = false;
            _playing = false;
        } else if (pressed == 'n') {
            _playing = false;
            next();
        } else if (pressed == key::kSpace) {
            _playing = !_playing;
            _shownAt = Clock::now();
        } else {
            return false;
        }
        return true;
    }

    bool update() override {
        if (!_playing || Clock::now() - _shownAt < std::chrono::microseconds(_movie.frameMicros()))
            return false;
        _shownAt = Clock::now();
        next();
        return true;
    }

    void leave() override { _playing = false; }

    void draw(Surface &screen) override {
        open();
        fillRect(screen, 0, 0, screen.w, screen.h, kViewerBackground);
        const Surface &picture = _movie.surface();
        const int w = std::min(picture.w, screen.w);
        for (int y = 0; y < std::min(picture.h, kViewerArea); ++y)
            std::memcpy(screen.row(y), picture.row(y), size_t(w) * 4);
        std::string line = placeText(_index, _files.size(), _files[_index].name);
        line += _movie.frameCount() ? "  picture " + std::to_string(_movie.currentFrame() + 1) + " of " +
                                          std::to_string(_movie.frameCount())
                                    : "  not a movie Reluva reads";
        drawStatus(screen, line);
    }

private:
    void open() {
        if (_open)
            return;
        _open = true;
        _movie = {};
        std::vector<uint8_t> bytes;
        const GameFile &file = _files[_index];
        if (!file.archive->read(file.name, bytes) && _movie.load(std::move(bytes)))
            _movie.decodeNextFrame();
    }

    void next() {
        open();
        if (_movie.endOfVideo() || !_movie.decodeNextFrame())
            _open = false; // from the start again
    }

    std::vector<GameFile> _files;
    size_t _index = 0;
    bool _open = false;
    bool _playing = false;
    Clock::time_point _shownAt;
    sanm::Decoder _movie;
};

} // namespace

std::unique_ptr<Page> makeMoviePage(const ViewerData &data) {
    return std::make_unique<MoviePage>(data);
}

} // namespace reluva::factor5
