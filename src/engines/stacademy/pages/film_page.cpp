// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Films page: the films, with their sound and, for those of someone on
// the bridge, cut out by their masks; and the animations.
//   Space: play again or stop   Right: on a frame, stopped   M: the mask, or not

#include "common/events.h"
#include "common/stream.h"
#include "engines/stacademy/formats/masks.h"
#include "engines/stacademy/pages/pages.h"
#include "video/flic.h"
#include "video/interplay_mve.h"

#include <algorithm>
#include <cstdio>

namespace reluva::stacademy {

namespace {

std::vector<std::string> filmNames(const GameFiles &files) {
    std::vector<std::string> names = files.namesOf({".flc"});
    for (const std::string &name : files.names())
        if (isFilmName(name))
            names.push_back(name);
    return names;
}

class FilmPage : public Page {
public:
    FilmPage(Surface &screen, const GameFiles &files, audio::Mixer *mixer)
        : Page(screen, files, filmNames(files)), _mixer(mixer) {}

    const char *name() const override { return "Films"; }
    void deactivate() override { stop(); }

    void update(uint64_t nowMs) override {
        if (!_playing)
            return;
        const uint64_t due = (nowMs - _start) * 1000 / std::max(1u, _frameMicros) + 1;
        const int before = _frames;
        while (_playing && uint64_t(_frames) < due)
            if (!nextFrame())
                stop();
        if (_frames != before || !_playing)
            draw();
    }

protected:
    Error load(const std::vector<uint8_t> &data, uint64_t nowMs) override {
        stop();
        _data = data;
        _mask = {};
        _sound = nullptr;
        _isFlic = !isFilmName(file());
        if (!_isFlic) {
            // Its sound comes a little with each frame: all of it first, to play without gaps.
            mve::Decoder film;
            if (Error e = film.open(std::make_unique<MemoryReadStream>(data)))
                return e;
            while (!film.endOfVideo())
                if (Error e = film.decodeNextFrame())
                    return e;
            _length = film.framesDecoded();
            if (film.hasAudio()) {
                auto sound = std::make_shared<audio::Sound>();
                sound->rate = film.audioRate();
                sound->channels = film.audioStereo() ? 2 : 1;
                sound->samples = film.takeAudio();
                _sound = std::move(sound);
            }
            const std::string mask = file().substr(0, file().size() - 3) + "MRA";
            std::vector<uint8_t> bytes;
            if (files().has(mask) && !files().read(mask, bytes))
                if (Error e = readMask(bytes.data(), bytes.size(), _mask))
                    return e;
        }
        return start(nowMs);
    }

    bool pageKey(uint32_t key, uint64_t nowMs) override {
        if (key == key::kSpace) {
            if (_playing)
                stop();
            else
                return !start(nowMs);
            return true;
        }
        if (key == key::kRight) {
            stop();
            return nextFrame();
        }
        if (key == 'm') {
            _masked = !_masked;
            return true;
        }
        return false;
    }

    void drawView() override {
        const Surface &shown = _isFlic ? _flicShown : _shown;
        image::Image picture;
        picture.w = shown.w;
        picture.h = shown.h;
        picture.rgba = shown.pixels;
        const size_t frame = size_t(std::max(0, _frames - 1));
        if (_masked && frame < _mask.frames.size() && _mask.w == picture.w && _mask.h == picture.h) {
            // Over blue, which stands for the bridge.
            constexpr int kBehind[3] = {40, 60, 140};
            for (size_t i = 0; i < _mask.frames[frame].size(); ++i) {
                const int cover = _mask.frames[frame][i];
                for (size_t c = 0; c < 3; ++c) {
                    uint8_t &p = picture.rgba[i * 4 + c];
                    p = uint8_t((p * cover + kBehind[c] * (255 - cover)) / 255);
                }
            }
        }
        drawPicture(screen(), picture);
    }

    std::vector<std::string> info() const override {
        const Surface &shown = _isFlic ? _flicShown : _shown;
        char line[160];
        std::snprintf(line, sizeof line, "%dx%d, frame %d of %d, %.2f a second%s%s", shown.w, shown.h, _frames, _length,
                      1e6 / std::max(1u, _frameMicros),
                      !_sound                ? ""
                      : _sound->channels > 1 ? ", stereo"
                                             : ", with sound",
                      _mask.frames.empty() ? "" : ", with masks");
        return {line, "Space: play or stop   Right: a frame on   M: masked or not"};
    }

private:
    Error start(uint64_t nowMs) {
        stop();
        _frames = 0;
        auto stream = std::make_unique<MemoryReadStream>(_data);
        if (_isFlic) {
            if (!_flic.load(std::move(stream)))
                return Error::fail("not a FLIC animation");
            _frameMicros = _flic.frameMicros();
            _length = _flic.frameCount();
        } else {
            if (Error e = _film.open(std::move(stream)))
                return e;
            _frameMicros = _film.frameMicros();
        }
        _start = nowMs;
        _playing = nextFrame();
        if (_playing && _mixer && _sound)
            _handle = _mixer->play(_sound, audio::SoundType::kEffects);
        return Error::success();
    }

    void stop() {
        if (_mixer && _handle != audio::kNoSound)
            _mixer->stop(_handle);
        _handle = audio::kNoSound;
        _playing = false;
    }

    // False at the end, the last frame staying.
    bool nextFrame() {
        if (_frames >= _length)
            return false;
        if (_isFlic) {
            if (!_flic.decodeNextFrame())
                return false;
            const Surface &from = _flic.surface();
            _flicShown.create(from.w, from.h, PixelFormat::kRGBA32);
            for (size_t i = 0; i < from.pixels.size(); ++i) {
                std::copy_n(_flic.palette() + size_t(from.pixels[i]) * 3, 3, _flicShown.pixels.data() + i * 4);
                _flicShown.pixels[i * 4 + 3] = 255;
            }
        } else {
            if (_film.decodeNextFrame())
                return false;
            _film.takeAudio();
            _film.toSurface(_shown);
        }
        ++_frames;
        return true;
    }

    audio::Mixer *_mixer;
    audio::SoundHandle _handle = audio::kNoSound;
    std::shared_ptr<const audio::Sound> _sound;
    std::vector<uint8_t> _data;
    FilmMask _mask;
    bool _isFlic = false;
    mve::Decoder _film;
    flic::Decoder _flic;
    Surface _shown;
    Surface _flicShown;
    uint32_t _frameMicros = 0;
    int _length = 0;
    int _frames = 0;
    uint64_t _start = 0;
    bool _playing = false;
    bool _masked = true;
};

} // namespace

std::unique_ptr<Page> makeFilmPage(Surface &screen, const GameFiles &files, audio::Mixer *mixer) {
    return std::make_unique<FilmPage>(screen, files, mixer);
}

} // namespace reluva::stacademy
