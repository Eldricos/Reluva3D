// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Films page: every film of the films' files there are, with its sound.
//   Left/Right: previous/next (it plays at once)   Home/End: first/last
//   Space or Enter: play again or stop

#include "engines/scoobydoo/pages/pages.h"

#include "common/events.h"

#include <algorithm>
#include <cstdio>

namespace reluva::scoobydoo {

namespace {

struct Item {
    size_t file = 0;
    size_t film = 0;
};

class FilmPage : public Page {
public:
    FilmPage(Surface &screen, GameData &data, audio::Mixer *mixer) : _screen(screen), _data(data), _mixer(mixer) {
        const auto &files = _data.filmFiles();
        for (size_t f = 0; f < files.size(); ++f)
            for (size_t i = 0; i < files[f].file.films().size(); ++i)
                _items.push_back({f, i});
    }

    const char *name() const override { return "Films"; }
    size_t count() const override { return _items.size(); }

    void activate(uint64_t nowMs) override {
        if (!_opened)
            start(nowMs);
        draw(nowMs);
    }

    void deactivate() override { stop(); }

    void handleKey(uint32_t key, uint64_t nowMs) override {
        const int n = int(_items.size());
        const int before = _current;
        switch (key) {
        case key::kRight:
            _current = std::min(n - 1, _current + 1);
            break;
        case key::kLeft:
            _current = std::max(0, _current - 1);
            break;
        case key::kHome:
            _current = 0;
            break;
        case key::kEnd:
            _current = n - 1;
            break;
        case key::kSpace:
        case key::kReturn:
            if (_running)
                stop();
            else
                start(nowMs);
            break;
        default:
            return;
        }
        if (_current != before)
            start(nowMs);
        draw(nowMs);
    }

    void update(uint64_t nowMs) override {
        if (!_running)
            return;
        const auto into = uint32_t(nowMs - _start);
        if (Error e = _player.seek(into)) {
            _error = e.message;
            stop();
        } else if (_player.ended() && into >= _length) {
            stop();
        }
        draw(nowMs);
    }

    std::string title() const override { return "Jinx at the Sphinx films: " + where(); }

private:
    ResourceRef ref() const {
        const Item &it = _items[size_t(_current)];
        return {uint16_t(it.film), _data.filmFiles()[it.file].file.fileNumber()};
    }

    std::string where() const {
        const Item &it = _items[size_t(_current)];
        const GameFile<FilmFile> &f = _data.filmFiles()[it.file];
        return f.name + " #" + std::to_string(it.film) + " " + f.file.resources().entries()[it.film].name;
    }

    void start(uint64_t nowMs) {
        stop();
        _opened = true;
        _error.clear();
        _info = nullptr;
        const FilmInfo *info = nullptr;
        std::vector<uint8_t> bytes;
        if (Error e = _data.readFilm(ref(), info, bytes)) {
            _error = e.message;
            return;
        }
        _info = info;
        if (readFilmLength(bytes, _length))
            _length = 0;
        if (Error e = _player.open(*info, std::move(bytes))) {
            _error = e.message;
            return;
        }
        auto sound = std::make_shared<audio::Sound>();
        if (Error e = _data.decodeFilmSound(ref(), *sound))
            _error = e.message;
        else if (_mixer)
            _playing = _mixer->play(sound, audio::SoundType::kEffects);
        _start = nowMs;
        _running = true;
    }

    void stop() {
        if (_mixer && _playing != audio::kNoSound)
            _mixer->stop(_playing);
        _playing = audio::kNoSound;
        _running = false;
    }

    void draw(uint64_t nowMs) {
        fillRect(_screen, 0, 0, kPageW, kPictureH, {0, 0, 0});
        const image::Image &frame = _player.frame();
        if (_info && frame.w > 0)
            image::blit(_screen, frame, (kPageW - frame.w) / 2, (kPictureH - frame.h) / 2);
        std::string state = _error;
        if (_info) {
            char buf[96];
            std::snprintf(buf, sizeof buf, "%d by %d, %zu tracks, %.1f s", _info->width(), _info->height(),
                          _info->trackCount(), _length / 1000.0);
            state = state.empty() ? buf : state + "   " + buf;
            if (_running) {
                std::snprintf(buf, sizeof buf, "   playing %.1f s", uint32_t(nowMs - _start) / 1000.0);
                state += buf;
            }
        }
        drawInfo(_screen, where() + "   " + std::to_string(_current + 1) + "/" + std::to_string(_items.size()), state);
    }

    Surface &_screen;
    GameData &_data;
    audio::Mixer *_mixer;
    std::vector<Item> _items;
    int _current = 0;
    bool _opened = false; // a film has been started, so showing the page again doesn't restart it
    const FilmInfo *_info = nullptr;
    FilmPlayer _player;
    uint32_t _length = 0; // in milliseconds
    std::string _error;
    audio::SoundHandle _playing = audio::kNoSound;
    bool _running = false;
    uint64_t _start = 0;
};

} // namespace

std::unique_ptr<Page> makeFilmPage(Surface &screen, GameData &data, audio::Mixer *mixer) {
    return std::make_unique<FilmPage>(screen, data, mixer);
}

} // namespace reluva::scoobydoo
