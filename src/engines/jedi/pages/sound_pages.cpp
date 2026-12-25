// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's page of the sounds, the .voc files and the cut scenes' VOIC.

#include "engines/jedi/formats/sound.h"
#include "engines/jedi/pages/pages.h"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>

namespace reluva::jedi {

namespace {

constexpr int kGap = 8;
constexpr Color kWave = {120, 200, 140};
constexpr Color kLoop = {60, 60, 90};
constexpr Color kPlayhead = {255, 220, 90};

/** Each sound's waveform, with the part that loops marked; Space plays it. */
class SoundPage : public FilePage {
public:
    explicit SoundPage(const ViewerData &data) : FilePage(data, data.filesOf({"voc", "voic"})) {}

    const char *name() const override { return "Sounds"; }
    const char *keys() const override { return "Left/Right, Space: play or stop"; }

    bool update(uint64_t /*millis*/) override {
        const bool was = _wasPlaying;
        _wasPlaying = playing();
        return was || _wasPlaying;
    }

    void leave() override {
        if (data().mixer && _handle != audio::kNoSound)
            data().mixer->stop(_handle);
        _handle = audio::kNoSound;
    }

protected:
    Error load(const std::vector<uint8_t> &bytes) override {
        leave();
        auto sound = std::make_shared<audio::Sound>();
        const Error err = parseSound(bytes, *sound);
        _sound = std::move(sound);
        return err;
    }

    bool handleOther(uint32_t pressed) override {
        if (pressed != ' ')
            return false;
        if (playing())
            leave();
        else if (data().mixer && _sound->frames() != 0)
            _handle = data().mixer->play(_sound, audio::SoundType::kEffects);
        return true;
    }

    void drawFile(Surface &screen) override {
        const size_t frames = _sound->frames();
        if (frames == 0)
            return;
        constexpr int kWidth = kViewerW - 2 * kGap;
        constexpr int kHeight = 300;
        constexpr int kMiddle = kGap + kHeight / 2;
        const auto columnOf = [&](size_t frame) { return kGap + int(uint64_t(frame) * kWidth / frames); };
        fillRect(screen, kGap, kGap, kWidth, kHeight, {24, 24, 30});
        if (_sound->loopEnd != 0)
            fillRect(screen, columnOf(_sound->loopStart), kGap, columnOf(_sound->loopEnd) - columnOf(_sound->loopStart),
                     kHeight, kLoop);
        for (int x = 0; x < kWidth; ++x) {
            const size_t from = frames * size_t(x) / kWidth;
            const size_t to = std::max(from + 1, frames * size_t(x + 1) / kWidth);
            const auto [low, high] = std::minmax_element(_sound->samples.begin() + std::ptrdiff_t(from),
                                                         _sound->samples.begin() + std::ptrdiff_t(to));
            const int top = kMiddle - *high * (kHeight / 2) / 32768;
            const int bottom = kMiddle - *low * (kHeight / 2) / 32768;
            fillRect(screen, kGap + x, top, 1, std::max(1, bottom - top), kWave);
        }
        if (playing())
            fillRect(screen, columnOf(size_t(data().mixer->position(_handle) * _sound->rate) % frames), kGap, 2,
                     kHeight, kPlayhead);
    }

private:
    bool playing() const { return data().mixer && _handle != audio::kNoSound && data().mixer->isPlaying(_handle); }

    std::shared_ptr<audio::Sound> _sound;
    audio::SoundHandle _handle = audio::kNoSound;
    bool _wasPlaying = false;
};

} // namespace

std::unique_ptr<Page> makeSoundPage(const ViewerData &data) {
    return std::make_unique<SoundPage>(data);
}

} // namespace reluva::jedi
