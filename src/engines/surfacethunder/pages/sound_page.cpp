// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's pages of sound: the .mgSnd sounds and the .mgMusic pieces,
// each shown as its waveform and played.

#include "common/events.h"
#include "engines/surfacethunder/formats/sound.h"
#include "engines/surfacethunder/pages/pages.h"

#include <algorithm>
#include <cstdio>
#include <memory>
#include <string>

namespace reluva::surfacethunder {

namespace {

constexpr Color kBackground = {24, 32, 48};
constexpr Color kWave = {120, 200, 140};
constexpr Color kPlayhead = {255, 220, 90};
constexpr int kGap = 8;

// The sound's waveform in a box, its channels mixed, and where it's
// playing (a fraction of its length; below 0 when it isn't).
void drawWave(Surface &screen, const audio::Sound &sound, int x, int y, int w, int h, double playing) {
    fillRect(screen, x, y, w, h, {14, 18, 28});
    fillRect(screen, x, y + h / 2, w, 1, {70, 70, 80});
    const size_t frames = sound.frames();
    if (frames == 0)
        return;
    for (int col = 0; col < w; ++col) {
        const size_t from = frames * size_t(col) / size_t(w);
        const size_t to = std::max(from + 1, frames * size_t(col + 1) / size_t(w));
        int lo = 0;
        int hi = 0;
        for (size_t f = from; f < to && f < frames; ++f) {
            int v = 0;
            for (int c = 0; c < sound.channels; ++c)
                v += sound.samples[f * size_t(sound.channels) + size_t(c)];
            v /= sound.channels;
            lo = std::min(lo, v);
            hi = std::max(hi, v);
        }
        const int top = y + h / 2 - hi * (h / 2) / 32768;
        const int bottom = y + h / 2 - lo * (h / 2) / 32768;
        fillRect(screen, x + col, top, 1, std::max(1, bottom - top), kWave);
    }
    if (playing >= 0)
        fillRect(screen, x + int(playing * w), y, 2, h, kPlayhead);
}

/** One kind's files: each one's waveform; Space plays it, A plays each as it's picked. */
class SoundPage : public Page {
public:
    SoundPage(const ViewerData &data, const char *name, std::string_view ext, audio::SoundType type)
        : _data(data), _name(name), _type(type), _files(data.filesEnding({ext})) {}

    const char *name() const override { return _name; }
    size_t count() const override { return _files.size(); }
    const char *keys() const override { return "Left/Right, Space: play or stop, A: play each as it's picked"; }

    bool handleKey(uint32_t pressed) override {
        if (stepIndex(pressed, _files.size(), _index)) {
            stop();
            _sound.reset();
            _loaded = false;
            _playWhenLoaded = _auto;
            return true;
        }
        if (pressed == ' ') {
            if (playing())
                stop();
            else
                play();
            return true;
        }
        if (pressed == 'a') {
            _auto = !_auto;
            return true;
        }
        return false;
    }

    bool update(uint64_t /*millis*/) override {
        // While it plays, the playhead moves; once more when it stops.
        const bool now = playing();
        const bool changed = now || now != _wasPlaying;
        _wasPlaying = now;
        return changed;
    }

    void leave() override { stop(); }

    void draw(Surface &screen) override {
        fillRect(screen, 0, 0, screen.w, screen.h, kBackground);
        const FileRef &file = _files[_index];
        if (!_loaded) {
            _loaded = true;
            load(file);
            if (_playWhenLoaded && _sound)
                play();
            _playWhenLoaded = false;
        }
        std::string line = itemLine(_index, _files.size(), file);
        if (!_sound) {
            drawStatus(screen, line + "  " + _error);
            return;
        }
        drawWave(screen, *_sound, kGap, kGap, kViewerW - 2 * kGap, 300, position());
        char buf[96];
        std::snprintf(buf, sizeof(buf), "  %d Hz %d-bit %s, %.2f s", _sound->rate, _sound->sourceBits,
                      _sound->channels == 1 ? "mono" : "stereo", double(_sound->frames()) / _sound->rate);
        line += buf;
        if (!_data.mixer)
            line += ", no sound output";
        else if (_auto)
            line += ", playing each";
        drawStatus(screen, line);
    }

private:
    void load(const FileRef &file) {
        std::vector<uint8_t> bytes;
        auto sound = std::make_shared<audio::Sound>();
        Error err = file.read(bytes);
        if (!err)
            err = parseSound(bytes, *sound);
        _error = err.message;
        if (!err)
            _sound = std::move(sound);
    }

    void play() {
        stop();
        if (_data.mixer && _sound)
            _handle = _data.mixer->play(_sound, _type);
    }

    void stop() {
        if (_data.mixer && _handle != audio::kNoSound)
            _data.mixer->stop(_handle);
        _handle = audio::kNoSound;
    }

    bool playing() const { return _data.mixer && _handle != audio::kNoSound && _data.mixer->isPlaying(_handle); }

    // How far it has played, 0 to 1, or -1 when it isn't playing.
    double position() const {
        if (!playing() || !_sound || _sound->frames() == 0)
            return -1;
        return std::min(1.0, _data.mixer->position(_handle) * _sound->rate / double(_sound->frames()));
    }

    const ViewerData &_data;
    const char *_name;
    audio::SoundType _type;
    std::vector<FileRef> _files;
    size_t _index = 0;
    std::shared_ptr<audio::Sound> _sound;
    std::string _error;
    audio::SoundHandle _handle = audio::kNoSound;
    bool _loaded = false;
    bool _auto = false;
    bool _playWhenLoaded = false;
    bool _wasPlaying = false;
};

} // namespace

std::unique_ptr<Page> makeSoundPage(const ViewerData &data) {
    return std::make_unique<SoundPage>(data, "Sounds", ".mgsnd", audio::SoundType::kEffects);
}

std::unique_ptr<Page> makeMusicPage(const ViewerData &data) {
    return std::make_unique<SoundPage>(data, "Music", ".mgmusic", audio::SoundType::kMusic);
}

} // namespace reluva::surfacethunder
