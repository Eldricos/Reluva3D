// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/stage/film.h"

#include "audio/stream.h"
#include "common/stream.h"

#include <memory>
#include <utility>
#include <vector>

namespace reluva::director {

Error Film::start(const std::filesystem::path &file, audio::Mixer *mixer, uint64_t now) {
    std::vector<uint8_t> data;
    if (!readFile(file, data))
        return Error::fail("can't be read");
    if (!_decoder.load(std::make_unique<MemoryReadStream>(std::move(data))))
        return Error::fail("isn't an AVI film");
    if (!_decoder.canDecode() || !_decoder.decodeNextFrame())
        return Error::fail("is a film in a form that isn't read");
    _began = now;
    _ends = now + uint64_t(_decoder.frameCount()) * _decoder.frameMicros() / 1000;
    _mixer = mixer;
    if (_mixer && _decoder.hasAudio()) {
        const audio::RawStream::Format format =
            _decoder.audioBits() == 8 ? audio::RawStream::Format::kU8 : audio::RawStream::Format::kS16LE;
        _sound = _mixer->play(std::make_shared<audio::RawStream>(_decoder.audio(), format, _decoder.audioRate(),
                                                                 _decoder.audioChannels() == 2),
                              audio::SoundType::kEffects);
    }
    return Error::success();
}

bool Film::goOn(uint64_t now) {
    const int before = _decoder.currentFrame();
    const uint64_t due = (now - _began) * 1000 / _decoder.frameMicros();
    while (uint64_t(_decoder.currentFrame()) < due && !_decoder.endOfVideo())
        if (!_decoder.decodeNextFrame())
            break;
    return _decoder.currentFrame() != before;
}

void Film::stop() {
    if (_mixer && _sound != audio::kNoSound)
        _mixer->stop(_sound);
    _sound = audio::kNoSound;
}

} // namespace reluva::director
