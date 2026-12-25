// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/audio/sounds.h"

#include "common/log.h"
#include "common/settings.h"
#include "engines/carmen/formats/sound.h"

#include <cmath>

namespace reluva::carmen {

namespace {

SoundDevice deviceIn(const std::map<std::string, std::string> &settings) {
    const auto found = settings.find(kSoundDevice);
    const std::string word = found == settings.end() ? "" : found->second;
    if (word == kAdLibWord)
        return SoundDevice::kAdLib;
    return word == kSpeakerWord ? SoundDevice::kSpeaker : SoundDevice::kSoundBlaster;
}

} // namespace

Sounds::Sounds(System &sys, const GameData &data, const std::map<std::string, std::string> &settings)
    : _sys(sys), _data(data), _mixer(sys.audioRate()), _device(deviceIn(settings)) {
    _mixer.setMasterVolume(settings::volume(settings, settings::kMasterVolume));
    _output = !audio::startMixerOutput(_sys, _mixer);
    if (_device == SoundDevice::kSpeaker || !_output)
        return;
    AdLib::Instruments instruments{};
    if (Error err = readFmInstruments(_data.file(DataFile::kInterface).get(kFmInstruments), instruments)) {
        log::warning("%s", err.message.c_str());
        return;
    }
    _card = std::make_shared<FMCard>(instruments, _sys.audioRate());
    _mixer.playOutput(_card, audio::SoundType::kMusic);
}

Sounds::~Sounds() {
    if (_output)
        _sys.stopAudio();
}

void Sounds::play(uint16_t id, int rate) {
    // The original looks first in the file it opened last (0000:0d13 and 0857:b21d).
    const bool digital = digitised();
    const bool tunes = _device != SoundDevice::kSpeaker;
    std::span<const uint8_t> data;
    Error err;
    if (id == kBeep)
        err = playSpeaker(id, _data.program().beep());
    else if (tunes && !(data = _data.file(DataFile::kTunes).get(id)).empty())
        err = playTune(id, data);
    else if (digital && !(data = _data.file(DataFile::kDigitised2).get(id)).empty())
        err = playDigitised(id, data, rate);
    else if (digital && !(data = _data.file(DataFile::kDigitised1).get(id)).empty())
        err = playDigitised(id, data, rate);
    else
        err = playSpeaker(id, _data.file(DataFile::kSpeaker).get(id));
    if (err)
        log::warning("Sound %d isn't played: %s", int(id), err.message.c_str());
}

// By 0857:8d0c.
Error Sounds::playSpeaker(uint16_t id, std::span<const uint8_t> data) {
    SpeakerSound sound;
    if (Error err = readSpeakerSound(data, sound))
        return err;
    stop(kSpeakerSound);
    stop(kTune);
    if (sound.notes.empty())
        return Error::success();
    start(kSpeakerSound, id, sound.repeats, lengthOf(sound));
    if (_output)
        _playing[kSpeakerSound].handle =
            _mixer.play(std::make_shared<audio::Sound>(playOnSpeaker(sound, _sys.audioRate())),
                        audio::SoundType::kEffects, volume(), 0, sound.repeats);
    return Error::success();
}

// By 0857:8bca.
Error Sounds::playDigitised(uint16_t id, std::span<const uint8_t> data, int rate) {
    DigitisedSound sound;
    if (Error err = readDigitisedSound(data, sound))
        return err;
    if (rate)
        sound.sound.rate = rate;
    if (!sound.sound.rate)
        return Error::fail("It doesn't say how fast it goes");
    sound.sound.rate = soundBlasterRate(sound.sound.rate);
    stop(kDigitisedSound);
    start(kDigitisedSound, id, sound.repeats, double(sound.sound.frames()) / sound.sound.rate);
    if (_output)
        _playing[kDigitisedSound].handle = _mixer.play(std::make_shared<audio::Sound>(std::move(sound.sound)),
                                                       audio::SoundType::kEffects, volume(), 0, sound.repeats);
    return Error::success();
}

// By 0857:8912. A digitised sound goes on with it: only a Sound Blaster has those, and it can do both.
Error Sounds::playTune(uint16_t id, std::span<const uint8_t> data) {
    Tune tune;
    if (Error err = readTune(data, tune))
        return err;
    stop(kSpeakerSound);
    stop(kTune);
    start(kTune, id, tune.repeats, TunePlayer::length(tune.midi));
    if (_card)
        _card->play(tune.midi, tune.repeats);
    return Error::success();
}

void Sounds::start(Kind kind, uint16_t id, bool repeats, double seconds) {
    _playing[kind] = {id, repeats, _sys.getMillis() + uint64_t(std::ceil(seconds * 1000)), audio::kNoSound};
}

bool Sounds::isPlaying(Kind kind) const {
    const Playing &one = _playing[kind];
    return one.id && (one.repeats || _sys.getMillis() < one.end);
}

void Sounds::stop(Kind kind) {
    // One that's over by the game's clock may have its last moments still to be heard, so it's left to end by itself.
    if (isPlaying(kind)) {
        if (kind == kTune && _card)
            _card->stop();
        else
            _mixer.stop(_playing[kind].handle);
    }
    _playing[kind] = {};
}

void Sounds::stop() {
    for (const Kind kind : {kSpeakerSound, kDigitisedSound, kTune})
        stop(kind);
}

std::vector<uint16_t> Sounds::playing() const {
    std::vector<uint16_t> ids;
    for (const Kind kind : {kSpeakerSound, kDigitisedSound, kTune})
        if (isPlaying(kind))
            ids.push_back(_playing[kind].id);
    return ids;
}

// By 0857:8965.
void Sounds::turn(bool on) {
    _on = on;
    for (const Playing &one : _playing)
        _mixer.setVolume(one.handle, volume());
    if (_card)
        _card->setVolume(on ? AdLib::kLoudest : 0);
}

} // namespace reluva::carmen
