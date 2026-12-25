// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/pages/viewers.h"

#include "common/events.h"
#include "engines/paganitzu/game/sounds.h"

namespace reluva::paganitzu {

SoundPage::SoundPage(const Part &part, audio::Mixer *mixer) : _part(part.number), _mixer(mixer) {
}

size_t SoundPage::count() const {
    return size_t(soundCount(_part));
}

void SoundPage::select(size_t index) {
    leave();
    _current = index;
    _sound = std::make_shared<audio::Sound>(makeSound(_part, int(index) + 1));
    if (_mixer)
        _playing = _mixer->play(_sound, audio::SoundType::kEffects);
}

void SoundPage::handleKey(uint32_t key) {
    if (key == key::kSpace)
        select(_current);
}

void SoundPage::leave() {
    if (_mixer && _playing != audio::kNoSound)
        _mixer->stop(_playing);
    _playing = audio::kNoSound;
}

void SoundPage::draw(Surface &screen) const {
    const size_t frames = _sound->frames();
    drawHeading(
        screen,
        "Sound " + std::to_string(_current + 1) +
            (frames ? ": " + std::to_string((frames * 1000 + size_t(_sound->rate) / 2) / size_t(_sound->rate)) + " ms"
                    : ": none"));
    drawKeys(screen, "Left/Right: sound  Space: play again");
}

} // namespace reluva::paganitzu
