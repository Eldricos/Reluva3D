// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sounds page: every sound and piece of music, drawn as its wave.
//   Space: play or stop   A: play each as it's chosen

#include "common/events.h"
#include "engines/stacademy/formats/sounds.h"
#include "engines/stacademy/pages/pages.h"

#include <algorithm>
#include <cstdio>

namespace reluva::stacademy {

namespace {

class SoundPage : public Page {
public:
    SoundPage(Surface &screen, const GameFiles &files, audio::Mixer *mixer)
        : Page(screen, files, files.namesOf({".acm", ".scm"})), _mixer(mixer) {}

    const char *name() const override { return "Sounds"; }
    void deactivate() override { stop(); }

    void update(uint64_t nowMs) override {
        if (!_playing || nowMs - _drawn < 40)
            return;
        _drawn = nowMs;
        _at = size_t((nowMs - _start) * uint64_t(_sound->rate) / 1000);
        if (_at >= _sound->frames())
            stop();
        draw();
    }

protected:
    Error load(const std::vector<uint8_t> &data, uint64_t nowMs) override {
        stop();
        auto sound = std::make_shared<audio::Sound>();
        if (Error e = decodeGameSound(data.data(), data.size(), *sound))
            return e;
        _sound = std::move(sound);
        if (_autoPlay)
            play(nowMs);
        return Error::success();
    }

    bool pageKey(uint32_t key, uint64_t nowMs) override {
        if (key == key::kSpace) {
            if (_playing)
                stop();
            else
                play(nowMs);
            return true;
        }
        if (key == 'a') {
            _autoPlay = !_autoPlay;
            return true;
        }
        return false;
    }

    void drawView() override {
        const size_t frames = _sound->frames();
        const size_t channels = size_t(_sound->channels);
        const int h = kViewH / _sound->channels;
        for (size_t c = 0; c < channels; ++c) {
            const int middle = int(c) * h + h / 2;
            for (size_t x = 0; x < size_t(kViewW); ++x) {
                const size_t from = frames * x / size_t(kViewW);
                const size_t to = std::min(frames, std::max(from + 1, frames * (x + 1) / size_t(kViewW)));
                int low = 0;
                int high = 0;
                for (size_t i = from; i < to; ++i) {
                    low = std::min<int>(low, _sound->samples[i * channels + c]);
                    high = std::max<int>(high, _sound->samples[i * channels + c]);
                }
                const int top = middle - high * (h / 2 - 4) / 32768;
                const int bottom = middle - low * (h / 2 - 4) / 32768;
                fillRect(screen(), kListW + int(x), top, 1, bottom - top + 1, {120, 200, 120});
            }
        }
        if (_playing && frames)
            fillRect(screen(), kListW + int(_at * size_t(kViewW) / frames), 0, 1, kViewH, {240, 220, 90});
    }

    std::vector<std::string> info() const override {
        char line[120];
        std::snprintf(line, sizeof line, "%.2f s, %d Hz, %s", double(_sound->frames()) / _sound->rate, _sound->rate,
                      _sound->channels == 2 ? "stereo" : "mono");
        return {line,
                std::string("Space: play or stop   A: play each as it's chosen (") + (_autoPlay ? "on)" : "off)")};
    }

private:
    void play(uint64_t nowMs) {
        stop();
        if (_mixer)
            _handle = _mixer->play(_sound, audio::SoundType::kEffects);
        _start = nowMs;
        _at = 0;
        _playing = true;
    }

    void stop() {
        if (_mixer && _handle != audio::kNoSound)
            _mixer->stop(_handle);
        _handle = audio::kNoSound;
        _playing = false;
    }

    audio::Mixer *_mixer;
    audio::SoundHandle _handle = audio::kNoSound;
    std::shared_ptr<const audio::Sound> _sound = std::make_shared<audio::Sound>();
    uint64_t _start = 0;
    uint64_t _drawn = 0;
    size_t _at = 0;
    bool _playing = false;
    bool _autoPlay = false;
};

} // namespace

std::unique_ptr<Page> makeSoundPage(Surface &screen, const GameFiles &files, audio::Mixer *mixer) {
    return std::make_unique<SoundPage>(screen, files, mixer);
}

} // namespace reluva::stacademy
