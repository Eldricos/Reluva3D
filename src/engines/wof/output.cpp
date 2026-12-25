// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/output.h"

#include "common/settings.h"
#include "graphics/cga.h"

namespace reluva::wof {

Output::Output(System &system, const std::map<std::string, std::string> &settings)
    : _sys(system), _mixer(system.audioRate()), _speaker(std::make_shared<audio::PCSpeaker>()) {
    _mixer.setMasterVolume(settings::volume(settings, settings::kMasterVolume));
}

Output::~Output() {
    if (_heard)
        _sys.stopAudio();
}

Error Output::open() {
    _sys.setScreenShape(cga::kShapeWidth, cga::kShapeHeight);
    if (Error e = _sys.initGraphics(cga::kWidth, cga::kHeight, PixelFormat::kCLUT8))
        return e;
    const auto palette = cga::palette(cga::ColorSet::kGreenRedBrown, true);
    _sys.setPalette(palette.data(), 0, int(palette.size()));
    _mixer.playOutput(_speaker, audio::SoundType::kEffects);
    _heard = !audio::startMixerOutput(_sys, _mixer);
    return Error::success();
}

} // namespace reluva::wof
