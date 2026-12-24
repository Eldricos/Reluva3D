// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Movies page: the Bink movies in Streams.
//   Space or Enter: play or stop   Right: a second on, or a frame of a slower one

#include "common/events.h"
#include "common/text.h"
#include "engines/starfighter/pages/pages.h"
#include "video/bink.h"

#include <algorithm>

namespace reluva::starfighter {

namespace {

class MoviePage : public Page {
public:
    MoviePage(Surface &screen, const GameData &data, audio::Mixer *mixer) : Page(screen, data), _mixer(mixer) {
        for (const GameData::File *file : data.filesEnding(".bik")) {
            _files.push_back(file);
            _names.push_back(file->name);
        }
    }

    const char *name() const override { return "Movies"; }

    void deactivate() override {
        if (_mixer)
            _mixer->stop(_sounding);
        _sounding = audio::kNoSound;
        _playing = false;
    }

protected:
    Error load(size_t index, uint64_t nowMs) override {
        deactivate();
        std::vector<uint8_t> bytes;
        if (Error err = data().read(*_files[index], bytes))
            return err;
        _movie = {};
        if (Error err = _movie.open(std::move(bytes)))
            return err;
        _sound = std::make_shared<audio::Sound>();
        if (_movie.audioRate() > 0) {
            _sound->rate = _movie.audioRate();
            _sound->channels = _movie.audioChannels();
            if (Error err = _movie.decodeAllAudio(_sound->samples))
                return err;
        }
        _start = nowMs;
        return step();
    }

    bool moving() const override { return _playing; }

    bool pressed(uint32_t key, uint64_t nowMs) override {
        if (key == key::kRight && !_playing) {
            for (int i = 0; i < std::max(1, int(framesPerSecond())); ++i)
                if (step())
                    break;
            return true;
        }
        if (key != key::kSpace && key != key::kReturn)
            return false;
        const bool was = _playing;
        deactivate();
        if (was)
            return true;
        _movie.rewind();
        _playing = true;
        _start = nowMs;
        if (_mixer && _sound->frames() > 0)
            _sounding = _mixer->play(_sound, audio::SoundType::kEffects);
        return true;
    }

    void draw(Surface &view, uint64_t nowMs, std::string &line1, std::string &line2) override {
        if (_playing) {
            const double due = double(nowMs - _start) / 1000 * framesPerSecond();
            while (_playing && _movie.frameNumber() < int(due))
                if (Error err = step())
                    line2 = err.message;
        }
        image::Image frame{_movie.width(), _movie.height(), {}};
        _movie.toRgba(frame.rgba);
        drawFitted(view, frame);
        line1 = text::format("Bink %c, %d by %d, frame %d of %u, %.2f a second, sound %d Hz", _movie.revision(),
                             _movie.width(), _movie.height(), _movie.frameNumber() + 1, _movie.frameCount(),
                             framesPerSecond(), _movie.audioRate());
    }

private:
    double framesPerSecond() const {
        return _movie.rateDenominator() ? double(_movie.rateNumerator()) / _movie.rateDenominator() : 30;
    }

    // One frame on; at the end, and at one that's wrong, it stops playing.
    Error step() {
        bool more = true;
        Error err = _movie.nextFrame(more);
        if (err || !more)
            deactivate();
        return err;
    }

    audio::Mixer *_mixer;
    std::vector<const GameData::File *> _files;
    bink::Movie _movie;
    std::shared_ptr<audio::Sound> _sound;
    audio::SoundHandle _sounding = audio::kNoSound;
    bool _playing = false;
    uint64_t _start = 0;
};

} // namespace

std::unique_ptr<Page> makeMoviePage(Surface &screen, const GameData &data, audio::Mixer *mixer) {
    return std::make_unique<MoviePage>(screen, data, mixer);
}

} // namespace reluva::starfighter
