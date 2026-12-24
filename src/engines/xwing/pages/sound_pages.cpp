// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's pages of what plays: music, sounds and movies.

#include "audio/stream.h"
#include "audio/wav.h"
#include "common/fs.h"
#include "common/stream.h"
#include "engines/xwing/formats/music.h"
#include "engines/xwing/formats/text.h"
#include "engines/xwing/pages/pages.h"
#include "graphics/font.h"
#include "image/image.h"
#include "video/sanm.h"

#include <algorithm>
#include <cstdio>
#include <memory>
#include <string>

namespace reluva::xwing {

namespace {

constexpr int kGap = 8;
constexpr int kWaveTop = 60;
constexpr int kWaveH = 300;

// The sound's waveform across the page, its channels mixed.
void drawWave(Surface &screen, const audio::Sound &sound) {
    constexpr int kW = kViewerW - 2 * kGap;
    fillRect(screen, kGap, kWaveTop, kW, kWaveH, {24, 24, 30});
    const size_t frames = sound.frames();
    const auto channels = size_t(sound.channels);
    for (size_t col = 0; col < size_t(kW) && frames > 0; ++col) {
        const size_t from = frames * col / size_t(kW);
        const size_t to = std::min(frames, std::max(from + 1, frames * (col + 1) / size_t(kW)));
        int lo = 0;
        int hi = 0;
        for (size_t f = from; f < to; ++f) {
            int v = 0;
            for (size_t c = 0; c < channels; ++c)
                v += sound.samples[f * channels + c];
            v /= int(channels);
            lo = std::min(lo, v);
            hi = std::max(hi, v);
        }
        const int top = kWaveTop + kWaveH / 2 - hi * (kWaveH / 2) / 32768;
        const int bottom = kWaveTop + kWaveH / 2 - lo * (kWaveH / 2) / 32768;
        fillRect(screen, kGap + int(col), top, 1, std::max(1, bottom - top), {120, 200, 140});
    }
}

/** The music, with its regions marked, or the sounds and speech; Space plays or stops. */
class SoundPage : public FilePage {
public:
    SoundPage(const ViewerData &data, bool music)
        : FilePage(data, {music ? ".imc" : ".wav"}), _mixer(data.mixer), _isMusic(music) {}

    const char *name() const override { return _isMusic ? "Music" : "Sounds"; }
    const char *keys() const override { return "Space: play or stop"; }

    bool update(uint64_t /*millis*/) override {
        const bool now = playing();
        const bool changed = now || now != _wasPlaying;
        _wasPlaying = now;
        return changed;
    }
    void leave() override { stop(); }

protected:
    Error load(const GameFile &file) override {
        auto music = std::make_shared<Music>();
        std::vector<uint8_t> data;
        _music.reset();
        if (!readFile(file.path, data))
            return Error::fail("can't be read");
        if (Error err = _isMusic ? parseMusic(data, *music) : audio::decodeWav(data, music->sound))
            return err;
        _music = std::move(music);
        return Error::success();
    }

    void changed() override { stop(); }

    bool handleOther(uint32_t pressed) override {
        if (pressed != ' ')
            return false;
        if (playing())
            stop();
        else if (_mixer)
            _handle = _mixer->play(std::shared_ptr<const audio::Sound>(_music, &_music->sound),
                                   _isMusic ? audio::SoundType::kMusic : audio::SoundType::kEffects);
        return true;
    }

    std::string drawFile(Surface &screen) override {
        const audio::Sound &sound = _music->sound;
        drawWave(screen, sound);
        const auto frames = double(std::max<size_t>(1, sound.frames()));
        auto x = [&](double frame) { return kGap + int(frame / frames * (kViewerW - 2 * kGap)); };
        for (const Music::Region &r : _music->regions)
            fillRect(screen, x(double(r.start)), kWaveTop - 8, 1, kWaveH + 16, {150, 200, 255});
        int y = kWaveTop + kWaveH + 20;
        char buf[128];
        for (const Music::Jump &j : _music->jumps) {
            std::snprintf(buf, sizeof buf, "jump from %.2f s to %.2f s, hook %d, fading for %d ms",
                          double(j.from) / sound.rate, double(j.to) / sound.rate, j.hook, j.fadeMillis);
            font::drawText(screen, kGap, y, buf, {230, 230, 230});
            y += 11;
        }
        if (playing())
            fillRect(screen, x(_mixer->position(_handle)), kWaveTop, 2, kWaveH, {255, 220, 90});
        std::snprintf(buf, sizeof buf, "%d Hz %s, %.2f s", sound.rate, sound.channels == 1 ? "mono" : "stereo",
                      double(sound.frames()) / sound.rate);
        std::string line = buf;
        if (_isMusic)
            line += ", " + std::to_string(_music->regions.size()) + " regions";
        return line;
    }

private:
    bool playing() const { return _mixer && _handle != audio::kNoSound && _mixer->isPlaying(_handle); }
    void stop() {
        if (_mixer && _handle != audio::kNoSound)
            _mixer->stop(_handle);
        _handle = audio::kNoSound;
    }

    audio::Mixer *_mixer;
    bool _isMusic;
    std::shared_ptr<Music> _music;
    audio::SoundHandle _handle = audio::kNoSound;
    bool _wasPlaying = false;
};

/** The movies with their subtitles; Space plays or pauses, full stop steps a frame. */
class MoviePage : public FilePage {
public:
    explicit MoviePage(const ViewerData &data) : FilePage(data, {".snm"}), _data(data) {}
    const char *name() const override { return "Movies"; }
    const char *keys() const override { return "Space: play or pause, full stop: next frame"; }

    bool update(uint64_t millis) override {
        _now = millis;
        if (!_playing)
            return false;
        // The picture follows the clock: every frame due by now is decoded.
        const uint64_t due = (millis - _startMillis) * 1000 / _movie.frameMicros();
        bool changed = false;
        while (_playing && _movie.currentFrame() < int(due) + _startFrame - 1) {
            nextFrame();
            changed = true;
        }
        return changed;
    }
    void leave() override { stop(); }

protected:
    Error load(const GameFile &file) override {
        _subtitles.clear();
        if (!_movie.open(file.path))
            return Error::fail("not a movie, or cut short");
        const std::string wanted = fs::toLower(file.name.substr(0, file.name.size() - 4)) + ".sub";
        for (const GameFile &other : _data.files) {
            std::vector<uint8_t> data;
            if (fs::toLower(other.name) == wanted && readFile(other.path, data) && parseSubtitles(data, _subtitles))
                _subtitles.clear();
        }
        return Error::success();
    }

    void changed() override { stop(); }

    bool handleOther(uint32_t pressed) override {
        if (pressed == '.' && !_playing) {
            nextFrame();
            _movie.takeAudio();
        } else if (pressed == ' ' && _playing) {
            stop();
        } else if (pressed == ' ' && !_movie.endOfVideo()) {
            start();
        } else {
            return false;
        }
        return true;
    }

    std::string drawFile(Surface &screen) override {
        const int left = (kViewerW - kScreenW) / 2;
        const int top = (kViewerH - 16 - kScreenH) / 2;
        fillRect(screen, left, top, kScreenW, kScreenH, {0, 0, 0});
        if (_movie.currentFrame() >= 0) {
            image::Image img;
            img.w = _movie.width();
            img.h = _movie.height();
            img.rgba.assign(_movie.surface().pixels.begin(), _movie.surface().pixels.end());
            image::blit(screen, img, left + (kScreenW - img.w) / 2, top + (kScreenH - img.h) / 2);
        }
        for (const Subtitle &s : _subtitles) {
            const auto font = _data.fonts.find(s.size);
            if (_movie.currentFrame() < s.first || _movie.currentFrame() > s.last || font == _data.fonts.end())
                continue;
            const int w = gameTextWidth(font->second, s.text);
            drawGameText(screen, font->second, left + (s.x < 0 ? (kScreenW - w) / 2 : s.x),
                         top + (s.y < 0 ? (kScreenH - font->second.height) / 2 : s.y), s.text, s.colour);
        }
        char buf[128];
        const double seconds = double(_movie.frameMicros()) / 1e6;
        std::snprintf(buf, sizeof buf, "%dx%d, frame %d/%d, %.1f/%.1f s%s", _movie.width(), _movie.height(),
                      _movie.currentFrame() + 1, _movie.frameCount(), (_movie.currentFrame() + 1) * seconds,
                      _movie.frameCount() * seconds, _playing ? ", playing" : "");
        return buf;
    }

private:
    void nextFrame() {
        if (!_movie.decodeNextFrame()) {
            stop();
            return;
        }
        if (_audio)
            _audio->queue(_movie.takeAudio());
        if (_movie.endOfVideo())
            _playing = false; // the sound ends by itself
    }

    void start() {
        _playing = true;
        _startMillis = _now;
        _startFrame = _movie.currentFrame() + 1;
        if (_data.mixer && _movie.hasAudio()) {
            _audio = std::make_shared<audio::QueuingStream>(_movie.audioRate(), _movie.audioStereo());
            _handle = _data.mixer->play(_audio, audio::SoundType::kMusic);
        }
    }

    void stop() {
        _playing = false;
        if (_data.mixer && _handle != audio::kNoSound)
            _data.mixer->stop(_handle);
        _handle = audio::kNoSound;
        _audio.reset();
    }

    const ViewerData &_data;
    sanm::Decoder _movie;
    std::vector<Subtitle> _subtitles;
    bool _playing = false;
    uint64_t _now = 0;
    uint64_t _startMillis = 0;
    int _startFrame = 0;
    std::shared_ptr<audio::QueuingStream> _audio;
    audio::SoundHandle _handle = audio::kNoSound;
};

} // namespace

std::unique_ptr<Page> makeMusicPage(const ViewerData &data) {
    return std::make_unique<SoundPage>(data, true);
}

std::unique_ptr<Page> makeSoundPage(const ViewerData &data) {
    return std::make_unique<SoundPage>(data, false);
}

std::unique_ptr<Page> makeMoviePage(const ViewerData &data) {
    return std::make_unique<MoviePage>(data);
}

} // namespace reluva::xwing
