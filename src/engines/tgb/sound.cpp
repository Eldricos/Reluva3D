// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/sound.h"

#include "engines/tgb/script/objects.h"
#include "engines/tgb/script/values.h"

#include <algorithm>
#include <memory>

namespace reluva::tgb {

SoundBoard::SoundBoard(Machine &machine) : _machine(machine) {
    _volumes.fill(1);
    for (const char *const name : {"AudioDescription", "AudioProfile"})
        machine.addClass(name, "SimDataBlock", [](Name className) { return std::make_unique<Object>(className); });
    const auto channelOf = [](const std::string &text) { return size_t(uint32_t(textInteger(text))); };
    machine.addFunction("OpenALInitDriver", 0, 0, [](Machine &, const Arguments &) -> Answer { return true; });
    machine.addFunction("OpenALShutdownDriver", 0, 0, [](Machine &, const Arguments &) -> Answer { return {}; });
    machine.addFunction("alGetString", 1, 1, [](Machine &, const Arguments &) -> Answer { return "Reluva"; });
    machine.addFunction("alxListenerf", 2, 2, [](Machine &, const Arguments &) -> Answer { return {}; });
    machine.addFunction("alxPlay", 1, 4, [this](Machine &, const Arguments &a) -> Answer { return play(a[0]); });
    machine.addFunction("alxStop", 1, 1, [](Machine &, const Arguments &) -> Answer { return {}; });
    machine.addFunction("alxStopAll", 0, 0, [](Machine &, const Arguments &) -> Answer { return {}; });
    machine.addFunction("alxIsPlaying", 1, 1, [](Machine &, const Arguments &) -> Answer { return false; });
    machine.addFunction("alxSetChannelVolume", 2, 2, [this, channelOf](Machine &, const Arguments &a) -> Answer {
        const size_t channel = channelOf(a[0]);
        if (channel < _volumes.size())
            _volumes[channel] = std::clamp(textNumber(a[1]), 0.0F, 1.0F);
        return channel < _volumes.size();
    });
    machine.addFunction("alxGetChannelVolume", 1, 1, [this, channelOf](Machine &, const Arguments &a) -> Answer {
        const size_t channel = channelOf(a[0]);
        return channel < _volumes.size() ? _volumes[channel] : 0.0F;
    });
}

int32_t SoundBoard::play(const std::string &profile) {
    return _machine.objects().find(profile) ? ++_last : 0;
}

} // namespace reluva::tgb
